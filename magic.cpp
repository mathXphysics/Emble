// magic.cpp
#include "magic.h"
#include <random>   // std::mt19937_64 -- C++-Standardbibliothek fuer Zufallszahlen

Bitboard BISHOP_MASKS[64];
Bitboard ROOK_MASKS[64];
Bitboard BISHOP_MAGICS[64];
Bitboard ROOK_MAGICS[64];
int BISHOP_SHIFTS[64];
int ROOK_SHIFTS[64];
std::vector<Bitboard> BISHOP_TABLE_DATA;
std::vector<Bitboard> ROOK_TABLE_DATA;
int BISHOP_OFFSETS[64];
int ROOK_OFFSETS[64];

std::vector<Bitboard> BISHOP_PEXT_DATA;
std::vector<Bitboard> ROOK_PEXT_DATA;
int BISHOP_PEXT_OFFSETS[64];
int ROOK_PEXT_OFFSETS[64];
bool USE_PEXT = false;

// Ein "Richtungspaar" (delta_rank, delta_file). std::pair ist ein einfaches
// 2er-Tupel, wie ein Python-Tupel (dr, df).
using Dir = std::pair<int, int>;
static const std::vector<Dir> BISHOP_DIRS = {{1, 1}, {1, -1}, {-1, 1}, {-1, -1}};
static const std::vector<Dir> ROOK_DIRS   = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};

// Entspricht _relevant_mask: alle Felder in eine Richtung, OHNE das jeweils
// letzte Feld am Brettrand (das braucht nie einen Blocker-Eintrag).
static Bitboard relevant_mask(int square, const std::vector<Dir>& dirs) {
    int r = square / 8, f = square % 8;
    Bitboard result = 0;
    for (auto [dr, df] : dirs) {
        int rr = r + dr, ff = f + df;
        while (rr >= 0 && rr <= 7 && ff >= 0 && ff <= 7) {
            int nr = rr + dr, nf = ff + df;
            if (nr >= 0 && nr <= 7 && nf >= 0 && nf <= 7) {
                result |= 1ULL << (rr * 8 + ff);
            }
            rr = nr; ff = nf;
        }
    }
    return result;
}

// Entspricht _slow_attacks: die "ehrliche", langsame Berechnung der Angriffe
// fuer eine gegebene Belegung -- damit bauen wir spaeter die Ground-Truth-Tabelle,
// gegen die wir jede Magic-Zahl beim Suchen pruefen.
static Bitboard slow_attacks(int square, Bitboard occupancy, const std::vector<Dir>& dirs) {
    int r = square / 8, f = square % 8;
    Bitboard result = 0;
    for (auto [dr, df] : dirs) {
        int rr = r + dr, ff = f + df;
        while (rr >= 0 && rr <= 7 && ff >= 0 && ff <= 7) {
            int target = rr * 8 + ff;
            result |= 1ULL << target;
            if (occupancy & (1ULL << target)) break;
            rr += dr; ff += df;
        }
    }
    return result;
}

// Entspricht _subsets_of_mask: iteriert ueber ALLE Teilmengen einer Bitmaske
// (das ist der klassische "Carry-Rippler"-Trick). Bei z.B. 10 gesetzten Bits
// in der Maske ergibt das 2^10 = 1024 Teilmengen.
static std::vector<Bitboard> subsets_of_mask(Bitboard mask) {
    std::vector<Bitboard> subsets;
    Bitboard subset = 0;
    while (true) {
        subsets.push_back(subset);
        subset = (subset - mask) & mask;
        if (subset == 0) break;
    }
    return subsets;
}

// Entspricht _find_magic: probiert zufaellige Kandidaten-Zahlen, bis eine
// gefunden wird, die alle Teilmengen kollisionsfrei auf ihre jeweiligen
// Angriffs-Bitboards abbildet.
static void find_magic(int square, Bitboard mask, const std::vector<Dir>& dirs,
                        std::mt19937_64& rng, Bitboard& magic_out, int& shift_out,
                        std::vector<Bitboard>& table_out) {
    int bits = popcount(mask);
    int size = 1 << bits;
    int shift = 64 - bits;

    std::vector<Bitboard> subsets = subsets_of_mask(mask);
    std::vector<Bitboard> ground_truth;
    ground_truth.reserve(subsets.size());
    for (Bitboard occ : subsets) {
        ground_truth.push_back(slow_attacks(square, occ, dirs));
    }

    while (true) {
        // Wie in magic.py: drei zufaellige 64-Bit-Zahlen per UND verknuepfen,
        // damit die meisten Bits 0 sind -- das erzeugt tendenziell "sparsamere"
        // und damit bessere Magic-Kandidaten. rng() liefert hier direkt ein
        // uint64_t (std::mt19937_64 ist auf 64 Bit ausgelegt).
        Bitboard magic = rng() & rng() & rng();
        if (magic == 0) continue;

        std::vector<Bitboard> table(size);
        std::vector<bool> filled(size, false);
        bool ok = true;
        for (size_t i = 0; i < subsets.size(); i++) {
            Bitboard occ = subsets[i];
            Bitboard atk = ground_truth[i];
            // Unsigned-Multiplikation in C++ laeuft automatisch modulo 2^64 ueber
            // (definiertes Verhalten bei unsigned-Ueberlauf) -- das entspricht exakt
            // dem "& FULL" nach jeder Multiplikation in deinem Python-Code.
            int idx = static_cast<int>((occ * magic) >> shift);
            if (!filled[idx]) {
                table[idx] = atk;
                filled[idx] = true;
            } else if (table[idx] != atk) {
                ok = false;
                break;
            }
        }
        if (ok) {
            magic_out = magic;
            shift_out = shift;
            table_out = std::move(table);
            return;
        }
    }
}

static void build_tables(const std::vector<Dir>& dirs, Bitboard* masks_out, Bitboard* magics_out,
                          int* shifts_out, int* offsets_out, std::vector<Bitboard>& data_out) {
    std::mt19937_64 rng(1337);   // gleicher Seed -> identische Magic-Zahlen wie vorher
    for (int square = 0; square < 64; square++) {
        Bitboard mask = relevant_mask(square, dirs);
        masks_out[square] = mask;
        std::vector<Bitboard> table;   // lokal, nur waehrend des Aufbaus
        find_magic(square, mask, dirs, rng, magics_out[square], shifts_out[square], table);
        offsets_out[square] = static_cast<int>(data_out.size());
        data_out.insert(data_out.end(), table.begin(), table.end());
    }
}

void init_magic_bitboards() {
    build_tables(BISHOP_DIRS, BISHOP_MASKS, BISHOP_MAGICS, BISHOP_SHIFTS, BISHOP_OFFSETS, BISHOP_TABLE_DATA);
    build_tables(ROOK_DIRS, ROOK_MASKS, ROOK_MAGICS, ROOK_SHIFTS, ROOK_OFFSETS, ROOK_TABLE_DATA);
}

// Baut die PEXT-Tabellen: fuer jede Teilmenge der Blocker-Maske wird der
// Index direkt ueber _pext_u64() (statt Magic-Multiplikation) berechnet --
// nutzt dieselbe subsets_of_mask()/slow_attacks()-Logik wie die Magic-Tabellen.
static void build_pext_tables(const std::vector<Dir>& dirs, const Bitboard* masks,
                               int* offsets_out, std::vector<Bitboard>& data_out) {
    for (int square = 0; square < 64; square++) {
        Bitboard mask = masks[square];
        std::vector<Bitboard> subsets = subsets_of_mask(mask);
        int size = 1 << popcount(mask);
        std::vector<Bitboard> table(size);
        for (Bitboard occ : subsets) {
#if defined(__x86_64__) || defined(_M_X64)
            int idx = static_cast<int>(pext_helper(occ, mask));
#else
            int idx = 0;
#endif
            table[idx] = slow_attacks(square, occ, dirs);
        }
        offsets_out[square] = static_cast<int>(data_out.size());
        data_out.insert(data_out.end(), table.begin(), table.end());
    }
}

static bool cpu_supports_bmi2() {
#if defined(__x86_64__) || defined(_M_X64)
    return __builtin_cpu_supports("bmi2");
#else
    return false;
#endif
}

void init_pext_bitboards() {
    USE_PEXT = cpu_supports_bmi2();
    if (!USE_PEXT) return;   // keine Tabellen aufbauen, die nie benutzt werden
    build_pext_tables(BISHOP_DIRS, BISHOP_MASKS, BISHOP_PEXT_OFFSETS, BISHOP_PEXT_DATA);
    build_pext_tables(ROOK_DIRS, ROOK_MASKS, ROOK_PEXT_OFFSETS, ROOK_PEXT_DATA);
}
