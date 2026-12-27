// datagen.cpp
// Erzeugt Tuning-Daten per Selfplay: die Engine spielt Partien gegen sich selbst, ruhige
// Stellungen werden mit dem Partieergebnis (aus Weiss-Sicht) gespeichert.
//
// Ausgabeformat (eine Zeile pro Stellung, wie im Ethereal-Paper):
//     <FEN> [1.0]     Weiss gewinnt
//     <FEN> [0.5]     Remis
//     <FEN> [0.0]     Schwarz gewinnt
//
// Aufruf:  datagen --games 2000 --depth 6 --seed 1 --out dataset_1.txt
// Fuer mehrere Kerne mehrere PROZESSE mit unterschiedlichem --seed und --out starten
// (die Suche nutzt globale Tabellen und ist nicht fuer Threads gebaut). Der Tuner
// kann danach mehrere Dateien gleichzeitig einlesen. Partien werden erst nach dem
// Ende geschrieben und die Datei im Append-Modus geoeffnet -> jederzeit abbrechbar,
// bereits geschriebene Partien bleiben gueltig.
#include "board.h"
#include "attacks.h"
#include "magic.h"
#include "zobrist.h"
#include "weights.h"
#include "moves.h"
#include "engine.h"
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <random>
#include <string>
#include <vector>

namespace {

struct Options {
    int games = 1000;
    int depth = 6;                 // feste Suchtiefe pro Zug
    uint64_t seed = 0;             // 0 = zufaellig
    std::string out = "dataset.txt";
    double sample = 0.3;           // Anteil der ruhigen Stellungen, die gespeichert werden
    int random_plies = 8;          // zufaellige Eroeffnungszuege (Vielfalt)
    double open_margin = 1.5;      // Bauerneinheiten: staerker unausgeglichene Eroeffnungen werden verworfen
    double win_margin = 6.0;       // Adjudikation: Vorsprung in Bauerneinheiten ...
    int win_plies = 5;             // ... ueber so viele Halbzuege in Folge
    double draw_margin = 0.10;     // Adjudikation Remis: |Bewertung| darunter ...
    int draw_plies = 12;           // ... ueber so viele Halbzuege in Folge ...
    int draw_min_ply = 70;         // ... frueheste Halbzug-Nummer dafuer
    int max_plies = 400;
};

// Der Info-Callback der Suche ist ein einfacher Funktionszeiger, deshalb merkt er sich
// den letzten Wert in globalen Variablen. Der Score ist aus Sicht des Spielers am Zug.
double g_last_score = 0.0;
void capture_score(int, double score, int64_t, int64_t, uint32_t) { g_last_score = score; }

bool insufficient_material(const Board& b) {
    Bitboard heavy = b.bitboards[WHITE][PAWN] | b.bitboards[BLACK][PAWN] | b.bitboards[WHITE][ROOK] |
                     b.bitboards[BLACK][ROOK] | b.bitboards[WHITE][QUEEN] | b.bitboards[BLACK][QUEEN];
    if (heavy) return false;
    Bitboard minors = b.bitboards[WHITE][KNIGHT] | b.bitboards[BLACK][KNIGHT] |
                      b.bitboards[WHITE][BISHOP] | b.bitboards[BLACK][BISHOP];
    return popcount(minors) <= 1;   // K gegen K, oder K + ein Leichtfigur gegen K
}

const char* result_text(double r) { return r == 1.0 ? "[1.0]" : (r == 0.0 ? "[0.0]" : "[0.5]"); }

// Spielt eine Partie. Gibt false zurueck, wenn keine brauchbare Eroeffnung gefunden wurde.
// result: 1.0 / 0.5 / 0.0 aus Weiss-Sicht. positions: die gesammelten FENs.
bool play_game(const Options& opt, std::mt19937_64& rng, double& result, std::vector<std::string>& positions) {
    positions.clear();
    reset_position_state();
    Board board;

    // 1) Zufaellige Eroeffnung, dann kurzer Test, ob sie halbwegs ausgeglichen ist.
    for (int i = 0; i < opt.random_plies; i++) {
        MoveList ml = generate_legal_moves(board);
        if (ml.empty()) return false;
        make_move(board, ml[static_cast<int>(rng() % static_cast<uint64_t>(ml.size()))]);
    }
    if (generate_legal_moves(board).empty()) return false;
    choose_move_iterative(board, board.side_to_move, 4, 1e9, capture_score);
    if (std::fabs(g_last_score) > opt.open_margin) return false;

    // 2) Partie spielen.
    int win_streak = 0, win_sign = 0, draw_streak = 0;
    for (int ply = opt.random_plies; ply < opt.max_plies; ply++) {
        int stm = board.side_to_move;
        MoveList ml = generate_legal_moves(board);
        if (ml.empty()) {                       // Matt oder Patt
            result = is_in_check(board, stm) ? (stm == WHITE ? 0.0 : 1.0) : 0.5;
            return true;
        }
        if (insufficient_material(board) || board.halfmove_clock >= 100 ||
            count_hash_occurrences(board, board.hash) >= 3) {
            result = 0.5;
            return true;
        }

        uint32_t move = choose_move_iterative(board, stm, opt.depth, 1e9, capture_score);
        if (move == NO_MOVE) move = ml[0];
        double white_score = (stm == WHITE) ? g_last_score : -g_last_score;   // Weiss-Sicht, Bauerneinheiten

        // Adjudikation: klarer Vorsprung ueber mehrere Halbzuege / lange ausgeglichen.
        int sign = (white_score > 0) - (white_score < 0);
        if (std::fabs(white_score) >= opt.win_margin && sign == win_sign) win_streak++;
        else win_streak = (std::fabs(white_score) >= opt.win_margin) ? 1 : 0;
        win_sign = (std::fabs(white_score) >= opt.win_margin) ? sign : 0;
        if (win_streak >= opt.win_plies) { result = (win_sign > 0) ? 1.0 : 0.0; return true; }

        if (std::fabs(white_score) <= opt.draw_margin) draw_streak++; else draw_streak = 0;
        if (ply >= opt.draw_min_ply && draw_streak >= opt.draw_plies) { result = 0.5; return true; }

        // Stellung speichern, wenn "ruhig": nicht im Schach, bester Zug ist kein Schlag,
        // keine Umwandlung, kein en passant, und die Partie ist noch nicht entschieden.
        bool quiet = !is_in_check(board, stm) && mv_captured(move) == NONE_PIECE &&
                     mv_promotion(move) == NONE_PIECE && mv_flag(move) != EN_PASSANT &&
                     std::fabs(white_score) < opt.win_margin;
        if (quiet && std::uniform_real_distribution<double>(0.0, 1.0)(rng) < opt.sample)
            positions.push_back(board.to_fen());

        make_move(board, move);
    }
    result = 0.5;   // zu lange Partie
    return true;
}

}  // namespace

int main(int argc, char** argv) {
    Options opt;
    for (int i = 1; i < argc; i++) {
        std::string a = argv[i];
        auto next = [&]() -> std::string {
            if (i + 1 >= argc) { std::cerr << "Fehlender Wert fuer " << a << "\n"; std::exit(2); }
            return argv[++i];
        };
        if (a == "--games") opt.games = std::stoi(next());
        else if (a == "--depth") opt.depth = std::stoi(next());
        else if (a == "--seed") opt.seed = std::stoull(next());
        else if (a == "--out") opt.out = next();
        else if (a == "--sample") opt.sample = std::stod(next());
        else if (a == "--random-plies") opt.random_plies = std::stoi(next());
        else { std::cerr << "Unbekannte Option: " << a << "\n"; return 2; }
    }
    if (opt.seed == 0) opt.seed = std::random_device{}() ^ static_cast<uint64_t>(
        std::chrono::steady_clock::now().time_since_epoch().count());

    init_attack_tables(); init_magic_bitboards(); init_pext_bitboards();
    init_zobrist(); init_weights(); init_eval_tables(); init_search();

    std::mt19937_64 rng(opt.seed);
    std::ofstream out(opt.out, std::ios::app);
    if (!out) { std::cerr << "Kann " << opt.out << " nicht oeffnen\n"; return 1; }
    std::cerr << "datagen: " << opt.games << " Partien, Tiefe " << opt.depth << ", seed " << opt.seed
              << ", Ausgabe " << opt.out << "\n";

    auto t0 = std::chrono::steady_clock::now();
    int done = 0, w = 0, d = 0, l = 0;
    long total_positions = 0;
    std::vector<std::string> positions;
    while (done < opt.games) {
        double result = 0.5;
        if (!play_game(opt, rng, result, positions)) continue;   // unbrauchbare Eroeffnung -> neu wuerfeln
        for (const std::string& fen : positions) out << fen << " " << result_text(result) << "\n";
        out.flush();
        total_positions += static_cast<long>(positions.size());
        done++;
        if (result == 1.0) w++; else if (result == 0.0) l++; else d++;
        if (done % 10 == 0 || done == opt.games) {
            double s = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
            std::cerr << "  " << done << "/" << opt.games << " Partien  (W " << w << " / D " << d << " / L " << l
                      << ")  " << total_positions << " Stellungen  " << static_cast<int>(s) << " s\n";
        }
    }
    return 0;
}
