#pragma once

#include "board.h"
#include <cstdint>


extern int PIECE_VALUE[6];
extern int PHASE_WEIGHT[6];


extern double VALUE_TABLE_MG[2][6][64];
extern double VALUE_TABLE_EG[2][6][64];

void init_eval_tables();

// Einstellbares Material und Figur-Feld-Tabellen der Bewertung (Centipawn). Index: PieceType
// (PAWN..KING). Tabellen aus Weiss-Sicht, Zeile 0 = 8. Reihe. Nach Aenderungen
// refresh_eval_tables() aufrufen UND bei bestehenden Boards mg_score/eg_score neu berechnen
// (compute_material_and_phase), weil das Board die Summen mitfuehrt.
extern int EVAL_MAT_MG[6], EVAL_MAT_EG[6];
extern int EVAL_PST_MG[6][8][8], EVAL_PST_EG[6][8][8];
void rebuild_value_tables();

// Mobilitaet in Centipawn: ein Wert je Figurentyp (0 = Springer, 1 = Laeufer, 2 = Turm, 3 = Dame) und
// Anzahl erreichbarer Felder (nicht von eigenen Steinen belegt).
constexpr int MOB_MAX = 28;
constexpr int MOB_COUNT[4] = {9, 14, 15, 28};
extern int EVAL_MOB_MG[4][MOB_MAX], EVAL_MOB_EG[4][MOB_MAX];

// Nach Aenderungen an WEIGHTS_MG/WEIGHTS_EG aufrufen (Tuner): baut alle davon abhaengigen
// Tabellen neu und leert den Eval-Cache.
void refresh_eval_tables();

void compute_material_and_phase(const Board& board, double& mg_out, double& eg_out, int& phase_out);

double bewerte_material(const Board& board);

constexpr uint32_t NO_MOVE = 0xFFFFFFFFu;

extern int64_t NODE_COUNT;

void init_search();

// Setzt die Transposition-Table-Groesse (UCI-Option "Hash", in MB) und leert sie.
void set_hash_size_mb(int mb);

// Anzahl der Such-Threads (UCI-Option "Threads"). Nicht waehrend einer Suche aufrufen.
void set_thread_count(int n);

void reset_position_state();

// Remis-Erkennung der Suche (immer aktiv): zu wenig Material und Wiederholung im Suchbaum.
bool is_insufficient_material(const Board& board);
bool is_repetition_draw(const Board& board, size_t root_history_size);

using InfoCallback = void (*)(int depth, double score, int64_t nodes, int64_t elapsed_ms, uint32_t move);

// time_limit: harte Grenze, danach bricht die Suche ab. soft_time: Zielzeit, nach der keine neue Tiefe
// mehr begonnen wird (wird je nach Stabilitaet des besten Zuges gestreckt oder gekuerzt, nie ueber
// time_limit hinaus). soft_time <= 0 bedeutet 60 % von time_limit.
// max_extra_time: Obergrenze (Sekunden) fuer die Zusatzzeit des Root-Sicherheitschecks am
// Ende der Suche. Der Aufrufer muss sie aus seiner Restzeit ableiten, sonst kann die Suche
// die Uhr ueberziehen (siehe uci.cpp). 0 = Sicherheitscheck ausschalten.
uint32_t choose_move_iterative(Board& board, int color, int max_depth, double time_limit,
                                InfoCallback info_callback, double max_extra_time = 3.0,
                                double soft_time = 0.0);
