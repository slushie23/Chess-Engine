// Move rules: legal move generation, attack detection, and single-move validation.
#include "../include/Board.h"
#include "../include/Pieces.h"
#include <cstdlib>

using namespace std;

std::vector<Move> Board::generateAllMoves(bool whiteTurn, bool capturesOnly) {
    static const int knightDirs[8][2] = {{-2,-1},{-2,1},{-1,-2},{-1,2},{1,-2},{1,2},{2,-1},{2,1}};
    static const int kingDirs[8][2]   = {{-1,-1},{-1,0},{-1,1},{0,-1},{0,1},{1,-1},{1,0},{1,1}};
    static const int diagDirs[4][2]   = {{-1,-1},{-1,1},{1,-1},{1,1}};
    static const int orthDirs[4][2]   = {{-1,0},{1,0},{0,-1},{0,1}};

    std::vector<Move> moves;
    moves.reserve(capturesOnly ? 16 : 64);

    auto isEnemy = [&](char t) {
        return t != '.' && (whiteTurn ? isBlackPiece(t) : isWhitePiece(t));
    };
    // A move can only expose our own king if we're already in check, the king itself
    // moves, it's en passant, or the moving piece shares a line with the king (a possible
    // pin). Only those need the make/test/undo check; every other move is legal as-is.
    const int side = whiteTurn ? 0 : 1;
    const int kr = kingR[side], kc = kingC[side];
    const bool inCheck = isInCheck(whiteTurn);
    auto tryAdd = [&](Move m) {
        int dr = m.fromR - kr, dc = m.fromC - kc;
        bool mayExposeKing = inCheck || m.enPassant ||
                             dr == 0 || dc == 0 || dr == dc || dr == -dc;
        if (!mayExposeKing) {
            m.captured = board[m.toR][m.toC];
            moves.push_back(m);
            return;
        }
        makeMove(m);
        if (!isInCheck(whiteTurn)) moves.push_back(m);
        undoMove(m);
    };
    // Single-square moves (knight, king): empty squares unless capturesOnly, or enemy pieces
    auto addSteps = [&](int r, int c, const int (*dirs)[2], int n) {
        for (int i = 0; i < n; i++) {
            int tr = r + dirs[i][0], tc = c + dirs[i][1];
            if (tr < 0 || tr >= 8 || tc < 0 || tc >= 8) continue;
            char t = board[tr][tc];
            if ((t == '.' && !capturesOnly) || isEnemy(t)) tryAdd(Move{r, c, tr, tc});
        }
    };
    // Sliding moves (bishop, rook, queen): walk each ray until blocked
    auto addSlides = [&](int r, int c, const int (*dirs)[2], int n) {
        for (int i = 0; i < n; i++) {
            int tr = r + dirs[i][0], tc = c + dirs[i][1];
            while (tr >= 0 && tr < 8 && tc >= 0 && tc < 8) {
                char t = board[tr][tc];
                if (t == '.') {
                    if (!capturesOnly) tryAdd(Move{r, c, tr, tc});
                } else {
                    if (isEnemy(t)) tryAdd(Move{r, c, tr, tc});
                    break;
                }
                tr += dirs[i][0]; tc += dirs[i][1];
            }
        }
    };

    const int dir      = whiteTurn ? -1 : 1;
    const int startRow = whiteTurn ? 6 : 1;
    const int promoRow = whiteTurn ? 0 : 7;
    const int epRow    = whiteTurn ? 3 : 4; // row a pawn must be on to capture en passant
    const char* promos = whiteTurn ? "QRBN" : "qrbn";

    auto addPawnMove = [&](int r, int c, int tr, int tc) {
        if (tr == promoRow) {
            for (int i = 0; i < 4; i++) {
                Move m = {r, c, tr, tc};
                m.promotion = promos[i];
                tryAdd(m);
            }
        } else {
            tryAdd(Move{r, c, tr, tc});
        }
    };

    for (int r = 0; r < 8; r++) {
        for (int c = 0; c < 8; c++) {
            char piece = board[r][c];
            if (piece == '.') continue;
            if (whiteTurn  && isBlackPiece(piece)) continue;
            if (!whiteTurn && isWhitePiece(piece)) continue;

            switch (pieceType(piece)) {
                case 'p': {
                    int nr = r + dir;
                    if (!capturesOnly && board[nr][c] == '.') {
                        addPawnMove(r, c, nr, c);
                        if (r == startRow && board[r + 2 * dir][c] == '.')
                            tryAdd(Move{r, c, r + 2 * dir, c});
                    }
                    for (int dc = -1; dc <= 1; dc += 2) {
                        int tc = c + dc;
                        if (tc < 0 || tc >= 8) continue;
                        if (isEnemy(board[nr][tc])) {
                            addPawnMove(r, c, nr, tc);
                        } else if (!capturesOnly && board[nr][tc] == '.' &&
                                   epFile == tc && r == epRow) {
                            Move m = {r, c, nr, tc};
                            m.enPassant = true;
                            tryAdd(m);
                        }
                    }
                    break;
                }
                case 'n': addSteps(r, c, knightDirs, 8); break;
                case 'b': addSlides(r, c, diagDirs, 4); break;
                case 'r': addSlides(r, c, orthDirs, 4); break;
                case 'q': addSlides(r, c, diagDirs, 4); addSlides(r, c, orthDirs, 4); break;
                case 'k': addSteps(r, c, kingDirs, 8); break;
            }
        }
    }

    if (capturesOnly) return moves;

    // Castling: checked separately because king must not pass through check
    if (whiteTurn) {
        // Kingside: e1-f1-g1 must be empty and unattacked; rook on h1
        if ((castleRights & WK_CASTLE) &&
            board[7][5] == '.' && board[7][6] == '.' &&
            !isSquareAttacked(7, 4, false) &&
            !isSquareAttacked(7, 5, false)) {
            Move m = {7, 4, 7, 6};
            makeMove(m);
            if (!isInCheck(true)) moves.push_back(m);
            undoMove(m);
        }
        // Queenside: b1-c1-d1 empty; d1-c1 unattacked; rook on a1
        if ((castleRights & WQ_CASTLE) &&
            board[7][1] == '.' && board[7][2] == '.' && board[7][3] == '.' &&
            !isSquareAttacked(7, 4, false) &&
            !isSquareAttacked(7, 3, false)) {
            Move m = {7, 4, 7, 2};
            makeMove(m);
            if (!isInCheck(true)) moves.push_back(m);
            undoMove(m);
        }
    } else {
        // Kingside: e8-f8-g8
        if ((castleRights & BK_CASTLE) &&
            board[0][5] == '.' && board[0][6] == '.' &&
            !isSquareAttacked(0, 4, true) &&
            !isSquareAttacked(0, 5, true)) {
            Move m = {0, 4, 0, 6};
            makeMove(m);
            if (!isInCheck(false)) moves.push_back(m);
            undoMove(m);
        }
        // Queenside: b8-c8-d8
        if ((castleRights & BQ_CASTLE) &&
            board[0][1] == '.' && board[0][2] == '.' && board[0][3] == '.' &&
            !isSquareAttacked(0, 4, true) &&
            !isSquareAttacked(0, 3, true)) {
            Move m = {0, 4, 0, 2};
            makeMove(m);
            if (!isInCheck(false)) moves.push_back(m);
            undoMove(m);
        }
    }

    return moves;
}

bool Board::isSquareAttacked(int r, int c, bool byWhite) const {
    if (byWhite) {
        if (r + 1 < 8) {
            if (c - 1 >= 0 && board[r+1][c-1] == 'P') return true;
            if (c + 1 < 8 && board[r+1][c+1] == 'P') return true;
        }
    } else {
        if (r - 1 >= 0) {
            if (c - 1 >= 0 && board[r-1][c-1] == 'p') return true;
            if (c + 1 < 8 && board[r-1][c+1] == 'p') return true;
        }
    }

    char knight = byWhite ? 'N' : 'n';
    static const int knightDirs[8][2] = {
        {-2,-1},{-2,1},{-1,-2},{-1,2},{1,-2},{1,2},{2,-1},{2,1}
    };
    for (auto& d : knightDirs) {
        int nr = r + d[0], nc = c + d[1];
        if (nr >= 0 && nr < 8 && nc >= 0 && nc < 8 && board[nr][nc] == knight)
            return true;
    }

    char bishop = byWhite ? 'B' : 'b';
    char queen  = byWhite ? 'Q' : 'q';
    static const int diagDirs[4][2] = {{-1,-1},{-1,1},{1,-1},{1,1}};
    for (auto& d : diagDirs) {
        int nr = r + d[0], nc = c + d[1];
        while (nr >= 0 && nr < 8 && nc >= 0 && nc < 8) {
            if (board[nr][nc] != '.') {
                if (board[nr][nc] == bishop || board[nr][nc] == queen) return true;
                break;
            }
            nr += d[0]; nc += d[1];
        }
    }

    char rook = byWhite ? 'R' : 'r';
    static const int orthDirs[4][2] = {{-1,0},{1,0},{0,-1},{0,1}};
    for (auto& d : orthDirs) {
        int nr = r + d[0], nc = c + d[1];
        while (nr >= 0 && nr < 8 && nc >= 0 && nc < 8) {
            if (board[nr][nc] != '.') {
                if (board[nr][nc] == rook || board[nr][nc] == queen) return true;
                break;
            }
            nr += d[0]; nc += d[1];
        }
    }

    char king = byWhite ? 'K' : 'k';
    static const int kingDirs[8][2] = {
        {-1,-1},{-1,0},{-1,1},{0,-1},{0,1},{1,-1},{1,0},{1,1}
    };
    for (auto& d : kingDirs) {
        int nr = r + d[0], nc = c + d[1];
        if (nr >= 0 && nr < 8 && nc >= 0 && nc < 8 && board[nr][nc] == king)
            return true;
    }

    return false;
}

bool Board::hasNonPawnMaterial(bool white) const {
    for (const auto& row : board)
        for (char p : row)
            if ((white ? isWhitePiece(p) : isBlackPiece(p)) && pieceType(p) != 'p' && pieceType(p) != 'k')
                return true;
    return false;
}

bool Board::isInCheck(bool white) const {
    int side = white ? 0 : 1;
    if (kingR[side] < 0) return false;
    return isSquareAttacked(kingR[side], kingC[side], !white);
}

bool Board::isValidMove(int fromR, int fromC, int toR, int toC) {
    if (toR < 0 || toR >= 8 || toC < 0 || toC >= 8)
        return false;

    char piece = board[fromR][fromC];
    if (piece == '.') return false;

    char target = board[toR][toC];
    if (target != '.') {
        if ((isWhitePiece(piece) && isWhitePiece(target)) ||
            (isBlackPiece(piece) && isBlackPiece(target)))
            return false;
    }

    switch (pieceType(piece)) {
        case 'p': return isValidPawnMove(fromR, fromC, toR, toC);
        case 'n': return isValidKnightMove(fromR, fromC, toR, toC);
        case 'r': return isValidRookMove(fromR, fromC, toR, toC);
        case 'b': return isValidBishopMove(fromR, fromC, toR, toC);
        case 'q': return isValidQueenMove(fromR, fromC, toR, toC);
        case 'k': return isValidKingMove(fromR, fromC, toR, toC);
    }
    return false;
}

bool Board::isValidPawnMove(int fromR, int fromC, int toR, int toC) {
    char piece = board[fromR][fromC];
    int dRow = toR - fromR;
    int dCol = toC - fromC;

    if (piece == 'P') {
        if (dCol == 0 && dRow == -1 && board[toR][toC] == '.') return true;
        if (dCol == 0 && dRow == -2 && fromR == 6 &&
            board[toR][toC] == '.' && board[fromR-1][fromC] == '.') return true;
        if (abs(dCol) == 1 && dRow == -1 && isBlackPiece(board[toR][toC])) return true;
        // En passant
        if (abs(dCol) == 1 && dRow == -1 && board[toR][toC] == '.' &&
            epFile == toC && fromR == 3) return true;
    }
    if (piece == 'p') {
        if (dCol == 0 && dRow == 1 && board[toR][toC] == '.') return true;
        if (dCol == 0 && dRow == 2 && fromR == 1 &&
            board[toR][toC] == '.' && board[fromR+1][fromC] == '.') return true;
        if (abs(dCol) == 1 && dRow == 1 && isWhitePiece(board[toR][toC])) return true;
        // En passant
        if (abs(dCol) == 1 && dRow == 1 && board[toR][toC] == '.' &&
            epFile == toC && fromR == 4) return true;
    }
    return false;
}

bool Board::isValidKnightMove(int fromR, int fromC, int toR, int toC) {
    int dRow = abs(toR - fromR);
    int dCol = abs(toC - fromC);
    return (dRow == 2 && dCol == 1) || (dRow == 1 && dCol == 2);
}

bool Board::isValidRookMove(int fromR, int fromC, int toR, int toC) {
    if (fromR != toR && fromC != toC) return false;

    int stepR = (toR == fromR) ? 0 : (toR > fromR ? 1 : -1);
    int stepC = (toC == fromC) ? 0 : (toC > fromC ? 1 : -1);

    int r = fromR + stepR, c = fromC + stepC;
    while (r != toR || c != toC) {
        if (board[r][c] != '.') return false;
        r += stepR; c += stepC;
    }
    return true;
}

bool Board::isValidBishopMove(int fromR, int fromC, int toR, int toC) {
    if (abs(toR - fromR) != abs(toC - fromC)) return false;

    int stepR = (toR > fromR) ? 1 : -1;
    int stepC = (toC > fromC) ? 1 : -1;

    int r = fromR + stepR, c = fromC + stepC;
    while (r != toR && c != toC) {
        if (board[r][c] != '.') return false;
        r += stepR; c += stepC;
    }
    return true;
}

bool Board::isValidQueenMove(int fromR, int fromC, int toR, int toC) {
    return isValidRookMove(fromR, fromC, toR, toC) ||
           isValidBishopMove(fromR, fromC, toR, toC);
}

bool Board::isValidKingMove(int fromR, int fromC, int toR, int toC) {
    int dRow = abs(toR - fromR);
    int dCol = abs(toC - fromC);
    return dRow <= 1 && dCol <= 1 && !(dRow == 0 && dCol == 0);
}
