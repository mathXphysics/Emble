// attacks.cpp
#include "attacks.h"

// Definition der in attacks.h nur "extern" deklarierten Arrays -- hier liegen sie
// wirklich im Speicher.
Bitboard KNIGHT_ATTACKS[64];
Bitboard KING_ATTACKS[64];
Bitboard PAWN_ATTACKS[2][64];

static Bitboard shift_north(Bitboard bb) { return (bb << 8) & FULL; }
static Bitboard shift_south(Bitboard bb) { return bb >> 8; }
static Bitboard shift_east(Bitboard bb)  { return (bb << 1) & ~FILE_A & FULL; }
static Bitboard shift_west(Bitboard bb)  { return (bb >> 1) & ~FILE_H; }

static Bitboard knight_attacks_from_square(int square) {
    Bitboard bb = 1ULL << square;
    Bitboard attacks = 0;
    attacks |= (bb << 17) & ~FILE_A & FULL;
    attacks |= (bb << 15) & ~FILE_H & FULL;
    attacks |= (bb << 10) & ~FILE_A & ~(FILE_A << 1) & FULL;
    attacks |= (bb << 6)  & ~FILE_H & ~(FILE_H >> 1) & FULL;
    attacks |= (bb >> 17) & ~FILE_H;
    attacks |= (bb >> 15) & ~FILE_A;
    attacks |= (bb >> 10) & ~FILE_H & ~(FILE_H >> 1);
    attacks |= (bb >> 6)  & ~FILE_A & ~(FILE_A << 1);
    return attacks & FULL;
}

static Bitboard king_attacks_from_square(int square) {
    Bitboard bb = 1ULL << square;
    Bitboard attacks = 0;
    attacks |= shift_north(bb);
    attacks |= shift_south(bb);
    attacks |= shift_east(bb);
    attacks |= shift_west(bb);
    attacks |= shift_north(shift_east(bb));
    attacks |= shift_north(shift_west(bb));
    attacks |= shift_south(shift_east(bb));
    attacks |= shift_south(shift_west(bb));
    return attacks & FULL;
}

static Bitboard white_pawn_attacks_from_square(int square) {
    Bitboard bb = 1ULL << square;
    return (shift_north(shift_east(bb)) | shift_north(shift_west(bb))) & FULL;
}

static Bitboard black_pawn_attacks_from_square(int square) {
    Bitboard bb = 1ULL << square;
    return (shift_south(shift_east(bb)) | shift_south(shift_west(bb))) & FULL;
}

static void init_file_and_passed_pawn_masks();   // Vorwaertsdeklaration -- Definition steht weiter unten in der Datei

void init_attack_tables() {
    for (int s = 0; s < 64; s++) {
        KNIGHT_ATTACKS[s] = knight_attacks_from_square(s);
        KING_ATTACKS[s] = king_attacks_from_square(s);
        PAWN_ATTACKS[WHITE][s] = white_pawn_attacks_from_square(s);
        PAWN_ATTACKS[BLACK][s] = black_pawn_attacks_from_square(s);
    }
    init_file_and_passed_pawn_masks();
}

Bitboard pawn_pushes_single(int square, int color, Bitboard occupancy) {
    Bitboard bb = 1ULL << square;
    Bitboard target = (color == WHITE) ? shift_north(bb) : shift_south(bb);
    return target & ~occupancy;
}

Bitboard FILE_MASKS[8];
Bitboard ADJACENT_FILE_MASKS[8];
Bitboard PASSED_PAWN_MASK_WHITE[64];
Bitboard PASSED_PAWN_MASK_BLACK[64];

// Entspricht _file_fill_masks() + _passed_pawn_masks() aus attacks.py.
// Wird von init_attack_tables() mit aufgerufen (siehe unten).
static void init_file_and_passed_pawn_masks() {
    for (int f = 0; f < 8; f++) FILE_MASKS[f] = FILE_A << f;
    for (int f = 0; f < 8; f++) {
        Bitboard m = FILE_MASKS[f];
        if (f > 0) m |= FILE_MASKS[f - 1];
        if (f < 7) m |= FILE_MASKS[f + 1];
        ADJACENT_FILE_MASKS[f] = m;
    }
    for (int s = 0; s < 64; s++) {
        int rank = s / 8, file = s % 8;
        Bitboard cols = ADJACENT_FILE_MASKS[file];
        Bitboard w = 0;
        for (int r = rank + 1; r < 8; r++) w |= (RANK_1 << (r * 8));
        PASSED_PAWN_MASK_WHITE[s] = w & cols;
        Bitboard b = 0;
        for (int r = 0; r < rank; r++) b |= (RANK_1 << (r * 8));
        PASSED_PAWN_MASK_BLACK[s] = b & cols;
    }
}

Bitboard pawn_pushes_double(int square, int color, Bitboard occupancy) {
    Bitboard bb = 1ULL << square;
    if (color == WHITE) {
        if (!(bb & (RANK_1 << 8))) return 0;
        Bitboard one = shift_north(bb) & ~occupancy;
        if (one == 0) return 0;
        return shift_north(one) & ~occupancy;
    } else {
        if (!(bb & (RANK_8 >> 8))) return 0;
        Bitboard one = shift_south(bb) & ~occupancy;
        if (one == 0) return 0;
        return shift_south(one) & ~occupancy;
    }
}
