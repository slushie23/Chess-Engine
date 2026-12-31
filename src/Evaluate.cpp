// Static evaluation: material, piece-square tables, mobility, king safety, pawns.
#include "../include/Board.h"
#include "../include/Pieces.h"
#include <algorithm>

using namespace std;

// Piece-square tables (PST[0] = own back rank, PST[7] = opponent's back rank).
// White: pstRow = 7 - boardRow.  Black: pstRow = boardRow.
static const int pawnPST[8][8] = {
    {  0,  0,  0,  0,  0,  0,  0,  0},
    {  5, 10, 10,-20,-20, 10, 10,  5},
    {  5, -5,-10,  0,  0,-10, -5,  5},
    {  0,  0,  0, 20, 20,  0,  0,  0},
    {  5,  5, 10, 25, 25, 10,  5,  5},
    { 10, 10, 20, 30, 30, 20, 10, 10},
    { 50, 50, 50, 50, 50, 50, 50, 50},
    {  0,  0,  0,  0,  0,  0,  0,  0},
};
static const int knightPST[8][8] = {
    {-50,-40,-30,-30,-30,-30,-40,-50},
    {-40,-20,  0,  5,  5,  0,-20,-40},
    {-30,  5, 10, 15, 15, 10,  5,-30},
    {-30,  0, 15, 20, 20, 15,  0,-30},
    {-30,  5, 15, 20, 20, 15,  5,-30},
    {-30,  0, 10, 15, 15, 10,  0,-30},
    {-40,-20,  0,  0,  0,  0,-20,-40},
    {-50,-40,-30,-30,-30,-30,-40,-50},
};
static const int bishopPST[8][8] = {
    {-20,-10,-10,-10,-10,-10,-10,-20},
    {-10,  5,  0,  0,  0,  0,  5,-10},
    {-10, 10, 10, 10, 10, 10, 10,-10},
    {-10,  0, 10, 10, 10, 10,  0,-10},
    {-10,  5,  5, 10, 10,  5,  5,-10},
    {-10,  0,  5, 10, 10,  5,  0,-10},
    {-10,  0,  0,  0,  0,  0,  0,-10},
    {-20,-10,-10,-10,-10,-10,-10,-20},
};
static const int rookPST[8][8] = {
    {  0,  0,  0,  5,  5,  0,  0,  0},
    { -5,  0,  0,  0,  0,  0,  0, -5},
    { -5,  0,  0,  0,  0,  0,  0, -5},
    { -5,  0,  0,  0,  0,  0,  0, -5},
    { -5,  0,  0,  0,  0,  0,  0, -5},
    { -5,  0,  0,  0,  0,  0,  0, -5},
    {  5, 10, 10, 10, 10, 10, 10,  5},
    {  0,  0,  0,  0,  0,  0,  0,  0},
};
static const int queenPST[8][8] = {
    {-20,-10,-10, -5, -5,-10,-10,-20},
    {-10,  0,  5,  0,  0,  0,  0,-10},
    {-10,  5,  5,  5,  5,  5,  0,-10},
    {  0,  0,  5,  5,  5,  5,  0, -5},
    { -5,  0,  5,  5,  5,  5,  0, -5},
    {-10,  0,  5,  5,  5,  5,  0,-10},
    {-10,  0,  0,  0,  0,  0,  0,-10},
    {-20,-10,-10, -5, -5,-10,-10,-20},
};
static const int kingPST[8][8] = {
    { 20, 30, 10,  0,  0, 10, 30, 20},
    { 20, 20,  0,  0,  0,  0, 20, 20},
    {-10,-20,-20,-20,-20,-20,-20,-10},
    {-20,-30,-30,-40,-40,-30,-30,-20},
    {-30,-40,-40,-50,-50,-40,-40,-30},
    {-30,-40,-40,-50,-50,-40,-40,-30},
    {-30,-40,-40,-50,-50,-40,-40,-30},
    {-30,-40,-40,-50,-50,-40,-40,-30},
};

static const int kingEndgamePST[8][8] = {
    {-50,-40,-30,-20,-20,-30,-40,-50},
    {-30,-20,-10,  0,  0,-10,-20,-30},
    {-30,-10, 20, 30, 30, 20,-10,-30},
    {-30,-10, 30, 40, 40, 30,-10,-30},
    {-30,-10, 30, 40, 40, 30,-10,-30},
    {-30,-10, 20, 30, 30, 20,-10,-30},
    {-30,-30,  0,  0,  0,  0,-30,-30},
    {-50,-30,-30,-30,-30,-30,-30,-50},
};

static const int passedPawnBonus[8] = {0, 10, 20, 35, 60, 90, 120, 0};

int Board::kingSafety(bool white, uint64_t enemyAttacks, const int pawnsPerFile[8]) const {
    char pawn = white ? 'P' : 'p';
    int kr = kingR[white ? 0 : 1], kc = kingC[white ? 0 : 1];
    if (kr == -1) return 0;

    int score = 0;

    int shieldRow = white ? kr - 1 : kr + 1;
    if (shieldRow >= 0 && shieldRow < 8) {
        for (int dc = -1; dc <= 1; dc++) {
            int fc = kc + dc;
            if (fc >= 0 && fc < 8 && board[shieldRow][fc] == pawn)
                score += 10;
        }
    }

    // Penalise open files next to the king
    for (int dc = -1; dc <= 1; dc++) {
        int fc = kc + dc;
        if (fc < 0 || fc >= 8) continue;
        if (pawnsPerFile[fc] == 0) score -= 20;
    }

    // Penalise enemy attacks on the king and its surrounding squares
    for (int dr = -1; dr <= 1; dr++) {
        for (int dc = -1; dc <= 1; dc++) {
            int zr = kr + dr, zc = kc + dc;
            if (zr < 0 || zr >= 8 || zc < 0 || zc >= 8) continue;
            if ((enemyAttacks >> (zr * 8 + zc)) & 1)
                score -= 8;
        }
    }

    return score;
}

// Returns the piece's mobility (squares it can move to) and marks every square it
// attacks in `attacks`, including squares held by its own side. The attack map lets
// kingSafety() avoid calling isSquareAttacked() for each square around the king.
int Board::countMobility(int r, int c, uint64_t& attacks) const {
    char piece = board[r][c];
    bool white = isWhitePiece(piece);
    char lower = pieceType(piece);
    int count = 0;

    auto canLand = [&](int nr, int nc) {
        char t = board[nr][nc];
        return t == '.' || (white ? isBlackPiece(t) : isWhitePiece(t));
    };
    auto mark = [&](int nr, int nc) { attacks |= 1ULL << (nr * 8 + nc); };

    if (lower == 'p') {
        int dir = white ? -1 : 1;
        int nr = r + dir;
        if (nr >= 0 && nr < 8) {
            if (board[nr][c] == '.') count++;
            if (c > 0) { mark(nr, c-1); if (board[nr][c-1] != '.' && canLand(nr, c-1)) count++; }
            if (c < 7) { mark(nr, c+1); if (board[nr][c+1] != '.' && canLand(nr, c+1)) count++; }
        }
    } else if (lower == 'n') {
        static const int nd[8][2] = {{-2,-1},{-2,1},{-1,-2},{-1,2},{1,-2},{1,2},{2,-1},{2,1}};
        for (auto& d : nd) {
            int nr = r+d[0], nc = c+d[1];
            if (nr>=0&&nr<8&&nc>=0&&nc<8) { mark(nr, nc); if (canLand(nr,nc)) count++; }
        }
    } else if (lower == 'k') {
        // King mobility intentionally excluded to avoid incentivising early king movement
        static const int kd[8][2] = {{-1,-1},{-1,0},{-1,1},{0,-1},{0,1},{1,-1},{1,0},{1,1}};
        for (auto& d : kd) {
            int nr = r+d[0], nc = c+d[1];
            if (nr>=0&&nr<8&&nc>=0&&nc<8) mark(nr, nc);
        }
    }
    if (lower == 'b' || lower == 'q') {
        static const int dd[4][2] = {{-1,-1},{-1,1},{1,-1},{1,1}};
        for (auto& d : dd) {
            int nr = r+d[0], nc = c+d[1];
            while (nr>=0&&nr<8&&nc>=0&&nc<8) {
                mark(nr, nc);
                if (board[nr][nc] == '.') { count++; nr+=d[0]; nc+=d[1]; }
                else { if (canLand(nr,nc)) count++; break; }
            }
        }
    }
    if (lower == 'r' || lower == 'q') {
        static const int od[4][2] = {{-1,0},{1,0},{0,-1},{0,1}};
        for (auto& d : od) {
            int nr = r+d[0], nc = c+d[1];
            while (nr>=0&&nr<8&&nc>=0&&nc<8) {
                mark(nr, nc);
                if (board[nr][nc] == '.') { count++; nr+=d[0]; nc+=d[1]; }
                else { if (canLand(nr,nc)) count++; break; }
            }
        }
    }

    return count;
}

int Board::evaluate() {
    // Single pass: material, PST, mobility, attack maps, and pawn data
    int totalMat = 0; // non-pawn material, for endgame detection
    int minBPawnRow[8], maxWPawnRow[8];
    fill(minBPawnRow, minBPawnRow + 8, 8);  // 8 = no black pawn
    fill(maxWPawnRow, maxWPawnRow + 8, -1); // -1 = no white pawn
    int wPawns[8] = {}, bPawns[8] = {};
    uint64_t attacks[2] = {0, 0};           // squares attacked by [0]=white [1]=black

    int score = 0;
    for (int r = 0; r < 8; r++) {
        for (int c = 0; c < 8; c++) {
            char piece = board[r][c];
            if (piece == '.') continue;

            bool white = isWhitePiece(piece);
            int pstRow = white ? (7 - r) : r;

            int material = 0, pst = 0;
            switch (pieceType(piece)) {
                case 'p':
                    material = 100; pst = pawnPST[pstRow][c];
                    if (white) { wPawns[c]++; if (r > maxWPawnRow[c]) maxWPawnRow[c] = r; }
                    else       { bPawns[c]++; if (r < minBPawnRow[c]) minBPawnRow[c] = r; }
                    break;
                case 'n': material = 320; pst = knightPST[pstRow][c]; totalMat += 300; break;
                case 'b': material = 330; pst = bishopPST[pstRow][c]; totalMat += 300; break;
                case 'r': material = 500; pst = rookPST[pstRow][c];   totalMat += 500; break;
                case 'q': material = 900; pst = queenPST[pstRow][c];  totalMat += 900; break;
                case 'k': break; // king PST depends on game phase, added below
            }

            int mobility = countMobility(r, c, attacks[white ? 0 : 1]);
            if (white) score += material + pst + mobility * 3;
            else       score -= material + pst + mobility * 3;
        }
    }
    bool endgame = (totalMat <= 1300);

    const int (*kingTable)[8] = endgame ? kingEndgamePST : kingPST;
    if (kingR[0] >= 0) score += kingTable[7 - kingR[0]][kingC[0]];
    if (kingR[1] >= 0) score -= kingTable[kingR[1]][kingC[1]];

    score += kingSafety(true,  attacks[1], wPawns);
    score -= kingSafety(false, attacks[0], bPawns);

    // Pawn structure penalties
    for (int c = 0; c < 8; c++) {
        if (wPawns[c] > 1) score -= 20 * (wPawns[c] - 1);
        if (bPawns[c] > 1) score += 20 * (bPawns[c] - 1);
        if (wPawns[c] > 0) {
            bool iso = (c == 0 || wPawns[c-1] == 0) && (c == 7 || wPawns[c+1] == 0);
            if (iso) score -= 15 * wPawns[c];
        }
        if (bPawns[c] > 0) {
            bool iso = (c == 0 || bPawns[c-1] == 0) && (c == 7 || bPawns[c+1] == 0);
            if (iso) score += 15 * bPawns[c];
        }
    }

    // Passed pawn bonuses
    for (int r = 1; r < 7; r++) {
        for (int c = 0; c < 8; c++) {
            if (board[r][c] == 'P') {
                bool passed = true;
                for (int fc = max(0, c-1); fc <= min(7, c+1) && passed; fc++)
                    if (minBPawnRow[fc] < r) passed = false;
                if (passed) score += passedPawnBonus[7 - r];
            } else if (board[r][c] == 'p') {
                bool passed = true;
                for (int fc = max(0, c-1); fc <= min(7, c+1) && passed; fc++)
                    if (maxWPawnRow[fc] > r) passed = false;
                if (passed) score -= passedPawnBonus[r];
            }
        }
    }

    // Reward retaining castling options
    const int CASTLE_BONUS = 15;
    if (castleRights & WK_CASTLE) score += CASTLE_BONUS;
    if (castleRights & WQ_CASTLE) score += CASTLE_BONUS;
    if (castleRights & BK_CASTLE) score -= CASTLE_BONUS;
    if (castleRights & BQ_CASTLE) score -= CASTLE_BONUS;

    return score;
}
