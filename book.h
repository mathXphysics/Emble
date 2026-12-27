// book.h
// Entspricht book.py. WICHTIGER UNTERSCHIED: book.py nutzt die Python-Bibliothek
// python-chess (chess.polyglot), um die .bin-Dateien zu lesen. Diese Bibliothek
// gibt es in C++ nicht -- deshalb ist hier ein eigenstaendiger, minimaler
// Polyglot-Reader eingebaut (siehe book.cpp). Das Dateiformat selbst (.bin) ist
// ein offener Standard, unabhaengig von Python -- dieselben Buch-Dateien
// (Cerebellum3Merge.bin usw.) funktionieren unveraendert.
#pragma once

#include "board.h"
#include <cstdint>
#include <string>

constexpr int MAX_BOOK_PLY = 50;

// Verzeichnis, in dem die .bin-Dateien liegen -- entspricht _BOOKS_DIR in book.py
// (dort relativ zum Skript-Pfad ermittelt; in C++ gibt es dafuer keinen portablen
// Standardweg ohne Plattform-spezifischen Code, deshalb hier ein einstellbarer
// Pfad relativ zum Arbeitsverzeichnis -- Default "book", passend zur Original-
// Ordnerstruktur book/Cerebellum3Merge.bin usw.).
extern std::string BOOK_DIR;

// Entspricht get_book_move(board, ply_count, weighted=False). Gibt NO_MOVE
// zurueck, wenn kein Buchzug gefunden wurde (Python: None).
uint32_t get_book_move(Board& board, int ply_count, bool weighted = false);
