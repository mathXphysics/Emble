#pragma once

#include "board.h"
#include <vector>

extern Bitboard BISHOP_MASKS[64];
extern Bitboard ROOK_MASKS[64];
extern Bitboard BISHOP_MAGICS[64];
extern Bitboard ROOK_MAGICS[64];
extern int BISHOP_SHIFTS[64];
extern int ROOK_SHIFTS[64];

extern std::vector<Bitboard> BISHOP_TABLE_DATA;
extern std::vector<Bitboard> ROOK_TABLE_DATA;
extern int BISHOP_OFFSETS[64];
extern int ROOK_OFFSETS[64];

extern std::vector<Bitboard> BISHOP_PEXT_DATA;
extern std::vector<Bitboard> ROOK_PEXT_DATA;
extern int BISHOP_PEXT_OFFSETS[64];
extern int ROOK_PEXT_OFFSETS[64];
extern bool USE_PEXT;

void init_pext_bitboards();

void init_magic_bitboards();

#if defined(__x86_64__) || defined(_M_X64)
#include <immintrin.h>

#if defined(__GNUC__)
__attribute__((target("bmi2")))
#endif
inline uint64_t pext_helper(uint64_t x, uint64_t mask) {
    return _pext_u64(x, mask);
}
#endif

inline Bitboard get_bishop_attacks(int square, Bitboard occupancy) {
#if defined(__x86_64__) || defined(_M_X64)
    if (USE_PEXT) {
        Bitboard idx = pext_helper(occupancy, BISHOP_MASKS[square]);
        return BISHOP_PEXT_DATA[BISHOP_PEXT_OFFSETS[square] + idx];
    }
#endif
    Bitboard masked = occupancy & BISHOP_MASKS[square];
    int idx = static_cast<int>((masked * BISHOP_MAGICS[square]) >> BISHOP_SHIFTS[square]);
    return BISHOP_TABLE_DATA[BISHOP_OFFSETS[square] + idx];
}

inline Bitboard get_rook_attacks(int square, Bitboard occupancy) {
#if defined(__x86_64__) || defined(_M_X64)
    if (USE_PEXT) {
        Bitboard idx = pext_helper(occupancy, ROOK_MASKS[square]);
        return ROOK_PEXT_DATA[ROOK_PEXT_OFFSETS[square] + idx];
    }
#endif
    Bitboard masked = occupancy & ROOK_MASKS[square];
    int idx = static_cast<int>((masked * ROOK_MAGICS[square]) >> ROOK_SHIFTS[square]);
    return ROOK_TABLE_DATA[ROOK_OFFSETS[square] + idx];
}

inline Bitboard get_queen_attacks(int square, Bitboard occupancy) {
    return get_bishop_attacks(square, occupancy) | get_rook_attacks(square, occupancy);
}
