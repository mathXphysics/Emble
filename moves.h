
#pragma once

#include "board.h"
#include <vector>


constexpr int MAX_MOVES = 256;

struct MoveList {
    uint32_t data[MAX_MOVES];
    int count = 0;

    void push_back(uint32_t m) { data[count++] = m; }
    void reserve(int) {}
    int size() const { return count; }
    bool empty() const { return count == 0; }

    uint32_t& operator[](int i) { return data[i]; }
    uint32_t operator[](int i) const { return data[i]; }
    uint32_t* begin() { return data; }
    uint32_t* end() { return data + count; }
    const uint32_t* begin() const { return data; }
    const uint32_t* end() const { return data + count; }

    void move_to_front(uint32_t move) {
        for (int i = 0; i < count; i++) {
            if (data[i] == move) {
                for (int j = i; j > 0; j--) data[j] = data[j - 1];
                data[0] = move;
                return;
            }
        }
    }
};

enum MoveFlag { NORMAL = 0, DOUBLE_PAWN = 1, EN_PASSANT = 2, CASTLE_KING = 3, CASTLE_QUEEN = 4 };

inline uint32_t encode_move(int from_sq, int to_sq, int piece, int color,
                             int captured_piece = NONE_PIECE, int captured_square = -1,
                             int promotion = NONE_PIECE, int flag = NORMAL) {
    if (captured_square == -1) captured_square = to_sq;
    return static_cast<uint32_t>(from_sq) | (static_cast<uint32_t>(to_sq) << 6)
         | (static_cast<uint32_t>(piece) << 12) | (static_cast<uint32_t>(color) << 15)
         | (static_cast<uint32_t>(captured_piece) << 16) | (static_cast<uint32_t>(promotion) << 19)
         | (static_cast<uint32_t>(flag) << 22) | (static_cast<uint32_t>(captured_square) << 25);
}

inline int mv_from(uint32_t m)      { return m & 0x3F; }
inline int mv_to(uint32_t m)        { return (m >> 6) & 0x3F; }
inline int mv_piece(uint32_t m)     { return (m >> 12) & 0x7; }
inline int mv_color(uint32_t m)     { return (m >> 15) & 0x1; }
inline int mv_captured(uint32_t m)  { return (m >> 16) & 0x7; }
inline int mv_promotion(uint32_t m) { return (m >> 19) & 0x7; }
inline int mv_flag(uint32_t m)      { return (m >> 22) & 0x7; }
inline int mv_capsq(uint32_t m)     { return (m >> 25) & 0x3F; }

inline int opposite(int color) { return color ^ 1; }

Bitboard attacked_squares(const Board& board, int by_color);
bool is_square_attacked(const Board& board, int square, int by_color);
bool is_in_check(const Board& board, int color);

MoveList generate_pseudo_legal_moves(const Board& board);
MoveList generate_legal_moves(Board& board);
MoveList generate_legal_captures(Board& board);
void make_move(Board& board, uint32_t move);
void unmake_move(Board& board);
