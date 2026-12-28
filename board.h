#pragma once

#include <cstdint>
#include <string>
#include <vector>

using Bitboard = uint64_t;

enum Color { WHITE = 0, BLACK = 1 };
enum PieceType { PAWN = 0, KNIGHT = 1, BISHOP = 2, ROOK = 3, QUEEN = 4, KING = 5, NONE_PIECE = 6 };

constexpr Bitboard FULL   = 0xFFFFFFFFFFFFFFFFULL;
constexpr Bitboard FILE_A = 0x0101010101010101ULL;
constexpr Bitboard FILE_H = FILE_A << 7;
constexpr Bitboard RANK_1 = 0xFFULL;
constexpr Bitboard RANK_8 = RANK_1 << 56;

constexpr int CR_WHITE_SHORT = 1;
constexpr int CR_WHITE_LONG  = 2;
constexpr int CR_BLACK_SHORT = 4;
constexpr int CR_BLACK_LONG  = 8;
constexpr int CR_ALL = CR_WHITE_SHORT | CR_WHITE_LONG | CR_BLACK_SHORT | CR_BLACK_LONG;

inline int sq(int file, int rank) { return rank * 8 + file; }
inline int file_of(int square) { return square & 7; }
inline int rank_of(int square) { return square >> 3; }
inline Bitboard bb_of_square(int square) { return 1ULL << square; }

inline int popcount(Bitboard bb) { return __builtin_popcountll(bb); }
inline int lsb_index(Bitboard bb) { return __builtin_ctzll(bb); }

struct UndoInfo {
    uint32_t move;
    int castling_rights;
    int ep_square;
    int halfmove_clock;
    uint64_t hash;
    uint64_t pawn_hash;
};

struct Board {
    Bitboard bitboards[2][6];
    Bitboard occupancy[2];
    Bitboard all_occupancy;
    int side_to_move;
    int castling_rights;
    int ep_square;
    int halfmove_clock;

    int color_at[64];
    int piece_at_sq[64];

    std::vector<UndoInfo> history;

    uint64_t hash;
    uint64_t pawn_hash = 0;   // Zobrist-Hash nur der Bauern, wird in make_move mitgefuehrt
    std::vector<uint64_t> position_history;

    double mg_score = 0.0;
    double eg_score = 0.0;
    int phase = 0;

    Board();
    explicit Board(const std::string& fen);

    void recompute_occupancy();
    void print_ascii() const;
    std::string to_fen() const;

private:
    void setup_start_position();
    void setup_from_fen(const std::string& fen);
    void init_derived_state();
};

// Zaehlt, wie oft ein Hash in board.position_history seit dem letzten Bauernzug/
// Schlagzug vorkam (danach kann dieselbe Stellung nicht erneut auftreten).
int count_hash_occurrences(const Board& board, uint64_t hash);