// Search: iterative deepening, alpha-beta (minimax), and quiescence.
#include "../include/Board.h"
#include "../include/Pieces.h"
#include <algorithm>
#include <chrono>
#include <climits>
#include <iostream>
#include <sstream>

using namespace std;

// MVV-LVA piece values indexed by pieceIndex() (P=0..K=5, p=6..k=11)
static const int MVV_VAL[12] = {100, 320, 330, 500, 900, 10000,
                                 100, 320, 330, 500, 900, 10000};

// Scores are from White's point of view. A forced mate scores MATE minus its distance
// from the root in plies, so quicker mates score higher.
static const int MATE       = 100000;
static const int MATE_BOUND = MATE - 1000; // anything beyond this is a mate score

// The same position can be reached at different plies, so the table stores mate
// distance from the position itself; these convert to and from distance-from-root.
static int scoreToTT(int score, int ply) {
    if (score >  MATE_BOUND) return score + ply;
    if (score < -MATE_BOUND) return score - ply;
    return score;
}
static int scoreFromTT(int score, int ply) {
    if (score >  MATE_BOUND) return score - ply;
    if (score < -MATE_BOUND) return score + ply;
    return score;
}

// UCI score field, from the side to move's view: "cp <centipawns>" or "mate <moves>"
static string uciScore(int score) {
    if (score >  MATE_BOUND) return "mate " + to_string((MATE - score + 1) / 2);
    if (score < -MATE_BOUND) return "mate -" + to_string((MATE + score + 1) / 2);
    return "cp " + to_string(score);
}

// Forgets everything learned from earlier searches; call when a new game starts.
void Board::clearSearchState() {
    fill(transpositionTable.begin(), transpositionTable.end(), TTEntry{});
    for (auto& pair : killers) { pair[0] = Move{}; pair[1] = Move{}; }
    for (auto& row : history) for (auto& h : row) h = 0;
}

Move Board::getBestMoveTime(int maxDepth, int timeLimitMs, bool printInfo) {
    for (auto& row : history) for (auto& h : row) h /= 2;

    using namespace std::chrono;
    searchStart   = steady_clock::now();
    searchLimitMs = timeLimitMs;
    nodes = 0;
    timeUp = false;
    maxDepth = min(maxDepth, MAX_PLY);

    vector<Move> moves = generateAllMoves(whiteTurn);
    if (moves.empty()) return Move{-1, -1, -1, -1};
    if (moves.size() == 1 && timeLimitMs > 0) return moves[0]; // forced move, save the clock

    Move bestMove = moves[0];
    int prevScore = 0;

    for (int d = 1; d <= maxDepth; d++) {
        if (stopped()) break;
        // Each iteration costs several times the previous one, so don't start
        // a new one once half the budget is gone — it almost certainly won't finish.
        if (timeLimitMs > 0 && d > 1) {
            auto ms = duration_cast<milliseconds>(steady_clock::now() - searchStart).count();
            if (ms >= timeLimitMs / 2) break;
        }

        const int ASP = 50;
        const int windowLow  = (d >= 3) ? prevScore - ASP : INT_MIN;
        const int windowHigh = (d >= 3) ? prevScore + ASP : INT_MAX;
        int alpha = windowLow, beta = windowHigh;

        int bestEval = whiteTurn ? INT_MIN : INT_MAX;
        Move iterBest = moves[0];

        // Search with aspiration window; on fail, retry with full window
        for (int attempt = 0; attempt < 2; attempt++) {
            bestEval = whiteTurn ? INT_MIN : INT_MAX;
            iterBest = moves[0];

            bool firstMove = true;
            for (Move& mv : moves) {
                int eval = searchMove(mv, d, 0, whiteTurn, alpha, beta, firstMove, 0);
                firstMove = false;
                if (stopped()) break;
                bool better = whiteTurn ? (eval > bestEval) : (eval < bestEval);
                if (better) { bestEval = eval; iterBest = mv; }
                // Later moves only matter if they beat the best so far
                if (whiteTurn) alpha = max(alpha, bestEval);
                else           beta  = min(beta,  bestEval);
                if (alpha >= beta) break; // outside the aspiration window
            }
            if (stopped()) break;

            if (attempt == 0 && d >= 3 && (bestEval <= windowLow || bestEval >= windowHigh)) {
                alpha = INT_MIN; beta = INT_MAX; // widen to full window and retry
            } else {
                break;
            }
        }

        // An interrupted iteration's scores are unreliable — keep the last completed result
        if (stopped()) break;

        prevScore = bestEval;
        bestMove  = iterBest;

        for (int i = 0; i < (int)moves.size(); i++) {
            if (moves[i].fromR == bestMove.fromR && moves[i].fromC == bestMove.fromC &&
                moves[i].toR  == bestMove.toR   && moves[i].toC  == bestMove.toC) {
                swap(moves[0], moves[i]);
                break;
            }
        }

        if (!printInfo) continue;
        auto ms = duration_cast<milliseconds>(steady_clock::now() - searchStart).count();
        int engineScore = whiteTurn ? bestEval : -bestEval;
        // Build the line first so it can't interleave with output from the UCI thread
        ostringstream info;
        info << "info depth " << d << " score " << uciScore(engineScore)
             << " nodes " << nodes << " time " << ms
             << " nps " << (ms > 0 ? nodes * 1000 / ms : nodes)
             << " pv " << moveToUci(bestMove) << "\n";
        cout << info.str() << flush;
    }

    return bestMove;
}

bool Board::shouldStop() {
    if (stopped()) return true;
    ++nodes;
    // Reading the clock is relatively expensive, so only do it every 2048 nodes
    if (searchLimitMs > 0 && (nodes & 2047) == 0) {
        using namespace std::chrono;
        auto ms = duration_cast<milliseconds>(steady_clock::now() - searchStart).count();
        if (ms >= searchLimitMs) timeUp = true;
    }
    return stopped();
}

// Sorts moves best-first, scoring each move once rather than on every comparison
template <typename ScoreFn>
static void sortMoves(vector<Move>& moves, ScoreFn score) {
    vector<pair<int, Move>> scored;
    scored.reserve(moves.size());
    for (const Move& m : moves) scored.push_back({score(m), m});
    stable_sort(scored.begin(), scored.end(),
                [](const pair<int, Move>& a, const pair<int, Move>& b) { return a.first > b.first; });
    for (size_t i = 0; i < moves.size(); i++) moves[i] = scored[i].second;
}

int Board::quiescence(int alpha, int beta, bool maximizingPlayer) {
    if (shouldStop()) return 0;
    int standPat = evaluate();

    if (maximizingPlayer) {
        if (standPat >= beta) return standPat;
        alpha = max(alpha, standPat);
    } else {
        if (standPat <= alpha) return standPat;
        beta = min(beta, standPat);
    }

    vector<Move> moves = generateAllMoves(maximizingPlayer, true);
    sortMoves(moves, [&](const Move& m) {
        return MVV_VAL[pieceIndex(m.captured)] * 10 - MVV_VAL[pieceIndex(board[m.fromR][m.fromC])];
    });
    for (Move& m : moves) {
        makeMove(m);
        int score = quiescence(alpha, beta, !maximizingPlayer);
        undoMove(m);
        if (maximizingPlayer) {
            if (score >= beta) return score;
            alpha = max(alpha, score);
        } else {
            if (score <= alpha) return score;
            beta = min(beta, score);
        }
    }

    return maximizingPlayer ? alpha : beta;
}

// Plays m, searches the resulting position, and takes m back.
//
// Principal variation search: moves are ordered best-first, so only the first gets the
// full window. The rest get a one-point window that just asks "is this better than the
// best so far?", which prunes far more; the few that are get searched again in full.
// `reduction` makes that first quick look shallower.
int Board::searchMove(Move& m, int depth, int ply, bool maximizingPlayer, int alpha, int beta,
                      bool firstMove, int reduction) {
    auto search = [&](int d, int a, int b) { return minimax(d, ply + 1, !maximizingPlayer, a, b); };

    makeMove(m);
    int val;
    if (firstMove) {
        val = search(depth - 1, alpha, beta);
    } else {
        // alpha/beta is finite here: the first move has already set it
        int lo = maximizingPlayer ? alpha     : beta - 1;
        int hi = maximizingPlayer ? alpha + 1 : beta;
        auto improves = [&] { return maximizingPlayer ? val > alpha : val < beta; };

        val = search(depth - 1 - reduction, lo, hi);
        if (reduction > 0 && improves()) val = search(depth - 1, lo, hi);
        if (val > alpha && val < beta)   val = search(depth - 1, alpha, beta);
    }
    undoMove(m);
    return val;
}

int Board::minimax(int depth, int ply, bool maximizingPlayer, int alpha, int beta, bool nullMoveAllowed) {
    if (shouldStop()) return 0; // result is discarded by the caller once stopped
    if (ply >= MAX_PLY) return evaluate();

    // Repetition detection: if current position appeared before, treat as draw
    if (halfMoveClock >= 100) return 0;
    {
        int limit = min((int)hashHistory.size(), halfMoveClock + 1);
        int base  = (int)hashHistory.size() - limit;
        for (int i = base; i < (int)hashHistory.size(); i++)
            if (hashHistory[i] == hash) return 0;
    }

    // TT lookup — extract best move even when depth is insufficient
    TTEntry& entry = transpositionTable[hash % TT_SIZE];
    Move ttMove{-1, -1, -1, -1};
    if (entry.key == hash) {
        if (entry.ttFrom != 255) {
            ttMove.fromR = entry.ttFrom >> 3;
            ttMove.fromC = entry.ttFrom & 7;
            ttMove.toR   = entry.ttTo   >> 3;
            ttMove.toC   = entry.ttTo   & 7;
            ttMove.promotion = entry.ttPromo;
        }
        if (entry.depth >= depth) {
            int ttScore = scoreFromTT(entry.score, ply);
            if (entry.flag == 0) return ttScore;
            if (entry.flag == 1) alpha = max(alpha, ttScore);
            if (entry.flag == 2) beta  = min(beta,  ttScore);
            if (alpha >= beta) return ttScore;
        }
    }

    if (depth == 0) return quiescence(alpha, beta, maximizingPlayer);

    vector<Move> moves = generateAllMoves(maximizingPlayer);
    if (moves.empty()) {
        if (isInCheck(maximizingPlayer))
            return maximizingPlayer ? -(MATE - ply) : (MATE - ply);
        return 0;
    }

    // Null move pruning: skipped with only king and pawns left, where having to
    // move can be a disadvantage (zugzwang) and passing would look too good
    bool inCheck = isInCheck(maximizingPlayer);
    if (nullMoveAllowed && depth >= 3 && !inCheck && hasNonPawnMaterial(maximizingPlayer)) {
        int savedEpFile = epFile;
        if (epFile >= 0) hash ^= zobristEP[epFile];
        epFile = -1;
        hash ^= zobristSideToMove;

        int nullScore = minimax(depth - 3, ply + 1, !maximizingPlayer, alpha, beta, false);

        hash ^= zobristSideToMove;
        epFile = savedEpFile;
        if (epFile >= 0) hash ^= zobristEP[epFile];

        if (maximizingPlayer && nullScore >= beta) return beta;
        if (!maximizingPlayer && nullScore <= alpha) return alpha;
    }

    // Move ordering: TT move > captures (MVV-LVA) > killers > history
    auto moveScore = [&](const Move& m) -> int {
        if (ttMove.fromR != -1 &&
            m.fromR == ttMove.fromR && m.fromC == ttMove.fromC &&
            m.toR   == ttMove.toR   && m.toC   == ttMove.toC   &&
            m.promotion == ttMove.promotion)
            return 2000000;
        if (m.captured != '.')
            return 1000000 + MVV_VAL[pieceIndex(m.captured)] * 10
                           - MVV_VAL[pieceIndex(board[m.fromR][m.fromC])];
        if (m.fromR == killers[ply][0].fromR && m.fromC == killers[ply][0].fromC &&
            m.toR   == killers[ply][0].toR   && m.toC   == killers[ply][0].toC) return 900000;
        if (m.fromR == killers[ply][1].fromR && m.fromC == killers[ply][1].fromC &&
            m.toR   == killers[ply][1].toR   && m.toC   == killers[ply][1].toC) return 800000;
        return history[m.fromR * 8 + m.fromC][m.toR * 8 + m.toC];
    };
    sortMoves(moves, moveScore);

    const int originalAlpha = alpha, originalBeta = beta;
    int best;
    Move bestMoveInNode; bestMoveInNode.fromR = -1;

    if (maximizingPlayer) {
        best = INT_MIN;
        int moveCount = 0;
        for (Move& m : moves) {
            bool isQuiet = (m.captured == '.' && m.promotion == '.');
            // Late move reduction: quiet moves ordered late are searched one ply shallower first
            int reduction = (depth >= 3 && moveCount >= 4 && isQuiet && !inCheck) ? 1 : 0;
            int val = searchMove(m, depth, ply, true, alpha, beta, moveCount == 0, reduction);
            moveCount++;
            if (val > best) { best = val; bestMoveInNode = m; }
            if (best > alpha) alpha = best;
            if (alpha >= beta) {
                if (isQuiet) {
                    killers[ply][1] = killers[ply][0];
                    killers[ply][0] = m;
                    history[m.fromR * 8 + m.fromC][m.toR * 8 + m.toC] += depth * depth;
                }
                break;
            }
        }
    } else {
        best = INT_MAX;
        int moveCount = 0;
        for (Move& m : moves) {
            bool isQuiet = (m.captured == '.' && m.promotion == '.');
            // Late move reduction: quiet moves ordered late are searched one ply shallower first
            int reduction = (depth >= 3 && moveCount >= 4 && isQuiet && !inCheck) ? 1 : 0;
            int val = searchMove(m, depth, ply, false, alpha, beta, moveCount == 0, reduction);
            moveCount++;
            if (val < best) { best = val; bestMoveInNode = m; }
            if (best < beta) beta = best;
            if (alpha >= beta) {
                if (isQuiet) {
                    killers[ply][1] = killers[ply][0];
                    killers[ply][0] = m;
                    history[m.fromR * 8 + m.fromC][m.toR * 8 + m.toC] += depth * depth;
                }
                break;
            }
        }
    }

    if (stopped()) return best; // don't store scores from an aborted search

    TTEntry& slot = transpositionTable[hash % TT_SIZE];
    slot.key   = hash;
    slot.depth = depth;
    slot.score = scoreToTT(best, ply);
    if (bestMoveInNode.fromR != -1) {
        slot.ttFrom  = bestMoveInNode.fromR * 8 + bestMoveInNode.fromC;
        slot.ttTo    = bestMoveInNode.toR   * 8 + bestMoveInNode.toC;
        slot.ttPromo = bestMoveInNode.promotion;
    }
    if      (best <= originalAlpha) slot.flag = 2;
    else if (best >= originalBeta)  slot.flag = 1;
    else                            slot.flag = 0;

    return best;
}
