// Small helpers shared by the Board source files.
#ifndef PIECES_H
#define PIECES_H
#include <cstdint>

// Inline ASCII piece tests; the <cctype> versions are out-of-line library
// calls on some toolchains, and these run for every square in eval and movegen.
inline bool isWhitePiece(char p) { return p >= 'A' && p <= 'Z'; }
inline bool isBlackPiece(char p) { return p >= 'a' && p <= 'z'; }
inline char pieceType(char p)    { return (char)(p | 0x20); } // lowercase letter; '.' unchanged

constexpr uint8_t WK_CASTLE = 1;
constexpr uint8_t WQ_CASTLE = 2;
constexpr uint8_t BK_CASTLE = 4;
constexpr uint8_t BQ_CASTLE = 8;

#endif
