// attacks.h
// Entspricht attacks.py: vorab berechnete Angriffs-Bitboards fuer Springer, Koenig
// und Bauern (das sind "Sprung"-Figuren, deren Angriffe nicht von anderen Steinen
// blockiert werden koennen -- deshalb reicht eine feste Tabelle pro Feld).
// Laeufer/Turm/Dame ("schleichende" Figuren) kommen in magic.h, weil deren
// Angriffe von der Brettbelegung abhaengen.
#pragma once

#include "board.h"

// extern = "diese globale Variable existiert, ihre eigentliche Definition (mit Werten)
// liegt in einer .cpp-Datei". Das ist noetig, weil Header oft in mehreren .cpp-Dateien
// eingebunden werden -- ohne extern wuerde die Variable mehrfach definiert und der
// Linker wuerde sich beschweren. In Python gibt es dieses Problem nicht, weil ein
// Modul nur einmal importiert/ausgefuehrt wird.
extern Bitboard KNIGHT_ATTACKS[64];
extern Bitboard KING_ATTACKS[64];
extern Bitboard PAWN_ATTACKS[2][64];   // [color][square], entspricht PAWN_ATTACKS[by_color] in Python

// Muss einmal beim Programmstart aufgerufen werden, um obige Tabellen zu fuellen
// (entspricht den Modul-Level-Listcomprehensions in attacks.py, die beim "import"
// automatisch laufen -- in C++ gibt es das nicht automatisch, wir rufen es explizit
// in main() auf).
void init_attack_tables();

Bitboard pawn_pushes_single(int square, int color, Bitboard occupancy);
Bitboard pawn_pushes_double(int square, int color, Bitboard occupancy);

// Fuer's Eval (bewerte_material) gebraucht -- entspricht FILE_MASKS,
// PASSED_PAWN_MASK_WHITE/BLACK aus attacks.py. ADJACENT_FILE_MASKS ist nur
// eine interne Hilfstabelle beim Aufbau der Passed-Pawn-Masken, wird aber
// (wie in Python) auch mit exportiert, falls spaeter mal gebraucht.
extern Bitboard FILE_MASKS[8];
extern Bitboard ADJACENT_FILE_MASKS[8];
extern Bitboard PASSED_PAWN_MASK_WHITE[64];
extern Bitboard PASSED_PAWN_MASK_BLACK[64];
