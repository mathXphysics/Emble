#include "board.h"
#include "zobrist.h"
#include "engine.h"
#include <sstream>
#include <iostream>
#include <cctype>

Board::Board() : Board(std::string()) {}

Board::Board(const std::string& fen) {
    for (int c = 0; c < 2; c++)
        for (int pt = 0; pt < 6; pt++)
            bitboards[c][pt] = 0;
    side_to_move = WHITE;
    castling_rights = CR_ALL;
    ep_square = -1;
    halfmove_clock = 0;

    if (fen.empty()) {
        setup_start_position();
    } else {
        setup_from_fen(fen);
    }

    init_derived_state();
    compute_material_and_phase(*this, mg_score, eg_score, phase);
    hash = compute_hash(*this);
    pawn_hash = compute_pawn_hash(*this);
    position_history.push_back(hash);

}

void Board::setup_start_position() {
    bitboards[WHITE][PAWN]   = RANK_1 << 8;
    bitboards[WHITE][ROOK]   = bb_of_square(sq(0, 0)) | bb_of_square(sq(7, 0));
    bitboards[WHITE][KNIGHT] = bb_of_square(sq(1, 0)) | bb_of_square(sq(6, 0));
    bitboards[WHITE][BISHOP] = bb_of_square(sq(2, 0)) | bb_of_square(sq(5, 0));
    bitboards[WHITE][QUEEN]  = bb_of_square(sq(3, 0));
    bitboards[WHITE][KING]   = bb_of_square(sq(4, 0));

    bitboards[BLACK][PAWN]   = RANK_1 << 48;
    bitboards[BLACK][ROOK]   = bb_of_square(sq(0, 7)) | bb_of_square(sq(7, 7));
    bitboards[BLACK][KNIGHT] = bb_of_square(sq(1, 7)) | bb_of_square(sq(6, 7));
    bitboards[BLACK][BISHOP] = bb_of_square(sq(2, 7)) | bb_of_square(sq(5, 7));
    bitboards[BLACK][QUEEN]  = bb_of_square(sq(3, 7));
    bitboards[BLACK][KING]   = bb_of_square(sq(4, 7));

    recompute_occupancy();
}

void Board::setup_from_fen(const std::string& fen) {
    std::istringstream iss(fen);
    std::string board_part, side_part, castle_part, ep_part;
    int halfmove_part, fullmove_part;
    iss >> board_part >> side_part >> castle_part >> ep_part >> halfmove_part >> fullmove_part;

    auto piece_from_char = [](char ch, int& color, int& pt) {
        color = std::isupper(static_cast<unsigned char>(ch)) ? WHITE : BLACK;
        switch (std::tolower(static_cast<unsigned char>(ch))) {
            case 'p': pt = PAWN; break;
            case 'n': pt = KNIGHT; break;
            case 'b': pt = BISHOP; break;
            case 'r': pt = ROOK; break;
            case 'q': pt = QUEEN; break;
            case 'k': pt = KING; break;
            default: pt = NONE_PIECE; break;
        }
    };

    int rank = 7;
    int file = 0;
    for (char ch : board_part) {
        if (ch == '/') {
            rank--;
            file = 0;
        } else if (std::isdigit(static_cast<unsigned char>(ch))) {
            file += ch - '0';
        } else {
            int color, pt;
            piece_from_char(ch, color, pt);
            bitboards[color][pt] |= bb_of_square(sq(file, rank));
            file++;
        }
    }

    recompute_occupancy();

    side_to_move = (side_part == "w") ? WHITE : BLACK;

    castling_rights = 0;
    if (castle_part.find('K') != std::string::npos) castling_rights |= CR_WHITE_SHORT;
    if (castle_part.find('Q') != std::string::npos) castling_rights |= CR_WHITE_LONG;
    if (castle_part.find('k') != std::string::npos) castling_rights |= CR_BLACK_SHORT;
    if (castle_part.find('q') != std::string::npos) castling_rights |= CR_BLACK_LONG;

    if (ep_part == "-") {
        ep_square = -1;
    } else {
        int ep_file = ep_part[0] - 'a';
        int ep_rank = ep_part[1] - '1';
        ep_square = sq(ep_file, ep_rank);
    }

    halfmove_clock = halfmove_part;

    int ply_count = (fullmove_part - 1) * 2;
    if (side_to_move == BLACK) ply_count += 1;
    history.assign(ply_count, UndoInfo{0, 0, -1, 0, 0, 0});
}

void Board::recompute_occupancy() {
    occupancy[WHITE] = 0;
    occupancy[BLACK] = 0;
    for (int pt = 0; pt < 6; pt++) {
        occupancy[WHITE] |= bitboards[WHITE][pt];
        occupancy[BLACK] |= bitboards[BLACK][pt];
    }
    all_occupancy = occupancy[WHITE] | occupancy[BLACK];
}

void Board::init_derived_state() {
    for (int s = 0; s < 64; s++) {
        color_at[s] = -1;
        piece_at_sq[s] = NONE_PIECE;
    }
    for (int color = 0; color < 2; color++) {
        for (int pt = 0; pt < 6; pt++) {
            Bitboard bb = bitboards[color][pt];
            while (bb) {
                int s = lsb_index(bb);
                bb &= bb - 1;
                color_at[s] = color;
                piece_at_sq[s] = pt;
            }
        }
    }
}

void Board::print_ascii() const {
    static const char* symbols_white = "PNBRQK";
    static const char* symbols_black = "pnbrqk";
    for (int rank = 7; rank >= 0; rank--) {
        std::cout << (rank + 1) << " ";
        for (int file = 0; file < 8; file++) {
            int s = sq(file, rank);
            if (color_at[s] == -1) {
                std::cout << ". ";
            } else if (color_at[s] == WHITE) {
                std::cout << symbols_white[piece_at_sq[s]] << " ";
            } else {
                std::cout << symbols_black[piece_at_sq[s]] << " ";
            }
        }
        std::cout << "\n";
    }
    std::cout << "  a b c d e f g h\n";
}

std::string Board::to_fen() const {
    static const char* symbols_white = "PNBRQK";
    static const char* symbols_black = "pnbrqk";
    std::ostringstream out;

    for (int rank = 7; rank >= 0; rank--) {
        int empty = 0;
        for (int file = 0; file < 8; file++) {
            int s = sq(file, rank);
            if (color_at[s] == -1) {
                empty++;
            } else {
                if (empty > 0) { out << empty; empty = 0; }
                out << (color_at[s] == WHITE ? symbols_white[piece_at_sq[s]] : symbols_black[piece_at_sq[s]]);
            }
        }
        if (empty > 0) out << empty;
        if (rank > 0) out << "/";
    }

    out << (side_to_move == WHITE ? " w " : " b ");

    std::string castle_part;
    if (castling_rights & CR_WHITE_SHORT) castle_part += "K";
    if (castling_rights & CR_WHITE_LONG)  castle_part += "Q";
    if (castling_rights & CR_BLACK_SHORT) castle_part += "k";
    if (castling_rights & CR_BLACK_LONG)  castle_part += "q";
    out << (castle_part.empty() ? "-" : castle_part) << " ";

    if (ep_square == -1) {
        out << "-";
    } else {
        out << static_cast<char>('a' + file_of(ep_square)) << (rank_of(ep_square) + 1);
    }

    int fullmove = static_cast<int>(history.size()) / 2 + 1;
    out << " " << halfmove_clock << " " << fullmove;

    return out.str();
}

int count_hash_occurrences(const Board& board, uint64_t hash) {
    int count = 0;
    int n = static_cast<int>(board.position_history.size());
    int limit = (n < board.halfmove_clock + 1) ? n : board.halfmove_clock + 1;
    for (int i = 0; i < limit; i++) {
        if (board.position_history[n - 1 - i] == hash) {
            count++;
            if (count >= 3) break;
        }
    }
    return count;
}
