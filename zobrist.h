// zobrist.h
// Entspricht zobrist.py. WICHTIG (wie schon bei den Magic-Zahlen): die konkreten
// Zufallszahlen muessen NICHT mit Python uebereinstimmen. Zobrist-Hashing
// funktioniert mit JEDER Menge zufaelliger 64-Bit-Zahlen korrekt, solange sie
// konsistent verwendet werden -- der Sinn ist nur "moeglichst kollisionsarme
// Fingerabdruecke", keine spezifischen Werte.
#pragma once

#include "board.h"

extern uint64_t ZOBRIST_PIECE[2][6][64];
extern uint64_t ZOBRIST_TURN;
extern uint64_t ZOBRIST_CASTLING[4];
extern uint64_t ZOBRIST_EP_FILE[8];

void init_zobrist();   // einmal beim Programmstart aufrufen (vor jeder Hash-Nutzung)

uint64_t compute_hash(const Board& board);         // volle Neuberechnung, z.B. bei Board-Erzeugung
uint64_t compute_pawn_hash(const Board& board);     // nur Bauern -- fuer die Correction History (Schritt 4 spaeter)
