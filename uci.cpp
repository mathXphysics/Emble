// uci.cpp
// Entspricht uci.py. UCI ("Universal Chess Interface") ist ein simples Text-
// Protokoll: die GUI schreibt Kommandos auf stdin ("position ...", "go ..."),
// die Engine antwortet auf stdout ("bestmove ..."). Fast jede Schach-GUI
// (Arena, CuteChess, Fritz, ...) kann eine UCI-Engine als .exe einbinden.
#include "board.h"
#include "attacks.h"
#include "magic.h"
#include "zobrist.h"
#include "weights.h"
#include "moves.h"
#include "engine.h"
#include "book.h"
#include "syzygy.h"
#include <iostream>
#include <sstream>
#include <string>
#include <vector>
#include <chrono>
#include <cmath>
#include <algorithm>

static int uci_to_square(const std::string& s) {
    int col = s[0] - 'a';
    int row = s[1] - '1';
    return row * 8 + col;
}

static std::string square_to_uci(int square) {
    char col = 'a' + (square % 8);
    int row = square / 8 + 1;
    return std::string(1, col) + std::to_string(row);
}

static const char PROMO_CHAR[6] = {' ', 'n', 'b', 'r', 'q', ' '};   // Index = PieceType (KNIGHT=1..QUEEN=4)

static std::string move_to_uci_string(uint32_t move) {
    std::string result = square_to_uci(mv_from(move)) + square_to_uci(mv_to(move));
    int promo = mv_promotion(move);
    if (promo == KNIGHT || promo == BISHOP || promo == ROOK || promo == QUEEN) {
        result += PROMO_CHAR[promo];
    }
    return result;
}

static double MATE_VALUE_LOCAL = 100000.0;
static double MATE_THRESHOLD_LOCAL = 100000.0 - 1000.0;

static std::string format_score(double score) {
    if (score >= MATE_THRESHOLD_LOCAL) {
        double plies = MATE_VALUE_LOCAL - score;
        return "mate " + std::to_string(static_cast<int>((plies + 1) / 2));
    }
    if (score <= -MATE_THRESHOLD_LOCAL) {
        double plies = MATE_VALUE_LOCAL + score;
        return "mate -" + std::to_string(static_cast<int>((plies + 1) / 2));
    }
    return "cp " + std::to_string(static_cast<int>(std::lround(score * 100)));
}

// Wird als info_callback an choose_move_iterative durchgereicht -- entspricht
// _print_uci_info in uci.py. Muss exakt die Funktionssignatur aus search.h
// (InfoCallback) treffen, deshalb eine ganz normale freie Funktion (kein Lambda
// mit Capture -- Funktionszeiger koennen nichts einfangen, brauchen wir hier aber
// auch nicht, weil alles ueber die Parameter reinkommt).
static void print_uci_info(int depth, double score, int64_t nodes, int64_t elapsed_ms, uint32_t move) {
    if (move == NO_MOVE) return;
    std::cout << "info depth " << depth << " score " << format_score(score)
               << " nodes " << nodes << " time " << elapsed_ms
               << " pv " << move_to_uci_string(move) << std::endl;
}

static bool parse_and_apply_move(Board& board, const std::string& move_str) {
    int from_sq = uci_to_square(move_str.substr(0, 2));
    int to_sq = uci_to_square(move_str.substr(2, 2));
    int promo_val = NONE_PIECE;
    if (move_str.size() == 5) {
        switch (move_str[4]) {
            case 'q': promo_val = QUEEN; break;
            case 'r': promo_val = ROOK; break;
            case 'b': promo_val = BISHOP; break;
            case 'n': promo_val = KNIGHT; break;
        }
    }
    for (uint32_t move : generate_legal_moves(board)) {
        if (mv_from(move) == from_sq && mv_to(move) == to_sq && mv_promotion(move) == promo_val) {
            make_move(board, move);
            return true;
        }
    }
    return false;
}

static std::vector<std::string> split(const std::string& s) {
    std::istringstream iss(s);
    std::vector<std::string> parts;
    std::string tok;
    while (iss >> tok) parts.push_back(tok);
    return parts;
}

static int move_overhead_ms = 100;   // UCI "Move Overhead": Puffer fuer Pipe/GUI-Latenz pro Zug
static double thinking_time = 21.0;   // entspricht thinking_time in engine.py (Default-Bedenkzeit in Sekunden)

// Frueher der Einstiegspunkt (main) dieser Datei -- jetzt eine ganz normale
// Funktion, aufgerufen aus main.cpp, wenn erkannt wurde, dass eine Schach-GUI
// (nicht du per Doppelklick) das Programm gestartet hat.
int run_uci() {
    init_attack_tables();
    init_magic_bitboards();
    init_pext_bitboards();
    init_zobrist();
    init_weights();
    init_eval_tables();
    init_search();

    Board board;
    int color = WHITE;

    // Fuer die Entscheidung, ob die Suchtabellen zwischen zwei "position"-Befehlen behalten werden:
    // Setzt eine GUI die laufende Partie fort ("position ... moves" mit denselben Zuegen plus neuen),
    // bleiben Transposition Table, Killer und History erhalten -- die Suche des letzten Zuges hat
    // fuer den naechsten schon vorgearbeitet. Bei einer neuen Partie wird alles geleert.
    std::string prev_start_key;
    std::vector<std::string> prev_moves;
    bool have_prev = false;

    std::string line;
    while (std::getline(std::cin, line)) {
        if (line == "uci") {
            std::cout << "id name Emble 10.4" << std::endl;
            std::cout << "id author Malte Freiherr" << std::endl;
            std::cout << "option name Hash type spin default 128 min 1 max 4096" << std::endl;
            std::cout << "option name Threads type spin default 1 min 1 max 64" << std::endl;
            std::cout << "option name Move Overhead type spin default 100 min 0 max 5000" << std::endl;
            std::cout << "option name Ponder type check default true" << std::endl;
            std::cout << "option name UCI_ShowWDL type check default false" << std::endl;
            std::cout << "option name SyzygyPath type string default <empty>" << std::endl;
            std::cout << "uciok" << std::endl;
        } else if (line.rfind("setoption", 0) == 0) {
            // Format: "setoption name <Name mit Leerzeichen> [value <Wert>]".
            // Hash und Move Overhead werden jetzt wirklich uebernommen; alle anderen
            // Optionen werden weiterhin akzeptiert und ignoriert (kein Absturz).
            auto parts = split(line);
            std::string name, value;
            size_t i = 1;
            if (i < parts.size() && parts[i] == "name") i++;
            for (; i < parts.size() && parts[i] != "value"; i++) { if (!name.empty()) name += " "; name += parts[i]; }
            if (i < parts.size() && parts[i] == "value") {
                for (i++; i < parts.size(); i++) { if (!value.empty()) value += " "; value += parts[i]; }
            }
            try {
                if (name == "Hash" && !value.empty()) {
                    set_hash_size_mb(std::clamp(std::stoi(value), 1, 4096));
                } else if (name == "Threads" && !value.empty()) {
                    set_thread_count(std::stoi(value));
                } else if (name == "SyzygyPath") {
                    const int largest = syzygy_init(value);
                    std::cout << "info string Syzygy: bis zu " << largest << " Steine" << std::endl;
                } else if (name == "Move Overhead" && !value.empty()) {
                    move_overhead_ms = std::clamp(std::stoi(value), 0, 5000);
                }
            } catch (const std::exception&) {
                // Ungueltiger Zahlenwert von der GUI: Option ignorieren statt abstuerzen.
            }
        } else if (line == "ucinewgame") {
            reset_position_state();
            have_prev = false;
        } else if (line == "isready") {
            std::cout << "readyok" << std::endl;
        } else if (line == "quit") {
            break;
        } else if (line.rfind("position", 0) == 0) {
            auto parts = split(line);

            size_t moves_index = parts.size();
            for (size_t i = 0; i < parts.size(); i++) if (parts[i] == "moves") { moves_index = i; break; }

            std::string fen;
            bool from_fen = parts.size() > 1 && parts[1] == "fen";
            if (from_fen) {
                for (size_t i = 2; i < moves_index; i++) { if (i > 2) fen += " "; fen += parts[i]; }
            }
            std::string start_key = from_fen ? "fen " + fen : "startpos";
            std::vector<std::string> new_moves;
            if (moves_index < parts.size()) new_moves.assign(parts.begin() + static_cast<long>(moves_index) + 1, parts.end());

            // Fortsetzung der laufenden Partie? Dann Suchtabellen behalten, sonst alles zuruecksetzen.
            bool continues = have_prev && start_key == prev_start_key && new_moves.size() >= prev_moves.size() &&
                             std::equal(prev_moves.begin(), prev_moves.end(), new_moves.begin());
            if (!continues) reset_position_state();
            prev_start_key = start_key;
            prev_moves = new_moves;
            have_prev = true;

            if (from_fen) {
                board = Board(fen);
            } else {
                board = Board();
            }

            color = (board.side_to_move == WHITE) ? WHITE : BLACK;

            if (moves_index < parts.size()) {
                for (size_t i = moves_index + 1; i < parts.size(); i++) {
                    parse_and_apply_move(board, parts[i]);
                    color = opposite(color);
                }
            }
        } else if (line.rfind("go", 0) == 0) {
            // Wie in uci.py: erst das Eroeffnungsbuch fragen, nur wenn das
            // nichts liefert, wirklich suchen.
            int ply_count = static_cast<int>(board.history.size());
            uint32_t book_move = get_book_move(board, ply_count);
            if (book_move != NO_MOVE) {
                std::cout << "bestmove " << move_to_uci_string(book_move) << std::endl;
                continue;
            }

            auto parts = split(line);
            double time_limit = thinking_time;

            auto find_val = [&](const std::string& key) -> long {
                for (size_t i = 0; i < parts.size(); i++) {
                    if (parts[i] == key && i + 1 < parts.size()) return std::stol(parts[i + 1]);
                }
                return -1;
            };

            long movetime = find_val("movetime");
            double soft_time = 0.0;   // 0 = die Suche nimmt 60 % von time_limit
            if (movetime != -1) {
                // Feste Zeit pro Zug: vollstaendig nutzen.
                time_limit = movetime / 1000.0;
                soft_time = time_limit;
            } else {
                long my_time = find_val(color == WHITE ? "wtime" : "btime");
                long my_inc  = find_val(color == WHITE ? "winc"  : "binc");
                if (my_time != -1) {
                    // Der Move-Overhead ist eine Reserve auf die Restzeit. Er wird nicht mehr von jedem
                    // einzelnen Zugbudget abgezogen (das kostete bei 10+0.1 rund ein Viertel der Zeit).
                    double inc = (my_inc > 0) ? my_inc / 1000.0 : 0.0;
                    double remaining = std::max(0.0, (my_time - move_overhead_ms) / 1000.0);
                    long movestogo = find_val("movestogo");
                    double moves_left = (movestogo > 0) ? std::min<double>(20.0, movestogo + 1.0) : 20.0;
                    double base = remaining / moves_left + inc * 0.75;

                    // Harte Grenze fuer schwierige Zuege: das 2,5-fache, aber nie mehr als 25 % der Restzeit.
                    time_limit = std::max(0.005, std::min(base * 2.5, remaining * 0.25));
                    soft_time = std::min(base * 0.6, time_limit);
                }
            }

            // Zusatzzeit fuer den Root-Sicherheitscheck der Suche: hoechstens 25 % der Restzeit
            // abzueglich der schon verplanten Zeit; bei "movetime" gar keine (feste Zeit).
            double max_extra = 3.0;
            if (movetime != -1) {
                max_extra = 0.0;
            } else {
                long my_time_left = find_val(color == WHITE ? "wtime" : "btime");
                if (my_time_left != -1) {
                    double left_s = std::max(0.0, (my_time_left - move_overhead_ms) / 1000.0);
                    max_extra = std::clamp(left_s * 0.25 - time_limit, 0.0, 3.0);
                }
            }

            uint32_t move = choose_move_iterative(board, color, 99, time_limit, print_uci_info, max_extra, soft_time);
            if (move == NO_MOVE) {
                // Extreme Zeitnot: Tiefe 1 wurde nicht fertig. Ohne "bestmove" ginge die Partie verloren.
                auto legal = generate_legal_moves(board);
                if (!legal.empty()) move = legal[0];
            }
            if (move != NO_MOVE) {
                std::cout << "bestmove " << move_to_uci_string(move) << std::endl;
            }
        }
    }
    return 0;
}
