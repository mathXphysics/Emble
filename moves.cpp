#include "moves.h"
#include "attacks.h"
#include "magic.h"
#include "zobrist.h"
#include "engine.h"


Bitboard attacked_squares(const Board& board, int by_color) {
    Bitboard occ = board.all_occupancy;
    Bitboard attacks = 0;

    Bitboard bb = board.bitboards[by_color][KNIGHT];
    while (bb) { int s = lsb_index(bb); bb &= bb - 1; attacks |= KNIGHT_ATTACKS[s]; }

    Bitboard king_bb = board.bitboards[by_color][KING];
    if (king_bb) attacks |= KING_ATTACKS[lsb_index(king_bb)];

    bb = board.bitboards[by_color][PAWN];
    while (bb) { int s = lsb_index(bb); bb &= bb - 1; attacks |= PAWN_ATTACKS[by_color][s]; }

    bb = board.bitboards[by_color][BISHOP] | board.bitboards[by_color][QUEEN];
    while (bb) { int s = lsb_index(bb); bb &= bb - 1; attacks |= get_bishop_attacks(s, occ); }

    bb = board.bitboards[by_color][ROOK] | board.bitboards[by_color][QUEEN];
    while (bb) { int s = lsb_index(bb); bb &= bb - 1; attacks |= get_rook_attacks(s, occ); }

    return attacks;
}

bool is_square_attacked(const Board& board, int square, int by_color) {
    Bitboard occ = board.all_occupancy;
    if (PAWN_ATTACKS[opposite(by_color)][square] & board.bitboards[by_color][PAWN]) return true;
    if (KNIGHT_ATTACKS[square] & board.bitboards[by_color][KNIGHT]) return true;
    if (KING_ATTACKS[square] & board.bitboards[by_color][KING]) return true;

    Bitboard diag = board.bitboards[by_color][BISHOP] | board.bitboards[by_color][QUEEN];
    if (diag && (get_bishop_attacks(square, occ) & diag)) return true;

    Bitboard straight = board.bitboards[by_color][ROOK] | board.bitboards[by_color][QUEEN];
    if (straight && (get_rook_attacks(square, occ) & straight)) return true;

    return false;
}

bool is_in_check(const Board& board, int color) {
    Bitboard king_bb = board.bitboards[color][KING];
    if (king_bb == 0) return false;
    int square = lsb_index(king_bb);
    return is_square_attacked(board, square, opposite(color));
}

static Bitboard compute_checkers(const Board& board, int king_sq, int color) {
    int opp = opposite(color);
    Bitboard occ = board.all_occupancy;
    Bitboard checkers = 0;
    checkers |= PAWN_ATTACKS[color][king_sq] & board.bitboards[opp][PAWN];
    checkers |= KNIGHT_ATTACKS[king_sq] & board.bitboards[opp][KNIGHT];
    Bitboard diag = board.bitboards[opp][BISHOP] | board.bitboards[opp][QUEEN];
    Bitboard straight = board.bitboards[opp][ROOK] | board.bitboards[opp][QUEEN];
    checkers |= get_bishop_attacks(king_sq, occ) & diag;
    checkers |= get_rook_attacks(king_sq, occ) & straight;
    return checkers;
}
MoveList generate_pseudo_legal_moves(const Board& board) {
    MoveList moves;

    int color = board.side_to_move;
    int opp = opposite(color);
    Bitboard occ_own = board.occupancy[color];
    Bitboard occ_opp = board.occupancy[opp];
    Bitboard all_occ = board.all_occupancy;
    Bitboard not_own = ~occ_own;
    int promo_rank = (color == WHITE) ? 7 : 0;
    const int* piece_at_sq = board.piece_at_sq;
    uint32_t color_shifted = static_cast<uint32_t>(color) << 15;

    Bitboard bb = board.bitboards[color][PAWN];
    int ep_sq = board.ep_square;
    while (bb) {
        int s = lsb_index(bb);
        bb &= bb - 1;

        Bitboard single = pawn_pushes_single(s, color, all_occ);
        if (single) {
            int t = lsb_index(single);
            uint32_t base = static_cast<uint32_t>(s) | (static_cast<uint32_t>(t) << 6)
                           | (static_cast<uint32_t>(PAWN) << 12) | color_shifted
                           | (static_cast<uint32_t>(NONE_PIECE) << 16);
            if ((t >> 3) == promo_rank) {
                moves.push_back(base | (static_cast<uint32_t>(QUEEN) << 19)  | (static_cast<uint32_t>(t) << 25));
                moves.push_back(base | (static_cast<uint32_t>(ROOK) << 19)   | (static_cast<uint32_t>(t) << 25));
                moves.push_back(base | (static_cast<uint32_t>(BISHOP) << 19) | (static_cast<uint32_t>(t) << 25));
                moves.push_back(base | (static_cast<uint32_t>(KNIGHT) << 19) | (static_cast<uint32_t>(t) << 25));
            } else {
                moves.push_back(base | (static_cast<uint32_t>(NONE_PIECE) << 19) | (static_cast<uint32_t>(t) << 25));
            }
            Bitboard dbl = pawn_pushes_double(s, color, all_occ);
            if (dbl) {
                int t2 = lsb_index(dbl);
                moves.push_back(static_cast<uint32_t>(s) | (static_cast<uint32_t>(t2) << 6)
                               | (static_cast<uint32_t>(PAWN) << 12) | color_shifted
                               | (static_cast<uint32_t>(NONE_PIECE) << 16)
                               | (static_cast<uint32_t>(NONE_PIECE) << 19)
                               | (static_cast<uint32_t>(DOUBLE_PAWN) << 22)
                               | (static_cast<uint32_t>(t2) << 25));
            }
        }

        Bitboard cap_bb = PAWN_ATTACKS[color][s] & occ_opp;
        while (cap_bb) {
            int t = lsb_index(cap_bb);
            cap_bb &= cap_bb - 1;
            int captured_piece = piece_at_sq[t];
            uint32_t base = static_cast<uint32_t>(s) | (static_cast<uint32_t>(t) << 6)
                           | (static_cast<uint32_t>(PAWN) << 12) | color_shifted
                           | (static_cast<uint32_t>(captured_piece) << 16)
                           | (static_cast<uint32_t>(t) << 25);
            if ((t >> 3) == promo_rank) {
                moves.push_back(base | (static_cast<uint32_t>(QUEEN) << 19));
                moves.push_back(base | (static_cast<uint32_t>(ROOK) << 19));
                moves.push_back(base | (static_cast<uint32_t>(BISHOP) << 19));
                moves.push_back(base | (static_cast<uint32_t>(KNIGHT) << 19));
            } else {
                moves.push_back(base | (static_cast<uint32_t>(NONE_PIECE) << 19));
            }
        }

        if (ep_sq != -1 && ((PAWN_ATTACKS[color][s] >> ep_sq) & 1)) {
            int cap_sq = (color == WHITE) ? ep_sq - 8 : ep_sq + 8;
            moves.push_back(static_cast<uint32_t>(s) | (static_cast<uint32_t>(ep_sq) << 6)
                           | (static_cast<uint32_t>(PAWN) << 12) | color_shifted
                           | (static_cast<uint32_t>(PAWN) << 16)
                           | (static_cast<uint32_t>(NONE_PIECE) << 19)
                           | (static_cast<uint32_t>(EN_PASSANT) << 22)
                           | (static_cast<uint32_t>(cap_sq) << 25));
        }
    }

    bb = board.bitboards[color][KNIGHT];
    while (bb) {
        int s = lsb_index(bb);
        bb &= bb - 1;
        Bitboard t_bb = KNIGHT_ATTACKS[s] & not_own;
        while (t_bb) {
            int t = lsb_index(t_bb);
            t_bb &= t_bb - 1;
            int captured_piece = ((occ_opp >> t) & 1) ? piece_at_sq[t] : NONE_PIECE;
            moves.push_back(static_cast<uint32_t>(s) | (static_cast<uint32_t>(t) << 6)
                           | (static_cast<uint32_t>(KNIGHT) << 12) | color_shifted
                           | (static_cast<uint32_t>(captured_piece) << 16)
                           | (static_cast<uint32_t>(NONE_PIECE) << 19)
                           | (static_cast<uint32_t>(t) << 25));
        }
    }

    bb = board.bitboards[color][BISHOP];
    while (bb) {
        int s = lsb_index(bb);
        bb &= bb - 1;
        Bitboard t_bb = get_bishop_attacks(s, all_occ) & not_own;
        while (t_bb) {
            int t = lsb_index(t_bb);
            t_bb &= t_bb - 1;
            int captured_piece = ((occ_opp >> t) & 1) ? piece_at_sq[t] : NONE_PIECE;
            moves.push_back(static_cast<uint32_t>(s) | (static_cast<uint32_t>(t) << 6)
                           | (static_cast<uint32_t>(BISHOP) << 12) | color_shifted
                           | (static_cast<uint32_t>(captured_piece) << 16)
                           | (static_cast<uint32_t>(NONE_PIECE) << 19)
                           | (static_cast<uint32_t>(t) << 25));
        }
    }

    bb = board.bitboards[color][ROOK];
    while (bb) {
        int s = lsb_index(bb);
        bb &= bb - 1;
        Bitboard t_bb = get_rook_attacks(s, all_occ) & not_own;
        while (t_bb) {
            int t = lsb_index(t_bb);
            t_bb &= t_bb - 1;
            int captured_piece = ((occ_opp >> t) & 1) ? piece_at_sq[t] : NONE_PIECE;
            moves.push_back(static_cast<uint32_t>(s) | (static_cast<uint32_t>(t) << 6)
                           | (static_cast<uint32_t>(ROOK) << 12) | color_shifted
                           | (static_cast<uint32_t>(captured_piece) << 16)
                           | (static_cast<uint32_t>(NONE_PIECE) << 19)
                           | (static_cast<uint32_t>(t) << 25));
        }
    }

    bb = board.bitboards[color][QUEEN];
    while (bb) {
        int s = lsb_index(bb);
        bb &= bb - 1;
        Bitboard t_bb = get_queen_attacks(s, all_occ) & not_own;
        while (t_bb) {
            int t = lsb_index(t_bb);
            t_bb &= t_bb - 1;
            int captured_piece = ((occ_opp >> t) & 1) ? piece_at_sq[t] : NONE_PIECE;
            moves.push_back(static_cast<uint32_t>(s) | (static_cast<uint32_t>(t) << 6)
                           | (static_cast<uint32_t>(QUEEN) << 12) | color_shifted
                           | (static_cast<uint32_t>(captured_piece) << 16)
                           | (static_cast<uint32_t>(NONE_PIECE) << 19)
                           | (static_cast<uint32_t>(t) << 25));
        }
    }

    Bitboard king_bb = board.bitboards[color][KING];
    if (king_bb) {
        int s = lsb_index(king_bb);
        Bitboard t_bb = KING_ATTACKS[s] & not_own;
        while (t_bb) {
            int t = lsb_index(t_bb);
            t_bb &= t_bb - 1;
            int captured_piece = ((occ_opp >> t) & 1) ? piece_at_sq[t] : NONE_PIECE;
            moves.push_back(static_cast<uint32_t>(s) | (static_cast<uint32_t>(t) << 6)
                           | (static_cast<uint32_t>(KING) << 12) | color_shifted
                           | (static_cast<uint32_t>(captured_piece) << 16)
                           | (static_cast<uint32_t>(NONE_PIECE) << 19)
                           | (static_cast<uint32_t>(t) << 25));
        }

        int cr = board.castling_rights;
        if (color == WHITE) {
            if ((cr & CR_WHITE_SHORT) && !((all_occ >> 5) & 1) && !((all_occ >> 6) & 1)) {
                if (!is_square_attacked(board, 4, BLACK) && !is_square_attacked(board, 5, BLACK) && !is_square_attacked(board, 6, BLACK)) {
                    moves.push_back(4u | (6u << 6) | (static_cast<uint32_t>(KING) << 12) | color_shifted
                                   | (static_cast<uint32_t>(NONE_PIECE) << 16) | (static_cast<uint32_t>(NONE_PIECE) << 19)
                                   | (static_cast<uint32_t>(CASTLE_KING) << 22) | (6u << 25));
                }
            }
            if ((cr & CR_WHITE_LONG) && !((all_occ >> 1) & 1) && !((all_occ >> 2) & 1) && !((all_occ >> 3) & 1)) {
                if (!is_square_attacked(board, 4, BLACK) && !is_square_attacked(board, 3, BLACK) && !is_square_attacked(board, 2, BLACK)) {
                    moves.push_back(4u | (2u << 6) | (static_cast<uint32_t>(KING) << 12) | color_shifted
                                   | (static_cast<uint32_t>(NONE_PIECE) << 16) | (static_cast<uint32_t>(NONE_PIECE) << 19)
                                   | (static_cast<uint32_t>(CASTLE_QUEEN) << 22) | (2u << 25));
                }
            }
        } else {
            if ((cr & CR_BLACK_SHORT) && !((all_occ >> 61) & 1) && !((all_occ >> 62) & 1)) {
                if (!is_square_attacked(board, 60, WHITE) && !is_square_attacked(board, 61, WHITE) && !is_square_attacked(board, 62, WHITE)) {
                    moves.push_back(60u | (62u << 6) | (static_cast<uint32_t>(KING) << 12) | color_shifted
                                   | (static_cast<uint32_t>(NONE_PIECE) << 16) | (static_cast<uint32_t>(NONE_PIECE) << 19)
                                   | (static_cast<uint32_t>(CASTLE_KING) << 22) | (62u << 25));
                }
            }
            if ((cr & CR_BLACK_LONG) && !((all_occ >> 57) & 1) && !((all_occ >> 58) & 1) && !((all_occ >> 59) & 1)) {
                if (!is_square_attacked(board, 60, WHITE) && !is_square_attacked(board, 59, WHITE) && !is_square_attacked(board, 58, WHITE)) {
                    moves.push_back(60u | (58u << 6) | (static_cast<uint32_t>(KING) << 12) | color_shifted
                                   | (static_cast<uint32_t>(NONE_PIECE) << 16) | (static_cast<uint32_t>(NONE_PIECE) << 19)
                                   | (static_cast<uint32_t>(CASTLE_QUEEN) << 22) | (58u << 25));
                }
            }
        }
    }

    return moves;
}


static void remove_piece(Board& board, int color, int piece_type, int square) {
    Bitboard b = 1ULL << square;
    board.bitboards[color][piece_type] &= ~b;
    board.occupancy[color] &= ~b;
    board.all_occupancy &= ~b;
    board.color_at[square] = -1;
    board.piece_at_sq[square] = NONE_PIECE;
    board.mg_score -= VALUE_TABLE_MG[color][piece_type][square];
    board.eg_score -= VALUE_TABLE_EG[color][piece_type][square];
    board.phase -= PHASE_WEIGHT[piece_type];
}
static void add_piece(Board& board, int color, int piece_type, int square) {
    Bitboard b = 1ULL << square;
    board.bitboards[color][piece_type] |= b;
    board.occupancy[color] |= b;
    board.all_occupancy |= b;
    board.color_at[square] = color;
    board.piece_at_sq[square] = piece_type;
    board.mg_score += VALUE_TABLE_MG[color][piece_type][square];
    board.eg_score += VALUE_TABLE_EG[color][piece_type][square];
    board.phase += PHASE_WEIGHT[piece_type];
}


void make_move(Board& board, uint32_t move) {
    int from_sq = mv_from(move);
    int to_sq = mv_to(move);
    int piece = mv_piece(move);
    int color = mv_color(move);
    int captured_piece = mv_captured(move);
    int promotion = mv_promotion(move);
    int flag = mv_flag(move);
    int captured_square = mv_capsq(move);
    int opp = color ^ 1;

    board.history.push_back(UndoInfo{move, board.castling_rights, board.ep_square, board.halfmove_clock, board.hash, board.pawn_hash});

    uint64_t h = board.hash;
    int old_cr = board.castling_rights;
    int old_ep = board.ep_square;

    h ^= ZOBRIST_PIECE[color][piece][from_sq];

    remove_piece(board, color, piece, from_sq);

    bool has_capture = (captured_piece != NONE_PIECE);
    if (has_capture) {
        h ^= ZOBRIST_PIECE[opp][captured_piece][captured_square];
        remove_piece(board, opp, captured_piece, captured_square);
    }

    int final_piece = (promotion != NONE_PIECE) ? promotion : piece;
    h ^= ZOBRIST_PIECE[color][final_piece][to_sq];
    add_piece(board, color, final_piece, to_sq);

    if (flag == CASTLE_KING) {
        if (color == WHITE) { h ^= ZOBRIST_PIECE[color][ROOK][7] ^ ZOBRIST_PIECE[color][ROOK][5]; remove_piece(board, color, ROOK, 7);  add_piece(board, color, ROOK, 5); }
        else                { h ^= ZOBRIST_PIECE[color][ROOK][63] ^ ZOBRIST_PIECE[color][ROOK][61]; remove_piece(board, color, ROOK, 63); add_piece(board, color, ROOK, 61); }
    } else if (flag == CASTLE_QUEEN) {
        if (color == WHITE) { h ^= ZOBRIST_PIECE[color][ROOK][0] ^ ZOBRIST_PIECE[color][ROOK][3]; remove_piece(board, color, ROOK, 0);  add_piece(board, color, ROOK, 3); }
        else                { h ^= ZOBRIST_PIECE[color][ROOK][56] ^ ZOBRIST_PIECE[color][ROOK][59]; remove_piece(board, color, ROOK, 56); add_piece(board, color, ROOK, 59); }
    }

    int new_cr = board.castling_rights;
    if (piece == KING) {
        new_cr &= (color == WHITE) ? ~(CR_WHITE_SHORT | CR_WHITE_LONG) : ~(CR_BLACK_SHORT | CR_BLACK_LONG);
    } else if (piece == ROOK) {
        if (from_sq == 0) new_cr &= ~CR_WHITE_LONG;
        else if (from_sq == 7) new_cr &= ~CR_WHITE_SHORT;
        else if (from_sq == 56) new_cr &= ~CR_BLACK_LONG;
        else if (from_sq == 63) new_cr &= ~CR_BLACK_SHORT;
    }
    if (captured_piece == ROOK) {
        if (captured_square == 0) new_cr &= ~CR_WHITE_LONG;
        else if (captured_square == 7) new_cr &= ~CR_WHITE_SHORT;
        else if (captured_square == 56) new_cr &= ~CR_BLACK_LONG;
        else if (captured_square == 63) new_cr &= ~CR_BLACK_SHORT;
    }
    board.castling_rights = new_cr;
    int cr_diff = old_cr ^ new_cr;
    if (cr_diff & CR_WHITE_SHORT) h ^= ZOBRIST_CASTLING[0];
    if (cr_diff & CR_WHITE_LONG)  h ^= ZOBRIST_CASTLING[1];
    if (cr_diff & CR_BLACK_SHORT) h ^= ZOBRIST_CASTLING[2];
    if (cr_diff & CR_BLACK_LONG)  h ^= ZOBRIST_CASTLING[3];

    board.ep_square = (flag == DOUBLE_PAWN) ? (from_sq + to_sq) / 2 : -1;
    if (old_ep != -1) h ^= ZOBRIST_EP_FILE[old_ep & 7];
    if (board.ep_square != -1) h ^= ZOBRIST_EP_FILE[board.ep_square & 7];

    h ^= ZOBRIST_TURN;

    board.hash = h;
    board.position_history.push_back(h);

    // Bauern-Hash: aendert sich nur, wenn ein Bauer zieht, geschlagen wird oder umwandelt.
    if (piece == PAWN) {
        board.pawn_hash ^= ZOBRIST_PIECE[color][PAWN][from_sq];
        if (promotion == NONE_PIECE) board.pawn_hash ^= ZOBRIST_PIECE[color][PAWN][to_sq];
    }
    if (captured_piece == PAWN) board.pawn_hash ^= ZOBRIST_PIECE[opp][PAWN][captured_square];

    if (piece == PAWN || has_capture) board.halfmove_clock = 0;
    else board.halfmove_clock++;

    board.side_to_move = opp;
}

void unmake_move(Board& board) {
    UndoInfo undo = board.history.back();
    board.history.pop_back();

    // make_move/unmake_move sind streng stapelfoermig gepaart -- der zuletzt
    // gepushte Eintrag ist immer exakt der Hash der rueckgaengig gemachten Stellung.
    board.position_history.pop_back();
    board.hash = undo.hash;
    board.pawn_hash = undo.pawn_hash;

    uint32_t move = undo.move;
    int from_sq = mv_from(move);
    int to_sq = mv_to(move);
    int piece = mv_piece(move);
    int color = mv_color(move);
    int captured_piece = mv_captured(move);
    int promotion = mv_promotion(move);
    int flag = mv_flag(move);
    int captured_square = mv_capsq(move);
    int opp = color ^ 1;

    board.side_to_move = color;
    board.castling_rights = undo.castling_rights;
    board.ep_square = undo.ep_square;
    board.halfmove_clock = undo.halfmove_clock;

    int final_piece = (promotion != NONE_PIECE) ? promotion : piece;
    remove_piece(board, color, final_piece, to_sq);
    add_piece(board, color, piece, from_sq);

    if (captured_piece != NONE_PIECE) {
        add_piece(board, opp, captured_piece, captured_square);
    }

    if (flag == CASTLE_KING) {
        if (color == WHITE) { remove_piece(board, color, ROOK, 5);  add_piece(board, color, ROOK, 7); }
        else                { remove_piece(board, color, ROOK, 61); add_piece(board, color, ROOK, 63); }
    } else if (flag == CASTLE_QUEEN) {
        if (color == WHITE) { remove_piece(board, color, ROOK, 3);  add_piece(board, color, ROOK, 0); }
        else                { remove_piece(board, color, ROOK, 59); add_piece(board, color, ROOK, 56); }
    }
}

static Bitboard evasion_mask_fn(const Board& board, int king_sq, int checker_sq) {
    int checker_piece = board.piece_at_sq[checker_sq];
    if (checker_piece != BISHOP && checker_piece != ROOK && checker_piece != QUEEN) {
        return 1ULL << checker_sq;
    }
    Bitboard occ = board.all_occupancy;
    Bitboard bishop_ray_king = get_bishop_attacks(king_sq, occ);
    Bitboard between;
    if ((bishop_ray_king >> checker_sq) & 1) {
        between = bishop_ray_king & get_bishop_attacks(checker_sq, occ);
    } else {
        Bitboard rook_ray_king = get_rook_attacks(king_sq, occ);
        between = rook_ray_king & get_rook_attacks(checker_sq, occ);
    }
    return between | (1ULL << checker_sq);
}

static void compute_pins(const Board& board, int king_sq, int color, Bitboard pin_mask[64]) {
    for (int i = 0; i < 64; i++) pin_mask[i] = FULL;

    int opp = opposite(color);
    Bitboard occ = board.all_occupancy;
    Bitboard own_occ = board.occupancy[color];
    Bitboard occ_without_own = occ & ~own_occ;

    Bitboard diag_enemy = board.bitboards[opp][BISHOP] | board.bitboards[opp][QUEEN];
    Bitboard straight_enemy = board.bitboards[opp][ROOK] | board.bitboards[opp][QUEEN];

    Bitboard diag_candidates = get_bishop_attacks(king_sq, occ_without_own) & diag_enemy;
    Bitboard ray_king_b = get_bishop_attacks(king_sq, occ);
    while (diag_candidates) {
        int p = lsb_index(diag_candidates);
        diag_candidates &= diag_candidates - 1;
        Bitboard ray_p = get_bishop_attacks(p, occ);
        Bitboard blockers = ray_king_b & ray_p & occ;
        if (blockers && (blockers & (blockers - 1)) == 0) {
            int b_sq = lsb_index(blockers);
            if ((own_occ >> b_sq) & 1) {
                Bitboard occ_temp = occ & ~(1ULL << b_sq);
                Bitboard allowed = (get_bishop_attacks(king_sq, occ_temp) & get_bishop_attacks(p, occ_temp)) | (1ULL << p);
                pin_mask[b_sq] = allowed;
            }
        }
    }

    Bitboard straight_candidates = get_rook_attacks(king_sq, occ_without_own) & straight_enemy;
    Bitboard ray_king_r = get_rook_attacks(king_sq, occ);
    while (straight_candidates) {
        int p = lsb_index(straight_candidates);
        straight_candidates &= straight_candidates - 1;
        Bitboard ray_p = get_rook_attacks(p, occ);
        Bitboard blockers = ray_king_r & ray_p & occ;
        if (blockers && (blockers & (blockers - 1)) == 0) {
            int b_sq = lsb_index(blockers);
            if ((own_occ >> b_sq) & 1) {
                Bitboard occ_temp = occ & ~(1ULL << b_sq);
                Bitboard allowed = (get_rook_attacks(king_sq, occ_temp) & get_rook_attacks(p, occ_temp)) | (1ULL << p);
                pin_mask[b_sq] = allowed;
            }
        }
    }
}

// Wie generate_pseudo_legal_moves(), aber nur Schlagzuege + Damen-Umwandlungen
// (inkl. schlagender Unter-Umwandlungen) + En-Passant -- exakt die Teilmenge,
// die generate_legal_captures() vorher ueber den vollen Zuggenerator plus
// Nachfilterung (mv_captured != NONE_PIECE || flag == EN_PASSANT ||
// promotion == QUEEN) erzeugt hat. Diese Funktion liefert bitidentisch dieselbe
// Zugmenge, nur ohne den Umweg ueber alle ruhigen Bauern-/Figurenzuege, die
// generate_pseudo_legal_moves() zusaetzlich erzeugt und die hier sofort wieder
// weggefiltert wurden. Relevant, weil generate_legal_captures() aus quiescence()
// aufgerufen wird -- dem mit Abstand am haeufigsten durchlaufenen Suchpfad.
static MoveList generate_pseudo_legal_captures(const Board& board) {
    MoveList moves;

    int color = board.side_to_move;
    int opp = opposite(color);
    Bitboard occ_opp = board.occupancy[opp];
    Bitboard all_occ = board.all_occupancy;
    int promo_rank = (color == WHITE) ? 7 : 0;
    const int* piece_at_sq = board.piece_at_sq;
    uint32_t color_shifted = static_cast<uint32_t>(color) << 15;

    Bitboard bb = board.bitboards[color][PAWN];
    int ep_sq = board.ep_square;
    while (bb) {
        int s = lsb_index(bb);
        bb &= bb - 1;

        // Ruhige Umwandlung -- nur der Damen-Zweig ueberlebte den alten Filter,
        // Unter-Umwandlungen ohne Schlag wurden dort verworfen.
        Bitboard single = pawn_pushes_single(s, color, all_occ);
        if (single) {
            int t = lsb_index(single);
            if ((t >> 3) == promo_rank) {
                moves.push_back(static_cast<uint32_t>(s) | (static_cast<uint32_t>(t) << 6)
                               | (static_cast<uint32_t>(PAWN) << 12) | color_shifted
                               | (static_cast<uint32_t>(NONE_PIECE) << 16)
                               | (static_cast<uint32_t>(QUEEN) << 19)
                               | (static_cast<uint32_t>(t) << 25));
            }
        }

        Bitboard cap_bb = PAWN_ATTACKS[color][s] & occ_opp;
        while (cap_bb) {
            int t = lsb_index(cap_bb);
            cap_bb &= cap_bb - 1;
            int captured_piece = piece_at_sq[t];
            uint32_t base = static_cast<uint32_t>(s) | (static_cast<uint32_t>(t) << 6)
                           | (static_cast<uint32_t>(PAWN) << 12) | color_shifted
                           | (static_cast<uint32_t>(captured_piece) << 16)
                           | (static_cast<uint32_t>(t) << 25);
            if ((t >> 3) == promo_rank) {
                moves.push_back(base | (static_cast<uint32_t>(QUEEN) << 19));
                moves.push_back(base | (static_cast<uint32_t>(ROOK) << 19));
                moves.push_back(base | (static_cast<uint32_t>(BISHOP) << 19));
                moves.push_back(base | (static_cast<uint32_t>(KNIGHT) << 19));
            } else {
                moves.push_back(base | (static_cast<uint32_t>(NONE_PIECE) << 19));
            }
        }

        if (ep_sq != -1 && ((PAWN_ATTACKS[color][s] >> ep_sq) & 1)) {
            int cap_sq = (color == WHITE) ? ep_sq - 8 : ep_sq + 8;
            moves.push_back(static_cast<uint32_t>(s) | (static_cast<uint32_t>(ep_sq) << 6)
                           | (static_cast<uint32_t>(PAWN) << 12) | color_shifted
                           | (static_cast<uint32_t>(PAWN) << 16)
                           | (static_cast<uint32_t>(NONE_PIECE) << 19)
                           | (static_cast<uint32_t>(EN_PASSANT) << 22)
                           | (static_cast<uint32_t>(cap_sq) << 25));
        }
    }

    bb = board.bitboards[color][KNIGHT];
    while (bb) {
        int s = lsb_index(bb);
        bb &= bb - 1;
        Bitboard t_bb = KNIGHT_ATTACKS[s] & occ_opp;
        while (t_bb) {
            int t = lsb_index(t_bb);
            t_bb &= t_bb - 1;
            moves.push_back(static_cast<uint32_t>(s) | (static_cast<uint32_t>(t) << 6)
                           | (static_cast<uint32_t>(KNIGHT) << 12) | color_shifted
                           | (static_cast<uint32_t>(piece_at_sq[t]) << 16)
                           | (static_cast<uint32_t>(NONE_PIECE) << 19)
                           | (static_cast<uint32_t>(t) << 25));
        }
    }

    bb = board.bitboards[color][BISHOP];
    while (bb) {
        int s = lsb_index(bb);
        bb &= bb - 1;
        Bitboard t_bb = get_bishop_attacks(s, all_occ) & occ_opp;
        while (t_bb) {
            int t = lsb_index(t_bb);
            t_bb &= t_bb - 1;
            moves.push_back(static_cast<uint32_t>(s) | (static_cast<uint32_t>(t) << 6)
                           | (static_cast<uint32_t>(BISHOP) << 12) | color_shifted
                           | (static_cast<uint32_t>(piece_at_sq[t]) << 16)
                           | (static_cast<uint32_t>(NONE_PIECE) << 19)
                           | (static_cast<uint32_t>(t) << 25));
        }
    }

    bb = board.bitboards[color][ROOK];
    while (bb) {
        int s = lsb_index(bb);
        bb &= bb - 1;
        Bitboard t_bb = get_rook_attacks(s, all_occ) & occ_opp;
        while (t_bb) {
            int t = lsb_index(t_bb);
            t_bb &= t_bb - 1;
            moves.push_back(static_cast<uint32_t>(s) | (static_cast<uint32_t>(t) << 6)
                           | (static_cast<uint32_t>(ROOK) << 12) | color_shifted
                           | (static_cast<uint32_t>(piece_at_sq[t]) << 16)
                           | (static_cast<uint32_t>(NONE_PIECE) << 19)
                           | (static_cast<uint32_t>(t) << 25));
        }
    }

    bb = board.bitboards[color][QUEEN];
    while (bb) {
        int s = lsb_index(bb);
        bb &= bb - 1;
        Bitboard t_bb = get_queen_attacks(s, all_occ) & occ_opp;
        while (t_bb) {
            int t = lsb_index(t_bb);
            t_bb &= t_bb - 1;
            moves.push_back(static_cast<uint32_t>(s) | (static_cast<uint32_t>(t) << 6)
                           | (static_cast<uint32_t>(QUEEN) << 12) | color_shifted
                           | (static_cast<uint32_t>(piece_at_sq[t]) << 16)
                           | (static_cast<uint32_t>(NONE_PIECE) << 19)
                           | (static_cast<uint32_t>(t) << 25));
        }
    }

    Bitboard king_bb_p = board.bitboards[color][KING];
    if (king_bb_p) {
        int s = lsb_index(king_bb_p);
        Bitboard t_bb = KING_ATTACKS[s] & occ_opp;
        while (t_bb) {
            int t = lsb_index(t_bb);
            t_bb &= t_bb - 1;
            moves.push_back(static_cast<uint32_t>(s) | (static_cast<uint32_t>(t) << 6)
                           | (static_cast<uint32_t>(KING) << 12) | color_shifted
                           | (static_cast<uint32_t>(piece_at_sq[t]) << 16)
                           | (static_cast<uint32_t>(NONE_PIECE) << 19)
                           | (static_cast<uint32_t>(t) << 25));
        }
        // Rochade kann per Definition nie ein Schlagzug sein -- kein Castle-Zweig noetig.
    }

    return moves;
}

MoveList generate_legal_captures(Board& board) {
    int color = board.side_to_move;
    Bitboard king_bb = board.bitboards[color][KING];
    if (king_bb == 0) return {};
    int king_sq = lsb_index(king_bb);

    Bitboard checkers = compute_checkers(board, king_sq, color);
    int num_checkers = (checkers == 0) ? 0 : ((checkers & (checkers - 1)) == 0 ? 1 : 2);

    MoveList candidates = generate_pseudo_legal_captures(board);

    if (num_checkers >= 2) {
        MoveList legal;
        for (uint32_t move : candidates) {
            if (mv_piece(move) != KING) continue;
            make_move(board, move);
            if (!is_in_check(board, color)) legal.push_back(move);
            unmake_move(board);
        }
        return legal;
    }

    Bitboard pin_mask[64];
    compute_pins(board, king_sq, color, pin_mask);

    bool has_evasion_mask = (num_checkers == 1);
    Bitboard evasion_mask = 0;
    if (has_evasion_mask) {
        int checker_sq = lsb_index(checkers);
        evasion_mask = evasion_mask_fn(board, king_sq, checker_sq);
    }

    MoveList legal;
    for (uint32_t move : candidates) {
        int piece = mv_piece(move);
        int flag = mv_flag(move);
        int to_sq = mv_to(move);

        if (piece == KING || flag == EN_PASSANT) {
            make_move(board, move);
            if (!is_in_check(board, color)) legal.push_back(move);
            unmake_move(board);
            continue;
        }

        if (has_evasion_mask && !((evasion_mask >> to_sq) & 1)) continue;

        int from_sq = mv_from(move);
        if (!((pin_mask[from_sq] >> to_sq) & 1)) continue;

        legal.push_back(move);
    }

    return legal;
}

MoveList generate_legal_moves(Board& board) {
    int color = board.side_to_move;
    Bitboard king_bb = board.bitboards[color][KING];
    if (king_bb == 0) return {};
    int king_sq = lsb_index(king_bb);

    Bitboard checkers = compute_checkers(board, king_sq, color);
    int num_checkers = (checkers == 0) ? 0 : ((checkers & (checkers - 1)) == 0 ? 1 : 2);

    MoveList pseudo = generate_pseudo_legal_moves(board);

    if (num_checkers >= 2) {
        MoveList legal;
        for (uint32_t move : pseudo) {
            if (mv_piece(move) != KING) continue;
            make_move(board, move);
            if (!is_in_check(board, color)) legal.push_back(move);
            unmake_move(board);
        }
        return legal;
    }

    Bitboard pin_mask[64];
    compute_pins(board, king_sq, color, pin_mask);

    bool has_evasion_mask = (num_checkers == 1);
    Bitboard evasion_mask = 0;
    if (has_evasion_mask) {
        int checker_sq = lsb_index(checkers);
        evasion_mask = evasion_mask_fn(board, king_sq, checker_sq);
    }

    MoveList legal;
    for (uint32_t move : pseudo) {
        int piece = mv_piece(move);
        int flag = mv_flag(move);
        int to_sq = mv_to(move);

        if (piece == KING || flag == EN_PASSANT) {
            make_move(board, move);
            if (!is_in_check(board, color)) legal.push_back(move);
            unmake_move(board);
            continue;
        }

        if (has_evasion_mask && !((evasion_mask >> to_sq) & 1)) continue;

        int from_sq = mv_from(move);
        if (!((pin_mask[from_sq] >> to_sq) & 1)) continue;

        legal.push_back(move);
    }

    return legal;
}
