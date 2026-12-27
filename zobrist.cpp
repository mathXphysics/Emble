// zobrist.cpp
#include "zobrist.h"
#include <random>

uint64_t ZOBRIST_PIECE[2][6][64];
uint64_t ZOBRIST_TURN;
uint64_t ZOBRIST_CASTLING[4];
uint64_t ZOBRIST_EP_FILE[8];

void init_zobrist() {
    std::mt19937_64 rng(42);   // random.seed(42) in Python -- der Seed-Wert selbst ist beliebig,
                                // Hauptsache konsistent innerhalb eines Programmlaufs.
    for (int color = 0; color < 2; color++)
        for (int pt = 0; pt < 6; pt++)
            for (int s = 0; s < 64; s++)
                ZOBRIST_PIECE[color][pt][s] = rng();

    ZOBRIST_TURN = rng();

    for (int i = 0; i < 4; i++) ZOBRIST_CASTLING[i] = rng();
    for (int i = 0; i < 8; i++) ZOBRIST_EP_FILE[i] = rng();
}

uint64_t compute_hash(const Board& board) {
    uint64_t h = 0;
    for (int color = 0; color < 2; color++) {
        for (int pt = 0; pt < 6; pt++) {
            Bitboard bb = board.bitboards[color][pt];
            while (bb) {
                int s = lsb_index(bb);
                bb &= bb - 1;
                h ^= ZOBRIST_PIECE[color][pt][s];
            }
        }
    }
    if (board.side_to_move == BLACK) h ^= ZOBRIST_TURN;

    int cr = board.castling_rights;
    if (cr & 1) h ^= ZOBRIST_CASTLING[0];
    if (cr & 2) h ^= ZOBRIST_CASTLING[1];
    if (cr & 4) h ^= ZOBRIST_CASTLING[2];
    if (cr & 8) h ^= ZOBRIST_CASTLING[3];

    if (board.ep_square != -1) h ^= ZOBRIST_EP_FILE[board.ep_square & 7];

    return h;
}

uint64_t compute_pawn_hash(const Board& board) {
    uint64_t h = 0;
    for (int color = 0; color < 2; color++) {
        Bitboard bb = board.bitboards[color][PAWN];
        while (bb) {
            int s = lsb_index(bb);
            bb &= bb - 1;
            h ^= ZOBRIST_PIECE[color][PAWN][s];
        }
    }
    return h;
}
