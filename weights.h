// weights.h
// Entspricht weights.py: benannte (mg, eg)-Gewichtspaare fuer bewerte_material(),
// interpoliert ueber die Spielphase. In Python war WEIGHTS ein Dict[str, list[int,int]]
// mit String-Keys ("PASSED_BASE" etc.). Ein Dict-Lookup per String ist in einer heissen
// Eval-Funktion (die pro Suche Millionen mal aufgerufen wird) unnoetig langsam.
// Deshalb hier ein enum als Index -- der Compiler loest w(PASSED_RANK_SQ, phase) zu einem
// simplen Array-Zugriff auf, kein String-Vergleich zur Laufzeit.
#pragma once

#include <string>

enum WeightName {
    PASSED_RANK_SQ, PASSED_UNSTOPPABLE,
    BISHOP_PAIR,
    DOUBLED_PAWN, ISOLATED_PAWN,
    UNDEVELOPED_MINOR,
    KING_SHIELD_FULL_PT, KING_SHIELD_HALF_PT, KING_SHIELD_WEIGHT,
    KING_CENTER_FILE, KING_FILE_OPEN, KING_FILE_SEMI_OPEN, KING_ZONE_MAJOR_ATTACK,
    ROOK_OPEN_FILE, ROOK_SEMI_OPEN_FILE, ROOK_ON_7TH,
    OUTPOST_KNIGHT, REACHABLE_OUTPOST_KNIGHT, REACHABLE_OUTPOST_BISHOP,
    THREAT_BY_MINOR_1, THREAT_BY_MINOR_2, THREAT_BY_MINOR_3, THREAT_BY_MINOR_4, THREAT_BY_MINOR_5,
    THREAT_BY_ROOK_1, THREAT_BY_ROOK_2, THREAT_BY_ROOK_3, THREAT_BY_ROOK_5,
    HANGING,
    TEMPO,
    NUM_WEIGHTS   // Trick: da das die letzte enum-Konstante ist, ist ihr Wert automatisch
                  // gleich der Anzahl der Eintraege davor -- praktisch fuer Array-Groessen.
};

// WEIGHTS_MG[name] / WEIGHTS_EG[name] entsprechen WEIGHTS[name][0] / WEIGHTS[name][1] in Python.
extern double WEIGHTS_MG[NUM_WEIGHTS];
extern double WEIGHTS_EG[NUM_WEIGHTS];

// Setzt die Startwerte (entspricht dem Dict-Literal in weights.py) und ueberschreibt
// sie danach, falls im Arbeitsverzeichnis eine Datei "tuned_weights.txt" liegt
// (entspricht dem automatischen Ueberladen am Ende von weights.py). Ein Hinweis
// zur geladenen Datei geht auf stderr, damit eine vergessene Datei nie still die
// Spielstaerke veraendert.
void init_weights();

// Name eines Gewichts als Text (so wie im enum), z.B. "OUTPOST_KNIGHT".
const char* weight_name(int index);

// Dateiformat: eine Zeile pro Gewicht, "NAME mg eg"; dazu optional Material ("MAT <FIGUR> mg eg",
// Centipawn) und Figur-Feld-Tabellen ("PST_MG <FIGUR> <64 Zahlen>" bzw. PST_EG, Zeile 0 = 8. Reihe);
// Zeilen mit '#' und Leerzeilen
// werden ignoriert. load_weights_file() gibt die Anzahl uebernommener Gewichte
// zurueck (-1 = Datei nicht lesbar); unbekannte Namen werden auf stderr gemeldet.
// save_weights_file() schreibt atomar (erst temporaere Datei, dann umbenennen),
// damit ein Abbruch mitten im Schreiben nie eine kaputte Datei hinterlaesst.
// extra_comment_lines (jede Zeile mit "#" beginnend) wird hinter der Kopfzeile eingefuegt;
// der Tuner legt dort seinen Fortschritt ab, die Engine ueberliest Kommentare.
int  load_weights_file(const std::string& path);
bool save_weights_file(const std::string& path, const std::string& extra_comment_lines = "");

// Muss nach JEDER Aenderung an WEIGHTS_MG/WEIGHTS_EG aufgerufen werden (baut W_TABLE neu).
// Fuer die komplette Eval siehe refresh_eval_tables() in engine.h (baut zusaetzlich
// die davon abhaengigen Bedrohungs-Tabellen und leert den Eval-Cache).
void refresh_weight_tables();

// Vorberechnete Interpolationstabelle: W_TABLE[name][phase] fuer phase 0..24.
// Entspricht w(name, phase) in weights.py. Wird in init_weights() gefuellt, mit
// EXAKT derselben Formel wie vorher -> bitgleiche Ergebnisse, aber pro Aufruf nur noch
// ein Speicherzugriff statt 2 Multiplikationen + 1 Division (bewerte_material()
// ruft w() pro Bewertung ~20x auf).
extern double W_TABLE[NUM_WEIGHTS][25];

inline double w(int name, int phase) {
    return W_TABLE[name][phase];
}
