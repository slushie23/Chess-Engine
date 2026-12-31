#include "../include/Board.h"
#include "../include/Modes.h"
#include <chrono>
#include <iostream>
#include <vector>

using namespace std;

// ── Perft / bench (correctness and speed checks) ─────────────────────────────

// Counts leaf nodes of the legal move tree; compared against known values
// to verify move generation.
static uint64_t perft(Board& board, int depth) {
    if (depth == 0) return 1;
    vector<Move> moves = board.generateAllMoves(board.whiteTurn);
    if (depth == 1) return moves.size();
    uint64_t total = 0;
    for (Move& m : moves) {
        board.makeMove(m);
        board.whiteTurn = !board.whiteTurn;
        total += perft(board, depth - 1);
        board.whiteTurn = !board.whiteTurn;
        board.undoMove(m);
    }
    return total;
}

struct PerftCase { const char* fen; int depth; uint64_t expected; };

// Standard positions from the Chess Programming Wiki
static const PerftCase PERFT_SUITE[] = {
    {"rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1",               5, 4865609},
    {"r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R w KQkq - 0 1",   4, 4085603},
    {"8/2p5/3p4/KP5r/1R3p1k/8/4P1P1/8 w - - 0 1",                              5, 674624},
    {"r3k2r/Pppp1ppp/1b3nbN/nP6/BBP1P3/q4N2/Pp1P2PP/R2Q1RK1 w kq - 0 1",       4, 422333},
    {"rnbq1k1r/pp1Pbppp/2p5/8/2B5/8/PPP1NnPP/RNBQK2R w KQ - 1 8",              4, 2103487},
    {"r4rk1/1pp1qppp/p1np1n2/2b1p1B1/2B1P1b1/P1NP1N2/1PP1QPPP/R4RK1 w - - 0 10", 4, 3894594},
};

bool runPerftSuite() {
    bool allOk = true;
    for (const PerftCase& pc : PERFT_SUITE) {
        Board board;
        board.setFromFen(pc.fen);
        auto t0 = chrono::steady_clock::now();
        uint64_t n = perft(board, pc.depth);
        auto ms = chrono::duration_cast<chrono::milliseconds>(chrono::steady_clock::now() - t0).count();
        bool ok = (n == pc.expected);
        allOk &= ok;
        cout << (ok ? "OK   " : "FAIL ") << "depth " << pc.depth << "  " << n
             << " (expected " << pc.expected << ")  " << ms << " ms  " << pc.fen << "\n";
    }
    cout << (allOk ? "perft: all passed\n" : "perft: FAILURES\n");
    return allOk;
}

// Fixed-depth searches over a few varied positions; reports total time and nodes.
void runBench(int depth) {
    static const char* BENCH_FENS[] = {
        "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1",
        "r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R w KQkq - 0 1",
        "r4rk1/1pp1qppp/p1np1n2/2b1p1B1/2B1P1b1/P1NP1N2/1PP1QPPP/R4RK1 w - - 0 10",
        "8/2p5/3p4/KP5r/1R3p1k/8/4P1P1/8 w - - 0 1",
        "r1bqkb1r/pppp1ppp/2n2n2/4p3/2B1P3/5N2/PPPP1PPP/RNBQK2R w KQkq - 4 4",
    };
    auto t0 = chrono::steady_clock::now();
    for (const char* fen : BENCH_FENS) {
        Board board;
        board.setFromFen(fen);
        Move best = board.getBestMoveTime(depth, 0);
        cout << "bestmove " << board.moveToUci(best) << "  " << fen << "\n";
    }
    auto ms = chrono::duration_cast<chrono::milliseconds>(chrono::steady_clock::now() - t0).count();
    cout << "bench depth " << depth << ": " << ms << " ms\n";
}
