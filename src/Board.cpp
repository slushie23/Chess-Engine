// Board state: setup, FEN, hashing, and making/undoing moves.
#include "../include/Board.h"
#include "../include/Pieces.h"
#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <iostream>
#include <random>
#include <sstream>

using namespace std;

Board::Board() {
    initZobrist();
    transpositionTable.resize(TT_SIZE);
    clearSearchState();
    resetToStart();
}

void Board::resetToStart() {
    char initial[8][8] = {
        {'r','n','b','q','k','b','n','r'},
        {'p','p','p','p','p','p','p','p'},
        {'.','.','.','.','.','.','.','.'},
        {'.','.','.','.','.','.','.','.'},
        {'.','.','.','.','.','.','.','.'},
        {'.','.','.','.','.','.','.','.'},
        {'P','P','P','P','P','P','P','P'},
        {'R','N','B','Q','K','B','N','R'}
    };
    for (int i = 0; i < 8; i++)
        for (int j = 0; j < 8; j++)
            board[i][j] = initial[i][j];

    castleRights = WK_CASTLE | WQ_CASTLE | BK_CASTLE | BQ_CASTLE;
    epFile = -1;
    kingR[0] = 7; kingC[0] = 4;
    kingR[1] = 0; kingC[1] = 4;
    halfMoveClock = 0;
    whiteTurn = true;
    hash = computeHash();
    hashHistory.clear();
}

void Board::setFromFen(const std::string& fen) {
    for (int i = 0; i < 8; i++)
        for (int j = 0; j < 8; j++)
            board[i][j] = '.';
    castleRights = 0;
    epFile = -1;
    kingR[0] = kingC[0] = kingR[1] = kingC[1] = -1;
    hashHistory.clear();
    halfMoveClock = 0;

    istringstream ss(fen);
    string pieces, side, castling, ep;
    ss >> pieces >> side >> castling >> ep;
    int halfMove = 0;
    ss >> halfMove;
    halfMoveClock = halfMove;

    // Piece placement: FEN rank 8 first (row 0 in our array)
    int r = 0, c = 0;
    for (char ch : pieces) {
        if (ch == '/') { r++; c = 0; }
        else if (isdigit(ch)) c += ch - '0';
        else {
            if (ch == 'K') { kingR[0] = r; kingC[0] = c; }
            if (ch == 'k') { kingR[1] = r; kingC[1] = c; }
            board[r][c++] = ch;
        }
    }

    whiteTurn = (side == "w");

    for (char ch : castling) {
        if      (ch == 'K') castleRights |= WK_CASTLE;
        else if (ch == 'Q') castleRights |= WQ_CASTLE;
        else if (ch == 'k') castleRights |= BK_CASTLE;
        else if (ch == 'q') castleRights |= BQ_CASTLE;
    }

    if (ep.size() >= 2 && ep[0] != '-')
        epFile = ep[0] - 'a';

    hash = computeHash();
    if (!whiteTurn) hash ^= zobristSideToMove;
}

Move Board::parseUciMove(const std::string& uci) {
    Move m;
    m.fromC = uci[0] - 'a';
    m.fromR = 8 - (uci[1] - '0');
    m.toC   = uci[2] - 'a';
    m.toR   = 8 - (uci[3] - '0');

    if (uci.size() >= 5) {
        char p = uci[4];
        char piece = board[m.fromR][m.fromC];
        m.promotion = isWhitePiece(piece) ? (char)toupper(p) : (char)pieceType(p);
    }

    char piece = board[m.fromR][m.fromC];
    if ((piece == 'P' || piece == 'p') && m.fromC != m.toC && board[m.toR][m.toC] == '.')
        m.enPassant = true;

    return m;
}

std::string Board::moveToUci(const Move& m) const {
    std::string s;
    s += char('a' + m.fromC);
    s += char('0' + 8 - m.fromR);
    s += char('a' + m.toC);
    s += char('0' + 8 - m.toR);
    if (m.promotion != '.') s += (char)pieceType(m.promotion);
    return s;
}

int Board::pieceIndex(char piece) const {
    switch (piece) {
        case 'P': return 0; case 'N': return 1; case 'B': return 2;
        case 'R': return 3; case 'Q': return 4; case 'K': return 5;
        case 'p': return 6; case 'n': return 7; case 'b': return 8;
        case 'r': return 9; case 'q': return 10; case 'k': return 11;
        default:  return -1;
    }
}

void Board::initZobrist() {
    mt19937_64 rng(0xDEADBEEFCAFEBABEULL);
    for (int p = 0; p < 12; p++)
        for (int sq = 0; sq < 64; sq++)
            zobristTable[p][sq] = rng();
    zobristSideToMove = rng();
    for (int i = 0; i < 4; i++)
        zobristCastle[i] = rng();
    for (int i = 0; i < 8; i++)
        zobristEP[i] = rng();
}

uint64_t Board::computeHash() const {
    uint64_t h = 0;
    for (int r = 0; r < 8; r++)
        for (int c = 0; c < 8; c++)
            if (board[r][c] != '.')
                h ^= zobristTable[pieceIndex(board[r][c])][r * 8 + c];
    for (int i = 0; i < 4; i++)
        if (castleRights & (1 << i))
            h ^= zobristCastle[i];
    if (epFile >= 0)
        h ^= zobristEP[epFile];
    return h;
}

void Board::printBoard() {
    for (int i = 0; i < 8; i++) {
        for (int j = 0; j < 8; j++)
            cout << board[i][j] << " ";
        cout << endl;
    }
}

void Board::movePiece(int fromR, int fromC, int toR, int toC) {
    if (board[fromR][fromC] == '.') {
        cout << "No piece at the source position!" << endl;
        return;
    }
    if (toR < 0 || toR >= 8 || toC < 0 || toC >= 8) {
        cout << "Destination position is out of bounds!" << endl;
        return;
    }

    char fromPiece = board[fromR][fromC];
    bool isCastling = (fromPiece == 'K' || fromPiece == 'k')
                   && fromR == toR && abs(toC - fromC) == 2;

    if (!isCastling) {
        if (!isValidMove(fromR, fromC, toR, toC)) {
            cout << "Invalid move!" << endl;
            return;
        }
        char toPiece = board[toR][toC];
        if (toPiece != '.' && ((isWhitePiece(fromPiece) && isWhitePiece(toPiece)) ||
                               (isBlackPiece(fromPiece) && isBlackPiece(toPiece)))) {
            cout << "Cannot capture your own piece!" << endl;
            return;
        }
    }

    Move m = {fromR, fromC, toR, toC};
    if ((fromPiece == 'P' && toR == 0) || (fromPiece == 'p' && toR == 7))
        m.promotion = isWhitePiece(fromPiece) ? 'Q' : 'q';
    if ((fromPiece == 'P' || fromPiece == 'p') && fromC != toC && board[toR][toC] == '.')
        m.enPassant = true;
    makeMove(m);
}

void Board::makeMove(Move& move) {
    hashHistory.push_back(hash); // record pre-move position for repetition detection
    char moving = board[move.fromR][move.fromC];
    move.captured = board[move.toR][move.toC];
    move.prevCastleRights = castleRights;
    move.prevEpFile = epFile;
    move.prevHalfMoveClock = halfMoveClock;
    if (moving == 'P' || moving == 'p' || move.captured != '.' || move.enPassant)
        halfMoveClock = 0;
    else
        halfMoveClock++;

    // XOR out old ep and castle contributions
    if (epFile >= 0) hash ^= zobristEP[epFile];
    for (int i = 0; i < 4; i++)
        if (castleRights & (1 << i))
            hash ^= zobristCastle[i];

    // Revoke rights when king or rook moves
    if (moving == 'K') castleRights &= ~(WK_CASTLE | WQ_CASTLE);
    if (moving == 'k') castleRights &= ~(BK_CASTLE | BQ_CASTLE);
    if (moving == 'R') {
        if (move.fromR == 7 && move.fromC == 7) castleRights &= ~WK_CASTLE;
        if (move.fromR == 7 && move.fromC == 0) castleRights &= ~WQ_CASTLE;
    }
    if (moving == 'r') {
        if (move.fromR == 0 && move.fromC == 7) castleRights &= ~BK_CASTLE;
        if (move.fromR == 0 && move.fromC == 0) castleRights &= ~BQ_CASTLE;
    }
    // Revoke rights when a rook is captured on its home square
    if (move.captured == 'R') {
        if (move.toR == 7 && move.toC == 7) castleRights &= ~WK_CASTLE;
        if (move.toR == 7 && move.toC == 0) castleRights &= ~WQ_CASTLE;
    }
    if (move.captured == 'r') {
        if (move.toR == 0 && move.toC == 7) castleRights &= ~BK_CASTLE;
        if (move.toR == 0 && move.toC == 0) castleRights &= ~BQ_CASTLE;
    }

    // XOR in new castling rights contribution
    for (int i = 0; i < 4; i++)
        if (castleRights & (1 << i))
            hash ^= zobristCastle[i];

    // Update piece hash
    hash ^= zobristTable[pieceIndex(moving)][move.fromR * 8 + move.fromC];
    if (move.captured != '.')
        hash ^= zobristTable[pieceIndex(move.captured)][move.toR * 8 + move.toC];
    hash ^= zobristTable[pieceIndex(moving)][move.toR * 8 + move.toC];
    hash ^= zobristSideToMove;

    board[move.toR][move.toC]    = moving;
    board[move.fromR][move.fromC] = '.';
    if (moving == 'K') { kingR[0] = move.toR; kingC[0] = move.toC; }
    if (moving == 'k') { kingR[1] = move.toR; kingC[1] = move.toC; }

    // En passant: remove the captured pawn from the side square
    if (move.enPassant) {
        char capturedPawn = (moving == 'P') ? 'p' : 'P';
        hash ^= zobristTable[pieceIndex(capturedPawn)][move.fromR * 8 + move.toC];
        board[move.fromR][move.toC] = '.';
    }

    // Set new ep file: only after a double pawn push
    if (moving == 'P' && move.fromR == 6 && move.toR == 4)
        epFile = move.toC;
    else if (moving == 'p' && move.fromR == 1 && move.toR == 3)
        epFile = move.toC;
    else
        epFile = -1;
    if (epFile >= 0) hash ^= zobristEP[epFile];

    // Castling: also move the rook
    if (moving == 'K' && move.fromC == 4 && abs(move.toC - 4) == 2) {
        if (move.toC == 6) { // kingside
            hash ^= zobristTable[pieceIndex('R')][7*8+7];
            hash ^= zobristTable[pieceIndex('R')][7*8+5];
            board[7][5] = 'R'; board[7][7] = '.';
        } else {             // queenside
            hash ^= zobristTable[pieceIndex('R')][7*8+0];
            hash ^= zobristTable[pieceIndex('R')][7*8+3];
            board[7][3] = 'R'; board[7][0] = '.';
        }
    }
    if (moving == 'k' && move.fromC == 4 && abs(move.toC - 4) == 2) {
        if (move.toC == 6) { // kingside
            hash ^= zobristTable[pieceIndex('r')][0*8+7];
            hash ^= zobristTable[pieceIndex('r')][0*8+5];
            board[0][5] = 'r'; board[0][7] = '.';
        } else {             // queenside
            hash ^= zobristTable[pieceIndex('r')][0*8+0];
            hash ^= zobristTable[pieceIndex('r')][0*8+3];
            board[0][3] = 'r'; board[0][0] = '.';
        }
    }

    // Promotion: swap pawn on destination for the promoted piece
    if (move.promotion != '.') {
        hash ^= zobristTable[pieceIndex(moving)][move.toR * 8 + move.toC];
        hash ^= zobristTable[pieceIndex(move.promotion)][move.toR * 8 + move.toC];
        board[move.toR][move.toC] = move.promotion;
    }
}

void Board::undoMove(const Move& move) {
    hashHistory.pop_back();
    halfMoveClock = move.prevHalfMoveClock;
    char moving = board[move.toR][move.toC];
    // If this was a promotion, the piece to put back at fromR,fromC is the pawn
    char originalPiece = (move.promotion != '.')
                       ? (isWhitePiece(move.promotion) ? 'P' : 'p')
                       : moving;

    // Undo rook movement for castling (before restoring king position)
    if (moving == 'K' && move.fromC == 4 && abs(move.toC - 4) == 2) {
        if (move.toC == 6) {
            hash ^= zobristTable[pieceIndex('R')][7*8+5];
            hash ^= zobristTable[pieceIndex('R')][7*8+7];
            board[7][7] = 'R'; board[7][5] = '.';
        } else {
            hash ^= zobristTable[pieceIndex('R')][7*8+3];
            hash ^= zobristTable[pieceIndex('R')][7*8+0];
            board[7][0] = 'R'; board[7][3] = '.';
        }
    }
    if (moving == 'k' && move.fromC == 4 && abs(move.toC - 4) == 2) {
        if (move.toC == 6) {
            hash ^= zobristTable[pieceIndex('r')][0*8+5];
            hash ^= zobristTable[pieceIndex('r')][0*8+7];
            board[0][7] = 'r'; board[0][5] = '.';
        } else {
            hash ^= zobristTable[pieceIndex('r')][0*8+3];
            hash ^= zobristTable[pieceIndex('r')][0*8+0];
            board[0][0] = 'r'; board[0][3] = '.';
        }
    }

    // Undo piece hash (use originalPiece so promotion is correctly reversed)
    hash ^= zobristTable[pieceIndex(moving)][move.toR * 8 + move.toC];
    hash ^= zobristTable[pieceIndex(originalPiece)][move.fromR * 8 + move.fromC];
    if (move.captured != '.' && !move.enPassant)
        hash ^= zobristTable[pieceIndex(move.captured)][move.toR * 8 + move.toC];
    hash ^= zobristSideToMove;

    board[move.fromR][move.fromC] = originalPiece;
    if (originalPiece == 'K') { kingR[0] = move.fromR; kingC[0] = move.fromC; }
    if (originalPiece == 'k') { kingR[1] = move.fromR; kingC[1] = move.fromC; }
    board[move.toR][move.toC]     = move.enPassant ? '.' : move.captured;

    // Restore the en-passant captured pawn to its original square
    if (move.enPassant) {
        char capturedPawn = (originalPiece == 'P') ? 'p' : 'P';
        hash ^= zobristTable[pieceIndex(capturedPawn)][move.fromR * 8 + move.toC];
        board[move.fromR][move.toC] = capturedPawn;
    }

    // Restore ep file
    if (epFile >= 0) hash ^= zobristEP[epFile];
    epFile = move.prevEpFile;
    if (epFile >= 0) hash ^= zobristEP[epFile];

    // Restore castling rights
    for (int i = 0; i < 4; i++)
        if (castleRights & (1 << i))
            hash ^= zobristCastle[i];
    castleRights = move.prevCastleRights;
    for (int i = 0; i < 4; i++)
        if (castleRights & (1 << i))
            hash ^= zobristCastle[i];
}
