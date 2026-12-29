#include <atomic>
#include <memory>
#include <thread>
#include "engine.h"
#include "syzygy.h"
#include "moves.h"
#include "attacks.h"
#include "magic.h"
#include "zobrist.h"
#include "weights.h"
#include <vector>
#include <cmath>
#include <chrono>
#include <algorithm>



int PIECE_VALUE[6] = {1, 3, 3, 5, 9, 99};

double VALUE_TABLE_MG[2][6][64];
double VALUE_TABLE_EG[2][6][64];

// Standardwerte der Bewertung (Texel-Tuning, Stand v4). Sie gelten, wenn keine tuned_weights.txt
// im Arbeitsverzeichnis liegt. Reihenfolge: PAWN, KNIGHT, BISHOP, ROOK, QUEEN, KING.
static const int DEFAULT_MAT_MG[6] = {100, 427, 420, 576, 1296, 9900};
static const int DEFAULT_MAT_EG[6] = {87, 358, 381, 658, 1230, 9900};

// Figur-Feld-Tabellen aus Weiss-Sicht, Zeile 0 = 8. Reihe.
static const int DEFAULT_PST_MG[6][8][8] = {
    {   // PAWN
        {    0,    0,    0,    0,    0,    0,    0,    0},
        {  244,  127,  146,  271,  202,   42,  -35,   84},
        {   18,   47,   96,  119,   95,  132,   54,   63},
        {   25,   23,   26,   50,   56,   40,   17,   12},
        {   -6,    5,   26,   48,   52,   37,    9,  -14},
        {    3,    8,   25,    6,   21,   27,   34,   -3},
        {  -20,   -1,   -8,   -7,   -6,   20,   21,  -31},
        {    0,    0,    0,    0,    0,    0,    0,    0},
    },
    {   // KNIGHT
        { -222, -104, -183,  -60,  -63, -186,  186,  -47},
        {  -97,  -32,  -12,   55,   13,   51,   68,  -25},
        { -122,   61,   20,  118,  132,  180,   68,  -17},
        {  -32,   11,   43,   52,   26,   59,   24,   88},
        {   -9,   -8,   27,   18,   36,   46,   58,   27},
        {  -27,   -5,   11,   42,   46,   29,   50,    2},
        {   19,  -16,  -13,   -3,   16,   13,  -10,  -44},
        {  -65,  -37,  -85,   -3,  -10,    2,  -29,  -71},
    },
    {   // BISHOP
        {   -4,  -55, -153,  -99,   68, -127, -214,   -1},
        {  -73,  -28,   46,  -58, -105,   39,    2,  -14},
        {   -6,   50,   -2,   42,   28,   33,   51,   48},
        {  -11,    3,   64,   59,   40,   21,    4,   18},
        {   19,   22,   24,   39,   47,   -8,   54,   35},
        {  -13,   27,   32,   12,    8,   28,   -9,   -2},
        {   12,   14,    7,    8,   18,   10,   36,  -29},
        {  -30,   31,  -18,   -1,   -2,  -22,  -69,  -16},
    },
    {   // ROOK
        {  106,   82,   96,  103,  202,  -16,  200,   71},
        {   54,   38,   70,   89,   64,   57,   80,   95},
        {   52,   14,   38,   68,   88,  124,   96,  102},
        {   25,   -8,   29,   31,   55,   84,   -5,   36},
        {  -41,  -59,  -39,    4,   43,   23,  -44,  -26},
        {  -18,   -3,  -12,    8,   21,   -1,   18,  -30},
        {  -16,  -24,  -16,    7,   31,   14,  -19,  -63},
        {   -1,    2,   22,   32,   53,   46,  -10,  -15},
    },
    {   // QUEEN
        {  -95,  103,   89,   44,  251,  214,  146,  138},
        {  -91,  -97,  -22,  -22,  112,   27,    3,   81},
        {  -54,    0,   -1,   70,   25,   49,   47,   54},
        {  -24,  -75,  -21,  -34,    6,  -40,  -24,    2},
        {  -38,  -51,  -40,  -27,  -19,  -17,  -38,  -27},
        {  -48,  -22,  -34,  -41,  -35,  -26,  -51,  -24},
        {  -11,  -29,   16,  -10,    3,   10,   17,  -60},
        {   20,  -14,   -2,   -4,    5,  -74,  -31,  -56},
    },
    {   // KING
        {  396,  248,  212,  500,   -6,  500,  320,  500},
        { -150, -336,  -64, -118,  102,  437,  479,  114},
        {  294, -172, -219,  -15,  112,  175,  150,  -46},
        { -150,    9, -113,  -43,  -76,  -49,   81, -102},
        { -166,    9, -158,  -89,  -87, -210, -110, -167},
        { -131,  -71, -101, -123, -104,  -92,  -80, -161},
        {  -10,  -24,  -39,  -53,  -57,  -15,    6,  -19},
        {  -24,   83,   47,  -46,   22,  -27,   25,   32},
    },
};
static const int DEFAULT_PST_EG[6][8][8] = {
    {   // PAWN
        {    0,    0,    0,    0,    0,    0,    0,    0},
        {   67,   34,   78,   18,  -10,  112,  156,   38},
        {   74,   91,   65,   45,   26,   36,   72,   90},
        {   81,   86,   61,   58,   56,   90,   96,   79},
        {   62,   83,   40,   66,   46,   61,   71,   70},
        {   47,   66,   48,   59,   55,   53,   53,   62},
        {   52,   70,   53,   74,   84,   59,   56,   54},
        {    0,    0,    0,    0,    0,    0,    0,    0},
    },
    {   // KNIGHT
        {   58,   74,   91,  105,   65,   86,   34,  -67},
        {   48,   65,   36,   55,   46,   30,   23,   11},
        {   85,   37,   51,  -26,    8,  -16,   32,    4},
        {   53,   35,   58,   54,   45,   34,   66,   51},
        {   62,   86,   32,   44,   28,   30,    0,   38},
        {   40,   48,   19,   43,   17,   11,   27,   36},
        {   56,  116,   41,   55,   23,   43,   42,   85},
        {  125,   13,  110,   70,  109,    2,   73,  -63},
    },
    {   // BISHOP
        {   50,   67,   97,   71,   75,   64,   81,   56},
        {   30,   37,   24,  110,   90,    2,   55,   18},
        {   49,   -2,   67,   22,   11,   48,   43,   29},
        {   75,   62,   11,   -1,    6,   39,   38,   43},
        {   63,   23,   35,    5,  -16,   35,   30,   40},
        {   55,   51,   35,   49,   44,   41,   52,   59},
        {   68,   62,   45,   44,   40,   14,   40,   23},
        {   62,   54,   68,   78,   69,   76,   49,    9},
    },
    {   // ROOK
        {   58,   58,   39,   63,   22,   95,   34,   57},
        {   45,   70,   52,   57,   58,   72,   69,   41},
        {   51,   66,   52,   45,   44,   30,   46,   46},
        {   70,   71,   58,   61,   16,   47,   67,   54},
        {   90,   82,   72,   50,   41,   50,   81,   79},
        {   84,   79,   86,   86,   55,   70,   32,   90},
        {   95,   86,   95,   87,   71,   65,   64,   84},
        {   80,   63,   60,   55,   36,   56,   71,   69},
    },
    {   // QUEEN
        {  299,  128,   67,  199,    6,   61,   83,    8},
        {  242,  252,  132,  212,   37,  221,  203,  108},
        {  187,  141,  180,   89,  189,  185,  245,  221},
        {  122,  237,  120,  189,  141,  169,  294,  243},
        {  108,  150,  212,  150,  177,  178,  205,  222},
        {  255,  107,  155,  174,  167,  199,  237,  141},
        {  129,  132,   49,  107,  101,   65,   -5,  178},
        {   66,   59,  100,   73,   23,  143,   62,  161},
    },
    {   // KING
        { -207,   34,   10,   82,  235,   42,  179, -250},
        {   62,  161,   98,  143,  144,   70,   27,   18},
        {   24,  132,  109,   24,   55,   56,   46,  112},
        {   60,   50,   55,   42,   23,   42,   21,   41},
        {   56,   14,   45,   29,   40,   51,   50,   34},
        {    2,   17,    8,   31,   27,   23,   12,   32},
        {   -7,  -10,   -5,   -3,    8,  -20,  -32,  -32},
        {  -61, -114,  -55,  -50,  -51,  -46,  -71, -100},
    },
};

int PHASE_WEIGHT[6] = {0, 1, 1, 2, 4, 0};

// Einstellbare Bewertungs-Parameter fuer Material und Figur-Feld-Tabellen (Centipawn, ganze Zahlen).
// Die Tabellen sind aus Weiss-Sicht angegeben, Zeile 0 = 8. Reihe (so wie die Standardtabellen
// oben); Schwarz bekommt dieselben Werte vertikal gespiegelt (siehe rebuild_value_tables).
// Mittelspiel und Endspiel haben je eigene Werte (Standard: Springer/Laeufer/Turm/Dame in
// beiden Phasen gleich). Der Tuner und tuned_weights.txt koennen sie veraendern.
// WICHTIG: PIECE_VALUE (1/3/3/5/9) bleibt davon getrennt -- das ist der grobe Wert fuer SEE,
// Pruning und Zugsortierung in der Suche, nicht der Bewertungswert.
int EVAL_MAT_MG[6], EVAL_MAT_EG[6];
int EVAL_PST_MG[6][8][8], EVAL_PST_EG[6][8][8];

// Mobilitaet aus dem Tuning, ein Wert je Anzahl erreichbarer Felder.
static const int DEFAULT_MOB_MG[4][MOB_MAX] = {
    {6, 18, 22, 30, 35, 33, 34, 41, 42},   // KNIGHT
    {27, 39, 50, 55, 60, 65, 71, 68, 67, 70, 81, 78, 69, 81},   // BISHOP
    {-5, 3, 8, 13, 15, 24, 30, 35, 37, 42, 41, 45, 42, 65, 88},   // ROOK
    {17, 15, 9, 21, 19, 23, 28, 34, 28, 35, 44, 52, 38, 42, 48, 53, 60, 49, 66, 53, 61, 61, 61, 61, 61, 61, 61, 61},   // QUEEN
};
static const int DEFAULT_MOB_EG[4][MOB_MAX] = {
    {-109, 60, 39, 56, 78, 111, 114, 124, 113},   // KNIGHT
    {-33, 30, 56, 71, 95, 117, 121, 137, 149, 147, 152, 150, 167, 127},   // BISHOP
    {38, 90, 116, 133, 153, 162, 155, 159, 173, 177, 184, 188, 191, 188, 177},   // ROOK
    {30, 237, 196, 96, 111, 157, 146, 183, 224, 271, 254, 267, 323, 349, 365, 350, 345, 382, 365, 391, 371, 326, 344, 263, 251, 76, 176, 155},   // QUEEN
};

int EVAL_MOB_MG[4][MOB_MAX], EVAL_MOB_EG[4][MOB_MAX];

static bool init_eval_defaults() {
    for (int p = 0; p < 4; p++)
        for (int n = 0; n < MOB_COUNT[p]; n++) {
            EVAL_MOB_MG[p][n] = DEFAULT_MOB_MG[p][n];
            EVAL_MOB_EG[p][n] = DEFAULT_MOB_EG[p][n];
        }
    for (int pt = 0; pt < 6; pt++) {
        EVAL_MAT_MG[pt] = DEFAULT_MAT_MG[pt];
        EVAL_MAT_EG[pt] = DEFAULT_MAT_EG[pt];
        for (int r = 0; r < 8; r++)
            for (int f = 0; f < 8; f++) {
                EVAL_PST_MG[pt][r][f] = DEFAULT_PST_MG[pt][r][f];
                EVAL_PST_EG[pt][r][f] = DEFAULT_PST_EG[pt][r][f];
            }
    }
    return true;
}
// Laeuft vor main() (statische Initialisierung), also VOR init_weights()/dem Laden von tuned_weights.txt.
static const bool g_eval_defaults_set = init_eval_defaults();

// Baut VALUE_TABLE_MG/EG aus Material + Tabellen. Rechenweg wie frueher (val + pst/100.0), damit die
// Standardwerte bitgleich zu den Werten aus der Datei sind. Weiss negativ, Schwarz positiv (Eval ist aus Schwarz-Sicht).
void rebuild_value_tables() {
    for (int pt = 0; pt < 6; pt++) {
        for (int s = 0; s < 64; s++) {
            int rank = s / 8, file = s % 8;
            VALUE_TABLE_MG[WHITE][pt][s] = -(EVAL_MAT_MG[pt] / 100.0 + EVAL_PST_MG[pt][7 - rank][file] / 100.0);
            VALUE_TABLE_MG[BLACK][pt][s] =  (EVAL_MAT_MG[pt] / 100.0 + EVAL_PST_MG[pt][rank][file]     / 100.0);
            VALUE_TABLE_EG[WHITE][pt][s] = -(EVAL_MAT_EG[pt] / 100.0 + EVAL_PST_EG[pt][7 - rank][file] / 100.0);
            VALUE_TABLE_EG[BLACK][pt][s] =  (EVAL_MAT_EG[pt] / 100.0 + EVAL_PST_EG[pt][rank][file]     / 100.0);
        }
    }
}

static double THREAT_MINOR_TAB[25][7];
static double THREAT_ROOK_TAB[25][7];
static double HANGING_TAB[25];

// Baut die Bedrohungs-/Hanging-Tabellen aus W_TABLE. Vorher standen diese 10 Werte
// als feste Zahlen hier im Code (die Eintraege in weights.cpp wurden nie gelesen) --
// dadurch waren sie weder tunbar noch ueber tuned_weights.txt aenderbar. Die
// Standardwerte sind identisch, das Verhalten ohne tuned_weights.txt bleibt bitgleich.
static void init_threat_tables() {
    for (int phase = 0; phase <= 24; phase++) {
        const int minor_ids[7] = {-1, THREAT_BY_MINOR_1, THREAT_BY_MINOR_2, THREAT_BY_MINOR_3,
                                  THREAT_BY_MINOR_4, THREAT_BY_MINOR_5, -1};
        const int rook_ids[7]  = {-1, THREAT_BY_ROOK_1, THREAT_BY_ROOK_2, THREAT_BY_ROOK_3, -1,
                                  THREAT_BY_ROOK_5, -1};
        for (int i = 0; i < 7; i++) {
            THREAT_MINOR_TAB[phase][i] = (minor_ids[i] < 0) ? 0.0 : W_TABLE[minor_ids[i]][phase];
            THREAT_ROOK_TAB[phase][i]  = (rook_ids[i]  < 0) ? 0.0 : W_TABLE[rook_ids[i]][phase];
        }
        HANGING_TAB[phase] = W_TABLE[HANGING][phase];
    }
}

void init_eval_tables() {
    init_threat_tables();
    rebuild_value_tables();
}

void compute_material_and_phase(const Board& board, double& mg_out, double& eg_out, int& phase_out) {
    double mg = 0.0, eg = 0.0;
    int phase = 0;
    for (int color = 0; color < 2; color++) {
        for (int pt = 0; pt < 6; pt++) {
            Bitboard bb = board.bitboards[color][pt];
            while (bb) {
                int s = lsb_index(bb);
                bb &= bb - 1;
                mg += VALUE_TABLE_MG[color][pt][s];
                eg += VALUE_TABLE_EG[color][pt][s];
                phase += PHASE_WEIGHT[pt];
            }
        }
    }
    mg_out = mg;
    eg_out = eg;
    phase_out = phase;
}

// Index in die Bedrohungs-Tabellen fuer die angegriffene Figur auf t: 1..5 = Bauer..Dame, 0 = Koenig.
// Nur fuer Felder mit einer gegnerischen Figur aufrufen.
static int piece_type_idx(const Board& board, int t) {
    static constexpr int INDEX[7] = {1, 2, 3, 4, 5, 0, 0};
    return INDEX[board.piece_at_sq[t]];
}


double bewerte_material(const Board& board) {
    double mg = board.mg_score, eg = board.eg_score;
    int phase = board.phase;
    if (phase > 24) phase = 24;
    if (phase < 0) phase = 0;

    double total_material = (mg * phase + eg * (24 - phase)) / 24.0;

    double non_pawn_material =
        popcount(board.bitboards[WHITE][KNIGHT] | board.bitboards[BLACK][KNIGHT]) * 3.0 +
        popcount(board.bitboards[WHITE][BISHOP] | board.bitboards[BLACK][BISHOP]) * 3.0 +
        popcount(board.bitboards[WHITE][ROOK]   | board.bitboards[BLACK][ROOK])   * 5.0 +
        popcount(board.bitboards[WHITE][QUEEN]  | board.bitboards[BLACK][QUEEN])  * 9.0;

    if (std::fabs(total_material) > 14.0 + non_pawn_material / 64.0) {
        return total_material;
    }

    double material = 0.0;

    double passed_rank_sq     = w(PASSED_RANK_SQ, phase);
    double passed_unstoppable = w(PASSED_UNSTOPPABLE, phase);
    double bishop_pair        = w(BISHOP_PAIR, phase);
    double doubled_pawn       = w(DOUBLED_PAWN, phase);
    double isolated_pawn      = w(ISOLATED_PAWN, phase);
    double undeveloped_minor  = w(UNDEVELOPED_MINOR, phase);
    double king_shield_full   = w(KING_SHIELD_FULL_PT, phase);
    double king_shield_half   = w(KING_SHIELD_HALF_PT, phase);
    double king_shield_weight = w(KING_SHIELD_WEIGHT, phase);
    double king_center_file   = w(KING_CENTER_FILE, phase);
    double king_file_open     = w(KING_FILE_OPEN, phase);
    double king_file_semi_open = w(KING_FILE_SEMI_OPEN, phase);
    double king_zone_major    = w(KING_ZONE_MAJOR_ATTACK, phase);
    double rook_open_file     = w(ROOK_OPEN_FILE, phase);
    double rook_semi_open_file = w(ROOK_SEMI_OPEN_FILE, phase);
    double rook_on_7th        = w(ROOK_ON_7TH, phase);

    Bitboard white_pawn_bb = board.bitboards[WHITE][PAWN];
    Bitboard black_pawn_bb = board.bitboards[BLACK][PAWN];
    Bitboard white_king_bb = board.bitboards[WHITE][KING];
    Bitboard black_king_bb = board.bitboards[BLACK][KING];
    int white_king_pos = white_king_bb ? lsb_index(white_king_bb) : sq(4, 0);
    int black_king_pos = black_king_bb ? lsb_index(black_king_bb) : sq(4, 7);
    int wk_rank = white_king_pos >> 3, wk_file = white_king_pos & 7;
    int bk_rank = black_king_pos >> 3, bk_file = black_king_pos & 7;

    Bitboard occ   = board.all_occupancy;
    Bitboard w_occ = board.occupancy[WHITE];
    Bitboard b_occ = board.occupancy[BLACK];

    // Laeufer/Turm/Dame-Angriffe pro Feld EINMAL berechnen und cachen.
    // Vorher wurde get_bishop_attacks(s, occ) fuer denselben Laeufer bis zu
    // 4x aufgerufen (Mobilitaet, Outpost-Erreichbarkeit, Bedrohungs-Scan,
    // Angriffs-Aggregation fuer "Hanging"), Tuerme bis zu 3x, Damen 2x --
    // jedes Mal derselbe Magic-Bitboard-Speicherzugriff mit exakt demselben
    // Ergebnis, weil sich occ innerhalb von bewerte_material() nie aendert.
    // Da ein Feld nie gleichzeitig einen weissen UND schwarzen Stein traegt,
    // reicht je EIN 64er-Array fuer beide Farben. Ungenutzte Eintraege
    // bleiben uninitialisiert -- das ist unproblematisch, weil jede Lesestelle
    // vorher ueber die passende Bitboard-Mitgliedschaft prueft, ob auf diesem
    // Feld ueberhaupt die betreffende Figur steht.
    Bitboard bishop_atk_by_sq[64];
    Bitboard rook_atk_by_sq[64];
    Bitboard queen_atk_by_sq[64];
    { Bitboard bb = board.bitboards[WHITE][BISHOP] | board.bitboards[BLACK][BISHOP];
      while (bb) { int s = lsb_index(bb); bb &= bb - 1; bishop_atk_by_sq[s] = get_bishop_attacks(s, occ); } }
    { Bitboard bb = board.bitboards[WHITE][ROOK] | board.bitboards[BLACK][ROOK];
      while (bb) { int s = lsb_index(bb); bb &= bb - 1; rook_atk_by_sq[s] = get_rook_attacks(s, occ); } }
    { Bitboard bb = board.bitboards[WHITE][QUEEN] | board.bitboards[BLACK][QUEEN];
      while (bb) { int s = lsb_index(bb); bb &= bb - 1; queen_atk_by_sq[s] = get_queen_attacks(s, occ); } }

    int white_pawns_per_col[8], black_pawns_per_col[8];
    for (int f = 0; f < 8; f++) {
        white_pawns_per_col[f] = popcount(white_pawn_bb & FILE_MASKS[f]);
        black_pawns_per_col[f] = popcount(black_pawn_bb & FILE_MASKS[f]);
    }

    Bitboard white_pawn_atk = 0, black_pawn_atk = 0;
    {
        Bitboard bb = white_pawn_bb;
        while (bb) { int s = lsb_index(bb); bb &= bb - 1; white_pawn_atk |= PAWN_ATTACKS[WHITE][s]; }
        bb = black_pawn_bb;
        while (bb) { int s = lsb_index(bb); bb &= bb - 1; black_pawn_atk |= PAWN_ATTACKS[BLACK][s]; }
    }
    Bitboard white_safe_pawn_atk = white_pawn_atk & ~black_pawn_atk;
    Bitboard black_safe_pawn_atk = black_pawn_atk & ~white_pawn_atk;

    int piece_count = popcount(occ);

    { // Freibauern Weiss
        Bitboard bb = white_pawn_bb;
        while (bb) {
            int s = lsb_index(bb); bb &= bb - 1;
            if ((PASSED_PAWN_MASK_WHITE[s] & black_pawn_bb) == 0) {
                int rank = s >> 3, file = s & 7;
                material -= (rank * rank) * passed_rank_sq;
                int lim = (7 - rank) + (board.side_to_move == BLACK ? 0 : 1);
                if (std::max(std::abs(bk_rank - 7), std::abs(bk_file - file)) > lim) {
                    material -= passed_unstoppable;
                }
            }
        }
    }
    { // Freibauern Schwarz
        Bitboard bb = black_pawn_bb;
        while (bb) {
            int s = lsb_index(bb); bb &= bb - 1;
            if ((PASSED_PAWN_MASK_BLACK[s] & white_pawn_bb) == 0) {
                int rank = s >> 3, file = s & 7;
                material += ((7 - rank) * (7 - rank)) * passed_rank_sq;
                int lim = rank + (board.side_to_move == WHITE ? 0 : 1);
                if (std::max(std::abs(wk_rank - 0), std::abs(wk_file - file)) > lim) {
                    material += passed_unstoppable;
                }
            }
        }
    }

    if (popcount(board.bitboards[WHITE][BISHOP]) >= 2) material -= bishop_pair;
    if (popcount(board.bitboards[BLACK][BISHOP]) >= 2) material += bishop_pair;

    for (int file = 0; file < 8; file++) {
        int wpc = white_pawns_per_col[file], bpc = black_pawns_per_col[file];
        if (wpc >= 2) material += doubled_pawn * (wpc - 1);
        if (bpc >= 2) material -= doubled_pawn * (bpc - 1);
        if (wpc > 0) {
            int left  = file > 0 ? white_pawns_per_col[file - 1] : 0;
            int right = file < 7 ? white_pawns_per_col[file + 1] : 0;
            if (left == 0 && right == 0) material += isolated_pawn * wpc;
        }
        if (bpc > 0) {
            int left  = file > 0 ? black_pawns_per_col[file - 1] : 0;
            int right = file < 7 ? black_pawns_per_col[file + 1] : 0;
            if (left == 0 && right == 0) material -= isolated_pawn * bpc;
        }
    }

    if (piece_count > 6) {
        if ((board.bitboards[WHITE][KNIGHT] >> sq(1, 0)) & 1) material += undeveloped_minor;
        if ((board.bitboards[WHITE][KNIGHT] >> sq(6, 0)) & 1) material += undeveloped_minor;
        if ((board.bitboards[WHITE][BISHOP] >> sq(2, 0)) & 1) material += undeveloped_minor;
        if ((board.bitboards[WHITE][BISHOP] >> sq(5, 0)) & 1) material += undeveloped_minor;
        if ((board.bitboards[BLACK][KNIGHT] >> sq(1, 7)) & 1) material -= undeveloped_minor;
        if ((board.bitboards[BLACK][KNIGHT] >> sq(6, 7)) & 1) material -= undeveloped_minor;
        if ((board.bitboards[BLACK][BISHOP] >> sq(2, 7)) & 1) material -= undeveloped_minor;
        if ((board.bitboards[BLACK][BISHOP] >> sq(5, 7)) & 1) material -= undeveloped_minor;

        double white_king_safety = 0.0, black_king_safety = 0.0;
        for (int dc = -1; dc <= 1; dc++) {
            int c = wk_file + dc;
            if (0 <= c && c <= 7) {
                if (wk_rank + 1 <= 7 && (white_pawn_bb >> sq(c, wk_rank + 1)) & 1) white_king_safety += king_shield_full;
                else if (wk_rank + 2 <= 7 && (white_pawn_bb >> sq(c, wk_rank + 2)) & 1) white_king_safety += king_shield_half;
            }
            c = bk_file + dc;
            if (0 <= c && c <= 7) {
                if (bk_rank - 1 >= 0 && (black_pawn_bb >> sq(c, bk_rank - 1)) & 1) black_king_safety += king_shield_full;
                else if (bk_rank - 2 >= 0 && (black_pawn_bb >> sq(c, bk_rank - 2)) & 1) black_king_safety += king_shield_half;
            }
        }
        material -= white_king_safety * king_shield_weight;
        material += black_king_safety * king_shield_weight;

        if (3 <= wk_file && wk_file <= 4) material += king_center_file;
        if (3 <= bk_file && bk_file <= 4) material -= king_center_file;

        for (int dc = -1; dc <= 1; dc++) {
            int c = wk_file + dc;
            if (0 <= c && c <= 7) {
                if (white_pawns_per_col[c] == 0) material += (black_pawns_per_col[c] == 0) ? king_file_open : king_file_semi_open;
            }
            c = bk_file + dc;
            if (0 <= c && c <= 7) {
                if (black_pawns_per_col[c] == 0) material -= (white_pawns_per_col[c] == 0) ? king_file_open : king_file_semi_open;
            }
        }

        Bitboard straight_enemy_b = board.bitboards[BLACK][ROOK]  | board.bitboards[BLACK][QUEEN];
        Bitboard diag_enemy_b     = board.bitboards[BLACK][BISHOP] | board.bitboards[BLACK][QUEEN];
        Bitboard straight_enemy_w = board.bitboards[WHITE][ROOK]  | board.bitboards[WHITE][QUEEN];
        Bitboard diag_enemy_w     = board.bitboards[WHITE][BISHOP] | board.bitboards[WHITE][QUEEN];

        int black_major_attackers = (get_rook_attacks(white_king_pos, occ) & straight_enemy_b) ? 1 : 0;
        black_major_attackers += (get_bishop_attacks(white_king_pos, occ) & diag_enemy_b) ? 1 : 0;
        int white_major_attackers = (get_rook_attacks(black_king_pos, occ) & straight_enemy_w) ? 1 : 0;
        white_major_attackers += (get_bishop_attacks(black_king_pos, occ) & diag_enemy_w) ? 1 : 0;

        material += black_major_attackers * king_zone_major;
        material -= white_major_attackers * king_zone_major;
    }

    // Mobilitaet: Summen aus Weiss-Sicht (Weiss addiert, Schwarz zieht ab), getrennt nach Spielphase.
    int mob_mg = 0, mob_eg = 0;
    auto add_mobility = [&](int piece, Bitboard squares, int sign) {
        const int n = popcount(squares);
        mob_mg += sign * EVAL_MOB_MG[piece][n];
        mob_eg += sign * EVAL_MOB_EG[piece][n];
    };

    { Bitboard bb = board.bitboards[WHITE][ROOK];
      while (bb) { int s = lsb_index(bb); bb &= bb - 1; int f = s & 7;
          Bitboard atk = rook_atk_by_sq[s];
          add_mobility(2, atk & ~w_occ, 1);
          if (white_pawns_per_col[f] == 0) material -= (black_pawns_per_col[f] == 0) ? rook_open_file : rook_semi_open_file;
          if ((s >> 3) == 6) material -= rook_on_7th;
      } }
    { Bitboard bb = board.bitboards[BLACK][ROOK];
      while (bb) { int s = lsb_index(bb); bb &= bb - 1; int f = s & 7;
          Bitboard atk = rook_atk_by_sq[s];
          add_mobility(2, atk & ~b_occ, -1);
          if (black_pawns_per_col[f] == 0) material += (white_pawns_per_col[f] == 0) ? rook_open_file : rook_semi_open_file;
          if ((s >> 3) == 1) material += rook_on_7th;
      } }
    { Bitboard bb = board.bitboards[WHITE][KNIGHT];
      while (bb) { int s = lsb_index(bb); bb &= bb - 1; add_mobility(0, KNIGHT_ATTACKS[s] & ~w_occ, 1); } }
    { Bitboard bb = board.bitboards[BLACK][KNIGHT];
      while (bb) { int s = lsb_index(bb); bb &= bb - 1; add_mobility(0, KNIGHT_ATTACKS[s] & ~b_occ, -1); } }
    { Bitboard bb = board.bitboards[WHITE][BISHOP];
      while (bb) { int s = lsb_index(bb); bb &= bb - 1; add_mobility(1, bishop_atk_by_sq[s] & ~w_occ, 1); } }
    { Bitboard bb = board.bitboards[BLACK][BISHOP];
      while (bb) { int s = lsb_index(bb); bb &= bb - 1; add_mobility(1, bishop_atk_by_sq[s] & ~b_occ, -1); } }
    { Bitboard bb = board.bitboards[WHITE][QUEEN];
      while (bb) { int s = lsb_index(bb); bb &= bb - 1; add_mobility(3, queen_atk_by_sq[s] & ~w_occ, 1); } }
    { Bitboard bb = board.bitboards[BLACK][QUEEN];
      while (bb) { int s = lsb_index(bb); bb &= bb - 1; add_mobility(3, queen_atk_by_sq[s] & ~b_occ, -1); } }

    material -= (mob_mg * phase + mob_eg * (24 - phase)) / 2400.0;   // Bewertung ist aus Schwarz-Sicht

    double OUTPOST_BONUS_KNIGHT = w(OUTPOST_KNIGHT, phase);
    double REACHABLE_OUTPOST_KNIGHT_V = w(REACHABLE_OUTPOST_KNIGHT, phase);
    double REACHABLE_OUTPOST_BISHOP_V = w(REACHABLE_OUTPOST_BISHOP, phase);

    Bitboard white_outpost_squares = 0;
    { Bitboard bb = white_pawn_bb;
      while (bb) { int s = lsb_index(bb); bb &= bb - 1; int f = s & 7, r = s >> 3;
          if (f > 0 && r < 7) white_outpost_squares |= (1ULL << ((r + 1) * 8 + f - 1));
          if (f < 7 && r < 7) white_outpost_squares |= (1ULL << ((r + 1) * 8 + f + 1));
      } }
    white_outpost_squares &= ~black_pawn_atk;

    Bitboard black_outpost_squares = 0;
    { Bitboard bb = black_pawn_bb;
      while (bb) { int s = lsb_index(bb); bb &= bb - 1; int f = s & 7, r = s >> 3;
          if (f > 0 && r > 0) black_outpost_squares |= (1ULL << ((r - 1) * 8 + f - 1));
          if (f < 7 && r > 0) black_outpost_squares |= (1ULL << ((r - 1) * 8 + f + 1));
      } }
    black_outpost_squares &= ~white_pawn_atk;

    { Bitboard bb = board.bitboards[WHITE][KNIGHT];
      while (bb) { int s = lsb_index(bb); bb &= bb - 1;
          if ((white_outpost_squares >> s) & 1) material -= OUTPOST_BONUS_KNIGHT;
          else if (KNIGHT_ATTACKS[s] & white_outpost_squares) material -= REACHABLE_OUTPOST_KNIGHT_V;
      } }
    { Bitboard bb = board.bitboards[WHITE][BISHOP];
      while (bb) { int s = lsb_index(bb); bb &= bb - 1;
          if (!((white_outpost_squares >> s) & 1) && (bishop_atk_by_sq[s] & white_outpost_squares))
              material -= REACHABLE_OUTPOST_BISHOP_V;
      } }
    { Bitboard bb = board.bitboards[BLACK][KNIGHT];
      while (bb) { int s = lsb_index(bb); bb &= bb - 1;
          if ((black_outpost_squares >> s) & 1) material += OUTPOST_BONUS_KNIGHT;
          else if (KNIGHT_ATTACKS[s] & black_outpost_squares) material += REACHABLE_OUTPOST_KNIGHT_V;
      } }
    { Bitboard bb = board.bitboards[BLACK][BISHOP];
      while (bb) { int s = lsb_index(bb); bb &= bb - 1;
          if (!((black_outpost_squares >> s) & 1) && (bishop_atk_by_sq[s] & black_outpost_squares))
              material += REACHABLE_OUTPOST_BISHOP_V;
      } }

    // Bedrohungs-Tabellen pro Phase: vorher wurden hier bei JEDER Bewertung 12
    // Interpolationen (je 2 Mult. + 1 Division) neu berechnet; jetzt einmal in
    // init_eval_tables() vorberechnet (gleiche Formel -> bitgleiche Werte).
    const double* THREAT_BY_MINOR = THREAT_MINOR_TAB[phase];
    const double* THREAT_BY_ROOK  = THREAT_ROOK_TAB[phase];
    double HANGING_V              = HANGING_TAB[phase];

    Bitboard white_minor_t = board.bitboards[WHITE][KNIGHT] | board.bitboards[WHITE][BISHOP];
    Bitboard black_minor_t = board.bitboards[BLACK][KNIGHT] | board.bitboards[BLACK][BISHOP];
    Bitboard white_rook_t  = board.bitboards[WHITE][ROOK];
    Bitboard black_rook_t  = board.bitboards[BLACK][ROOK];

    Bitboard black_piece_types[5] = {board.bitboards[BLACK][PAWN], board.bitboards[BLACK][KNIGHT],
                                      board.bitboards[BLACK][BISHOP], board.bitboards[BLACK][ROOK],
                                      board.bitboards[BLACK][QUEEN]};
    Bitboard white_piece_types[5] = {board.bitboards[WHITE][PAWN], board.bitboards[WHITE][KNIGHT],
                                      board.bitboards[WHITE][BISHOP], board.bitboards[WHITE][ROOK],
                                      board.bitboards[WHITE][QUEEN]};

    { Bitboard bb = white_pawn_atk & b_occ & ~black_safe_pawn_atk;
      while (bb) { int t = lsb_index(bb); bb &= bb - 1; material -= THREAT_BY_MINOR[piece_type_idx(board, t)]; } }
    { Bitboard bb = black_pawn_atk & w_occ & ~white_safe_pawn_atk;
      while (bb) { int t = lsb_index(bb); bb &= bb - 1; material += THREAT_BY_MINOR[piece_type_idx(board, t)]; } }

    { Bitboard bb = white_minor_t;
      while (bb) { int s = lsb_index(bb); bb &= bb - 1;
          Bitboard atk = ((board.bitboards[WHITE][KNIGHT] >> s) & 1) ? KNIGHT_ATTACKS[s] : bishop_atk_by_sq[s];
          Bitboard targets = atk & b_occ & ~black_safe_pawn_atk;
          while (targets) { int t = lsb_index(targets); targets &= targets - 1; material -= THREAT_BY_MINOR[piece_type_idx(board, t)]; }
      } }
    { Bitboard bb = black_minor_t;
      while (bb) { int s = lsb_index(bb); bb &= bb - 1;
          Bitboard atk = ((board.bitboards[BLACK][KNIGHT] >> s) & 1) ? KNIGHT_ATTACKS[s] : bishop_atk_by_sq[s];
          Bitboard targets = atk & w_occ & ~white_safe_pawn_atk;
          while (targets) { int t = lsb_index(targets); targets &= targets - 1; material += THREAT_BY_MINOR[piece_type_idx(board, t)]; }
      } }

    { Bitboard bb = white_rook_t;
      while (bb) { int s = lsb_index(bb); bb &= bb - 1;
          Bitboard targets = rook_atk_by_sq[s] & b_occ & ~black_safe_pawn_atk;
          while (targets) { int t = lsb_index(targets); targets &= targets - 1; material -= THREAT_BY_ROOK[piece_type_idx(board, t)]; }
      } }
    { Bitboard bb = black_rook_t;
      while (bb) { int s = lsb_index(bb); bb &= bb - 1;
          Bitboard targets = rook_atk_by_sq[s] & w_occ & ~white_safe_pawn_atk;
          while (targets) { int t = lsb_index(targets); targets &= targets - 1; material += THREAT_BY_ROOK[piece_type_idx(board, t)]; }
      } }

    Bitboard white_atk_all = 0;
    { Bitboard tmp = white_minor_t | white_rook_t | board.bitboards[WHITE][QUEEN];
      while (tmp) { int a = lsb_index(tmp); tmp &= tmp - 1;
          if ((board.bitboards[WHITE][KNIGHT] >> a) & 1) white_atk_all |= KNIGHT_ATTACKS[a];
          else if ((board.bitboards[WHITE][BISHOP] >> a) & 1) white_atk_all |= bishop_atk_by_sq[a];
          else if ((board.bitboards[WHITE][ROOK] >> a) & 1) white_atk_all |= rook_atk_by_sq[a];
          else white_atk_all |= queen_atk_by_sq[a];
      } }
    Bitboard black_atk_all = 0;
    { Bitboard tmp = black_minor_t | black_rook_t | board.bitboards[BLACK][QUEEN];
      while (tmp) { int a = lsb_index(tmp); tmp &= tmp - 1;
          if ((board.bitboards[BLACK][KNIGHT] >> a) & 1) black_atk_all |= KNIGHT_ATTACKS[a];
          else if ((board.bitboards[BLACK][BISHOP] >> a) & 1) black_atk_all |= bishop_atk_by_sq[a];
          else if ((board.bitboards[BLACK][ROOK] >> a) & 1) black_atk_all |= rook_atk_by_sq[a];
          else black_atk_all |= queen_atk_by_sq[a];
      } }

    Bitboard white_king_atk = KING_ATTACKS[white_king_pos];
    Bitboard black_king_atk = KING_ATTACKS[black_king_pos];

    Bitboard white_defended = white_pawn_atk | white_atk_all | white_king_atk;
    Bitboard black_defended = black_pawn_atk | black_atk_all | black_king_atk;

    material += popcount(w_occ & ~white_defended & black_atk_all) * HANGING_V;
    material -= popcount(b_occ & ~black_defended & white_atk_all) * HANGING_V;

    double tempo_v = w(TEMPO, phase);
    if (board.side_to_move == WHITE) material -= tempo_v;
    else material += tempo_v;

    return total_material + material;
}

// ============================================================================
// Teil 2: Suche -- TT, SEE, Move-Ordering, Negamax, Quiescence, Iterative Deepening (vormals search.cpp)
// ============================================================================


int64_t NODE_COUNT = 0;

// ---------------------------------------------------------------------------
// Transposition Table -- entspricht TT_HASH/TT_DEPTH/TT_SCORE/TT_BOUND/TT_GEN/TT_MOVE
// ---------------------------------------------------------------------------
// Die TT liegt jetzt auf dem Heap (std::vector) statt als statisches Array.
// Vorher: TTEntry hat Default-Werte (depth=-1, move=NO_MOVE), deshalb konnte der
// Compiler das 96-MB-Array nicht in .bss (Nullen, kostenlos) ablegen, sondern hat
// es als Initialwerte in die .exe geschrieben (Datei ~100 MB gross, jeder Start
// liest sie von der Platte). Die Groesse ist ausserdem jetzt ueber die UCI-Option
// "Hash" einstellbar (immer eine Zweierpotenz an Eintraegen, damit die schnelle
// Maskierung mit TT_MASK statt einer Modulo-Division moeglich bleibt).
static uint64_t TT_MASK = 0;

// Ein Eintrag gepackt in EIN struct statt sechs getrennter Arrays -- alle
// Felder eines Zugriffs liegen damit garantiert auf derselben Cache-Line,
// statt ueber (mindestens) zwei verschiedene Arrays verstreut zu sein.
// double TT_SCORE -> float: Score-Genauigkeit auf 4 Byte reduziert, fuer
// TT-Zwecke (Cutoff-Entscheidung) ausreichend, halbiert aber die Feldgroesse.
struct TTEntry {
    uint64_t hash = 0;
    float    score = 0.0f;
    int16_t  depth = -1;
    int8_t   bound = 0;
    int8_t   gen = 0;
    uint32_t move = NO_MOVE;
};
static_assert(sizeof(TTEntry) <= 24, "TTEntry sollte kompakt bleiben");

static std::vector<TTEntry> TT;
static int TT_GENERATION = 0;

static int tt_probe(uint64_t zobrist_hash) {
    uint64_t idx = zobrist_hash & TT_MASK;
    if (TT[idx].depth != -1 && TT[idx].hash == zobrist_hash) return static_cast<int>(idx);
    return -1;
}

static void tt_store(uint64_t zobrist_hash, int depth, double score, int bound, int generation, uint32_t best_move) {
    uint64_t idx = zobrist_hash & TT_MASK;
    TTEntry& e = TT[idx];
    if (e.depth == -1 || e.gen != generation || depth >= e.depth) {
        e.hash = zobrist_hash;
        e.score = static_cast<float>(score);
        e.depth = static_cast<int16_t>(depth);
        e.bound = static_cast<int8_t>(bound);
        e.gen = static_cast<int8_t>(generation);
        e.move = best_move;   // NO_MOVE, falls keiner
    }
}

static void tt_clear() {
    for (TTEntry& e : TT) e.depth = -1;
}

// Setzt die TT-Groesse auf die groesste Zweierpotenz an Eintraegen, die in "mb"
// Megabyte passt (mindestens 2^16 Eintraege). Wird beim Start und bei
// "setoption name Hash" aufgerufen; leert die Tabelle dabei komplett.
void set_hash_size_mb(int mb) {
    if (mb < 1) mb = 1;
    uint64_t max_entries = static_cast<uint64_t>(mb) * 1024ULL * 1024ULL / sizeof(TTEntry);
    uint64_t entries = 1ULL << 16;
    while (entries * 2 <= max_entries) entries *= 2;
    std::vector<TTEntry>().swap(TT);     // alten Speicher erst freigeben, dann neu belegen
    TT.assign(static_cast<size_t>(entries), TTEntry{});
    TT_MASK = entries - 1;
}


// ---------------------------------------------------------------------------
// Killer / History / Continuation-History / Capture-History / Correction-History
// ---------------------------------------------------------------------------
static constexpr double MATE_VALUE = 100000.0;
static constexpr double MATE_THRESHOLD = MATE_VALUE - 1000.0;
static constexpr int HISTORY_MAX = 500000;
// Bewertungen sind in Bauerneinheiten (1.0 = 100 cp). Ein Nullfenster ist deshalb 0.01 breit, nicht 1.
static constexpr double NULL_WINDOW = 0.01;

// History mit "Gravitation": je naeher ein Eintrag an der Grenze ist, desto weniger bewegt ihn ein weiterer
// Bonus in dieselbe Richtung. So bleibt er in +-HISTORY_LIMIT und vergisst alte Ergebnisse von selbst.
static constexpr int HISTORY_LIMIT = 16384;
static inline void history_update(int& h, int bonus) { h += bonus - h * std::abs(bonus) / HISTORY_LIMIT; }
static inline int history_bonus(int depth) { return std::min(170 * depth - 100, 1600); }
static constexpr double DELTA_MARGIN = 2.0;   // in Bauerneinheiten

static const int MVV_LVA_VALUE[6] = {1, 3, 3, 5, 9, 0};   // PAWN..KING
static int LMR_TABLE[64][64];

bool is_insufficient_material(const Board& b) {
    if (b.bitboards[WHITE][PAWN] | b.bitboards[BLACK][PAWN] | b.bitboards[WHITE][ROOK] |
        b.bitboards[BLACK][ROOK] | b.bitboards[WHITE][QUEEN] | b.bitboards[BLACK][QUEEN]) return false;
    Bitboard knights = b.bitboards[WHITE][KNIGHT] | b.bitboards[BLACK][KNIGHT];
    Bitboard bishops = b.bitboards[WHITE][BISHOP] | b.bitboards[BLACK][BISHOP];
    if (popcount(knights) + popcount(bishops) <= 1) return true;
    if (knights) return false;
    constexpr Bitboard DARK_SQUARES = 0xAA55AA55AA55AA55ULL;   // a1 ist dunkel
    return (bishops & DARK_SQUARES) == 0 || (bishops & ~DARK_SQUARES) == 0;
}

bool is_repetition_draw(const Board& b, size_t root_history_size) {
    const std::vector<uint64_t>& h = b.position_history;
    size_t n = h.size();
    if (n < 2) return false;
    size_t limit = std::min(static_cast<size_t>(b.halfmove_clock), n - 1);   // weiter zurueck ist nichts mehr moeglich
    int earlier = 0;
    for (size_t i = 1; i <= limit; i++) {
        size_t idx = n - 1 - i;
        if (h[idx] == b.hash) {
            if (idx >= root_history_size) return true;   // Wiederholung innerhalb des Suchbaums
            if (++earlier >= 2) return true;             // dreifache Wiederholung (zwei fruehere Vorkommen)
        }
    }
    return false;
}

// Gemeinsam fuer alle Threads: Abbruchsignal fuer die Helfer (Lazy SMP).
static std::atomic<bool> STOP_HELPERS{false};

// Alles, was ein Such-Thread fuer sich allein braucht (History, Killer, Eval-Cache, Zeitsteuerung).
// Jeder Thread hat sein eigenes Exemplar; geteilt wird nur die Transposition Table. Bewusst eine Klasse
// statt "thread_local", weil thread_local unter MinGW bei jedem Zugriff Zeit kostet.
struct SearchWorker {
    bool is_helper = false;
    int start_depth = 1;      // jeder zweite Helfer beginnt eine Tiefe hoeher, damit nicht alle dasselbe suchen
    int64_t NODE_COUNT = 0;   // Knoten dieses Threads

    bool time_up() {
        return elapsed_seconds() > SEARCH_LIMIT || (is_helper && STOP_HELPERS.load(std::memory_order_relaxed));
    }

    uint32_t KILLER[128][2];
    // Zusaetzliche Dimension: [0..3] = (from_bedroht ? 2 : 0) + (to_bedroht ? 1 : 0).
    // Ein Zug, der eine bedrohte Figur in Sicherheit bringt, bekommt dadurch ein
    // eigenes Signal statt im selben Topf wie ein 'normaler' ruhiger Zug zu landen.
    int HISTORY[64][64][4];
    // Python hat CONT_HISTORY ueberdimensioniert auf 13 Zeilen, obwohl nur Index
    // 0..6 (die 6 Figurentypen + NONE_PIECE) je vorkommt -- wir nehmen die
    // tatsaechlich benoetigte Groesse 7, verhaelt sich identisch.
    int CONT_HISTORY[7][64];
    int CONT_HIST_PREV[7][64][7][64];
    int CONT_HIST_PREV2[7][64][7][64];
    int CAPTURE_HISTORY[6][64][7];

    double STATIC_EVAL[128];

    static constexpr int CORR_HIST_BITS = 16;
    static constexpr int CORR_HIST_SIZE = 1 << CORR_HIST_BITS;
    static constexpr uint64_t CORR_HIST_MASK = CORR_HIST_SIZE - 1;
    double CORRECTION_HISTORY[2][CORR_HIST_SIZE];

    // ---------------------------------------------------------------------------
    // Eval-Cache -- entspricht EVAL_CACHE_HASH/VALUE/USED
    // ---------------------------------------------------------------------------
    static constexpr int EVAL_CACHE_BITS = 18;
    static constexpr int EVAL_CACHE_SIZE = 1 << EVAL_CACHE_BITS;
    static constexpr uint64_t EVAL_CACHE_MASK = EVAL_CACHE_SIZE - 1;
    struct EvalEntry { uint64_t key; double value; };   // key 0 = leer
    EvalEntry EVAL_CACHE[EVAL_CACHE_SIZE];

    double eval_cached(const Board& board) {
        uint64_t key = board.hash;
        uint64_t idx = key & EVAL_CACHE_MASK;
        EvalEntry& e = EVAL_CACHE[idx];
        if (e.key == key) return e.value;
        double v = bewerte_material(board);
        e.key = key;
        e.value = v;
        return v;
    }

    // Fuer den Tuner: nach jeder Aenderung an WEIGHTS_MG/WEIGHTS_EG aufrufen. Baut W_TABLE
    // und die Bedrohungs-Tabellen neu und leert den Eval-Cache (sonst wuerden alte Werte
    // aus der Cache-Tabelle zurueckkommen).


    // ---------------------------------------------------------------------------
    // LMR-Tabelle -- entspricht _LMR_TABLE
    // ---------------------------------------------------------------------------

    // ---------------------------------------------------------------------------
    // Suchzustand (Zeitlimit, Abbruch) -- entspricht SEARCH_START/SEARCH_LIMIT/SEARCH_ABORTED
    // ---------------------------------------------------------------------------
    std::chrono::steady_clock::time_point SEARCH_START;
    double SEARCH_LIMIT = 0.0;
    bool SEARCH_ABORTED = false;

    double elapsed_seconds() {
        return std::chrono::duration<double>(std::chrono::steady_clock::now() - SEARCH_START).count();
    }

    // ---------------------------------------------------------------------------
    // Null-Move-Stack -- entspricht move_stack (Liste von Tupeln in Python)
    // ---------------------------------------------------------------------------
    struct NullMoveUndo { int halfmove_clock; uint64_t prev_hash; int old_ep; };
    std::vector<NullMoveUndo> NULL_MOVE_STACK;

    void make_null_move(Board& board) {
        uint64_t prev_hash = board.hash;
        int old_ep = board.ep_square;
        NULL_MOVE_STACK.push_back(NullMoveUndo{board.halfmove_clock, prev_hash, old_ep});

        board.ep_square = -1;
        board.halfmove_clock++;
        uint64_t h = board.hash ^ ZOBRIST_TURN;
        if (old_ep != -1) h ^= ZOBRIST_EP_FILE[old_ep & 7];
        board.hash = h;
        board.position_history.push_back(h);
        board.side_to_move = opposite(board.side_to_move);
    }

    void unmake_null_move(Board& board) {
        NullMoveUndo u = NULL_MOVE_STACK.back();
        NULL_MOVE_STACK.pop_back();

        board.position_history.pop_back();

        board.hash = u.prev_hash;
        board.halfmove_clock = u.halfmove_clock;
        board.ep_square = u.old_ep;
        board.side_to_move = opposite(board.side_to_move);
    }

    // ---------------------------------------------------------------------------
    // SEE (Static Exchange Evaluation) -- entspricht _attackers_to, _least_valuable_attacker, SEE, SEE_quiet
    // ---------------------------------------------------------------------------

    Bitboard attackers_to(const Board& board, int square, Bitboard occ, Bitboard diag, Bitboard straight) {
        Bitboard attackers = 0;
        attackers |= PAWN_ATTACKS[BLACK][square] & board.bitboards[WHITE][PAWN];
        attackers |= PAWN_ATTACKS[WHITE][square] & board.bitboards[BLACK][PAWN];
        attackers |= KNIGHT_ATTACKS[square] & (board.bitboards[WHITE][KNIGHT] | board.bitboards[BLACK][KNIGHT]);
        attackers |= KING_ATTACKS[square] & (board.bitboards[WHITE][KING] | board.bitboards[BLACK][KING]);
        attackers |= get_bishop_attacks(square, occ) & diag;
        attackers |= get_rook_attacks(square, occ) & straight;
        return attackers & occ;
    }

    // Rueckgabe per out-Parametern statt Python-Tupel (None,None) -> (-1,-1).
    void least_valuable_attacker(const Board& board, Bitboard attackers_bb, int side, int& sq_out, int& pt_out) {
        static const int ORDER[6] = {PAWN, KNIGHT, BISHOP, ROOK, QUEEN, KING};
        for (int pt : ORDER) {
            Bitboard bb = attackers_bb & board.bitboards[side][pt];
            if (bb) { sq_out = lsb_index(bb); pt_out = pt; return; }
        }
        sq_out = -1; pt_out = -1;
    }

    double SEE(const Board& board, uint32_t move) {
        int from_sq = mv_from(move);
        int to_sq = mv_to(move);
        int captured_piece = mv_captured(move);
        int promotion = mv_promotion(move);
        int flag = mv_flag(move);
        int capsq = mv_capsq(move);

        if (captured_piece == NONE_PIECE) return 0.0;

        int attacker_side = board.color_at[from_sq];
        int attacker_type = board.piece_at_sq[from_sq];

        Bitboard occ = board.all_occupancy & ~(1ULL << from_sq);
        if (flag == EN_PASSANT) occ &= ~(1ULL << capsq);

        Bitboard diag = board.bitboards[WHITE][BISHOP] | board.bitboards[WHITE][QUEEN] |
                        board.bitboards[BLACK][BISHOP] | board.bitboards[BLACK][QUEEN];
        Bitboard straight = board.bitboards[WHITE][ROOK] | board.bitboards[WHITE][QUEEN] |
                            board.bitboards[BLACK][ROOK] | board.bitboards[BLACK][QUEEN];

        Bitboard static_attackers = (PAWN_ATTACKS[WHITE][to_sq] & board.bitboards[BLACK][PAWN]) |
                                     (PAWN_ATTACKS[BLACK][to_sq] & board.bitboards[WHITE][PAWN]) |
                                     (KNIGHT_ATTACKS[to_sq] & (board.bitboards[WHITE][KNIGHT] | board.bitboards[BLACK][KNIGHT])) |
                                     (KING_ATTACKS[to_sq] & (board.bitboards[WHITE][KING] | board.bitboards[BLACK][KING]));

        auto sliding_attackers = [&](Bitboard cur_occ) -> Bitboard {
            return ((get_bishop_attacks(to_sq, cur_occ) & diag) | (get_rook_attacks(to_sq, cur_occ) & straight)) & cur_occ;
        };

        // Festes Array statt std::vector<double> gains -- SEE() wird pro Schlagzug in
        // move_score() aufgerufen, also sehr haeufig; ein Tauschzug-Sequenz auf einem
        // Feld hat praktisch nie mehr als ~16 Teilnehmer (2x alle Nicht-Koenig-Figuren
        // einer Seite), 32 ist ein sicherer Puffer ohne Heap-Allokation.
        double gains[32];
        int gains_count = 0;
        gains[gains_count++] = PIECE_VALUE[captured_piece];
        double piece_on_square_value = (promotion != NONE_PIECE) ? PIECE_VALUE[promotion] : PIECE_VALUE[attacker_type];
        int side = opposite(attacker_side);
        Bitboard attackers_bb = (static_attackers & occ) | sliding_attackers(occ);

        while (gains_count < 32) {
            int sq_att, pt_att;
            least_valuable_attacker(board, attackers_bb, side, sq_att, pt_att);
            if (sq_att == -1) break;
            gains[gains_count] = piece_on_square_value - gains[gains_count - 1];
            gains_count++;
            occ &= ~(1ULL << sq_att);
            attackers_bb = (static_attackers & occ) | sliding_attackers(occ);
            piece_on_square_value = PIECE_VALUE[pt_att];
            side = opposite(side);
        }

        for (int i = gains_count - 1; i > 0; i--) {
            gains[i - 1] = -std::max(-gains[i - 1], gains[i]);
        }
        return gains[0];
    }

    double SEE_quiet(const Board& board, uint32_t move) {
        int from_sq = mv_from(move);
        int to_sq = mv_to(move);
        int promotion = mv_promotion(move);

        int attacker_side = board.color_at[from_sq];
        int attacker_type = board.piece_at_sq[from_sq];

        Bitboard occ = board.all_occupancy & ~(1ULL << from_sq);

        Bitboard diag = board.bitboards[WHITE][BISHOP] | board.bitboards[WHITE][QUEEN] |
                        board.bitboards[BLACK][BISHOP] | board.bitboards[BLACK][QUEEN];
        Bitboard straight = board.bitboards[WHITE][ROOK] | board.bitboards[WHITE][QUEEN] |
                            board.bitboards[BLACK][ROOK] | board.bitboards[BLACK][QUEEN];

        Bitboard static_attackers = (PAWN_ATTACKS[WHITE][to_sq] & board.bitboards[BLACK][PAWN]) |
                                     (PAWN_ATTACKS[BLACK][to_sq] & board.bitboards[WHITE][PAWN]) |
                                     (KNIGHT_ATTACKS[to_sq] & (board.bitboards[WHITE][KNIGHT] | board.bitboards[BLACK][KNIGHT])) |
                                     (KING_ATTACKS[to_sq] & (board.bitboards[WHITE][KING] | board.bitboards[BLACK][KING]));

        auto sliding_attackers = [&](Bitboard cur_occ) -> Bitboard {
            return ((get_bishop_attacks(to_sq, cur_occ) & diag) | (get_rook_attacks(to_sq, cur_occ) & straight)) & cur_occ;
        };

        double gains[32];
        int gains_count = 0;
        gains[gains_count++] = 0.0;
        double piece_on_square_value = (promotion != NONE_PIECE) ? PIECE_VALUE[promotion] : PIECE_VALUE[attacker_type];
        int side = opposite(attacker_side);
        Bitboard attackers_bb = (static_attackers & occ) | sliding_attackers(occ);

        while (gains_count < 32) {
            int sq_att, pt_att;
            least_valuable_attacker(board, attackers_bb, side, sq_att, pt_att);
            if (sq_att == -1) break;
            gains[gains_count] = piece_on_square_value - gains[gains_count - 1];
            gains_count++;
            occ &= ~(1ULL << sq_att);
            attackers_bb = (static_attackers & occ) | sliding_attackers(occ);
            piece_on_square_value = PIECE_VALUE[pt_att];
            side = opposite(side);
        }

        for (int i = gains_count - 1; i > 0; i--) {
            gains[i - 1] = -std::max(-gains[i - 1], gains[i]);
        }
        return gains[0];
    }

    // entspricht _side_has_hanging_piece
    bool side_has_hanging_piece(const Board& board, int side) {
        Bitboard occ = board.all_occupancy;
        Bitboard diag = board.bitboards[WHITE][BISHOP] | board.bitboards[WHITE][QUEEN] |
                        board.bitboards[BLACK][BISHOP] | board.bitboards[BLACK][QUEEN];
        Bitboard straight = board.bitboards[WHITE][ROOK] | board.bitboards[WHITE][QUEEN] |
                            board.bitboards[BLACK][ROOK] | board.bitboards[BLACK][QUEEN];
        int opp = opposite(side);
        static const int ORDER[5] = {PAWN, KNIGHT, BISHOP, ROOK, QUEEN};
        for (int pt : ORDER) {
            Bitboard bb = board.bitboards[side][pt];
            while (bb) {
                int s = lsb_index(bb);
                bb &= bb - 1;
                // attackers_to() liefert ALLE Angreifer (beide Farben) auf Feld s --
                // einmal berechnen und danach nur noch mit & auf die jeweilige Farbe
                // filtern, statt die (teuren) Magic-Bitboard-Lookups fuer dasselbe
                // Feld zweimal durchzufuehren.
                Bitboard all_attackers_s = attackers_to(board, s, occ, diag, straight);
                Bitboard attackers = all_attackers_s & board.occupancy[opp];
                if (!attackers) continue;
                int lva_sq, lva_pt;
                least_valuable_attacker(board, attackers, opp, lva_sq, lva_pt);
                if (lva_pt != -1 && PIECE_VALUE[lva_pt] <= PIECE_VALUE[pt]) return true;
                Bitboard defenders = all_attackers_s & board.occupancy[side];
                if (defenders == 0) return true;
            }
        }
        return false;
    }

    // entspricht _gives_direct_check_fast
    bool gives_direct_check_fast(const Board& board, uint32_t move, int own_idx, int enemy_king_sq) {
        int piece = mv_piece(move);
        int promo = mv_promotion(move);
        if (promo != NONE_PIECE) piece = promo;
        if (piece == KING) return false;
        int from_sq = mv_from(move);
        int to_sq = mv_to(move);
        if (piece == KNIGHT) return (KNIGHT_ATTACKS[to_sq] >> enemy_king_sq) & 1;
        if (piece == PAWN) return (PAWN_ATTACKS[own_idx][to_sq] >> enemy_king_sq) & 1;
        Bitboard occ_after = (board.all_occupancy & ~(1ULL << from_sq)) | (1ULL << to_sq);
        if (piece == BISHOP) return (get_bishop_attacks(to_sq, occ_after) >> enemy_king_sq) & 1;
        if (piece == ROOK)   return (get_rook_attacks(to_sq, occ_after) >> enemy_king_sq) & 1;
        if (piece == QUEEN)  return (get_queen_attacks(to_sq, occ_after) >> enemy_king_sq) & 1;
        return false;
    }

    // ---------------------------------------------------------------------------
    // Move-Ordering -- entspricht move_score / ordered_moves
    // ---------------------------------------------------------------------------

    // Entspricht move_score(): gibt den Sortier-Score zurueck. has_see/see_value_out
    // entsprechen dem (score, see_value)-Tupel -- see_value_out wird nur benutzt,
    // wenn has_see true ist (Python: see_value is not None).
    double move_score(uint32_t move, int ply, const Board& board, int piece, int captured_piece, int flag,
                              int prev_piece, int prev_to, int prev_piece2, int prev_to2,
                              Bitboard opp_attacks_bb,
                              bool& has_see, double& see_value_out) {
        if (captured_piece != NONE_PIECE || flag == EN_PASSANT) {
            double see_value = SEE(board, move);
            has_see = true;
            see_value_out = see_value;
            int to_sq = mv_to(move);
            int captured_type = (flag == EN_PASSANT) ? PAWN : captured_piece;
            int cap_hist = CAPTURE_HISTORY[piece][to_sq][captured_type];
            if (cap_hist > HISTORY_MAX) cap_hist = HISTORY_MAX;
            else if (cap_hist < -HISTORY_MAX) cap_hist = -HISTORY_MAX;
            double cap_bonus = cap_hist / 5000.0;
            double mvv_lva_bonus = (MVV_LVA_VALUE[captured_type] * 10 - MVV_LVA_VALUE[piece]) / 1000000.0;
            if (see_value > 0) return 900000.0 + see_value + cap_bonus + mvv_lva_bonus;
            if (see_value == 0) return 800000.0 + cap_bonus + mvv_lva_bonus;
            return -100000.0 + see_value + cap_bonus + mvv_lva_bonus;
        }
        has_see = false;
        uint32_t killer0 = KILLER[ply][0];
        uint32_t killer1 = KILLER[ply][1];
        int from_sq = mv_from(move);
        int to_sq = mv_to(move);
        if (killer0 != NO_MOVE && from_sq == mv_from(killer0) && to_sq == mv_to(killer0)) return 700000.0;
        if (killer1 != NO_MOVE && from_sq == mv_from(killer1) && to_sq == mv_to(killer1)) return 600000.0;
        int cont = CONT_HISTORY[piece][to_sq];
        if (prev_piece != -1) cont += CONT_HIST_PREV[prev_piece][prev_to][piece][to_sq];
        if (prev_piece2 != -1) cont += CONT_HIST_PREV2[prev_piece2][prev_to2][piece][to_sq];
        int threat_idx = (((opp_attacks_bb >> from_sq) & 1) ? 2 : 0)
                        + (((opp_attacks_bb >> to_sq) & 1) ? 1 : 0);
        int total = HISTORY[from_sq][to_sq][threat_idx] + cont;
        if (total > HISTORY_MAX) total = HISTORY_MAX;
        else if (total < -HISTORY_MAX) total = -HISTORY_MAX;
        return static_cast<double>(total);
    }

    // War vorher ein linearer Scan ueber ein moves[]-Array (O(n) pro Lookup,
    // O(n^2) fuer n Schlagzuege insgesamt -- get_or_zero wird im SEE-Pruning
    // einmal PRO Schlagzug aufgerufen). Jetzt eine offene Hashtabelle mit
    // linearer Sondierung: O(1) im Mittel pro set()/get_or_zero(). CAP=512
    // ist eine 2er-Potenz > 2*MAX_MOVES, die Auslastung bleibt also immer
    // unter 50% -- damit bleiben Sondierungsketten kurz.
    struct SeeCache {
        static constexpr int CAP = 512;
        uint32_t keys[CAP];
        double   values[CAP];
        bool     used[CAP] = {};   // Wert-initialisiert -> garantiert komplett false beim Anlegen

        static uint32_t hash_move(uint32_t move) {
            // simpler 32-Bit-Avalanche-Mix (murmur-artig), damit benachbarte
            // Zugkodierungen nicht in benachbarte Buckets fallen
            move ^= move >> 16;
            move *= 0x7feb352du;
            move ^= move >> 15;
            return move & (CAP - 1);
        }

        void set(uint32_t move, double value) {
            uint32_t h = hash_move(move);
            while (used[h] && keys[h] != move) h = (h + 1) & (CAP - 1);
            keys[h] = move;
            values[h] = value;
            used[h] = true;
        }
        double get_or_zero(uint32_t move) const {
            uint32_t h = hash_move(move);
            while (used[h]) {
                if (keys[h] == move) return values[h];
                h = (h + 1) & (CAP - 1);
            }
            return 0.0;
        }
    };


    MoveList ordered_moves(const Board& board, const MoveList& moves_list, int ply,
                                   int prev_piece, int prev_to, int prev_piece2, int prev_to2,
                                   Bitboard opp_attacks_bb,
                                   SeeCache& see_cache_out) {
        std::pair<double, uint32_t> scored[MAX_MOVES];
        int scored_count = 0;
        for (uint32_t move : moves_list) {
            int piece = mv_piece(move);
            int captured_piece = mv_captured(move);
            int flag = mv_flag(move);
            bool has_see; double see_value;
            double s = move_score(move, ply, board, piece, captured_piece, flag, prev_piece, prev_to, prev_piece2, prev_to2, opp_attacks_bb, has_see, see_value);
            if (has_see) see_cache_out.set(move, see_value);
            scored[scored_count++] = {s, move};
        }
        std::stable_sort(scored, scored + scored_count,
                          [](const auto& a, const auto& b) { return a.first > b.first; });
        MoveList result;
        for (int i = 0; i < scored_count; i++) result.push_back(scored[i].second);
        return result;
    }

    double score_to_tt(double score, int ply) {
        if (score >= MATE_THRESHOLD) return score + ply;
        if (score <= -MATE_THRESHOLD) return score - ply;
        return score;
    }
    double score_from_tt(double score, int ply) {
        if (score >= MATE_THRESHOLD) return score - ply;
        if (score <= -MATE_THRESHOLD) return score + ply;
        return score;
    }

    // ---------------------------------------------------------------------------
    // Remis-Erkennung
    // ---------------------------------------------------------------------------
    // Die Remis-Erkennung ist immer aktiv: Stellungen mit zu wenig Material sind Remis, und eine Wiederholung
    // innerhalb des Suchbaums gilt sofort als Remis (siehe is_repetition_draw).
    size_t ROOT_HISTORY_SIZE = 0;   // Laenge von position_history bei Suchbeginn

    // Kann kein Spieler mehr Matt setzen? K gegen K, K+Springer oder K+Laeufer gegen K, und nur Laeufer
    // auf Feldern einer Farbe (auch mehrere, auch auf beiden Seiten). Mehrere Springer oder Springer +
    // Laeufer lassen ein Matt noch zu (wenn auch nicht erzwingbar) und zaehlen deshalb NICHT.

    // Wiederholungs-Remis im Suchbaum. Wiederholt sich eine Stellung, die in DIESER Suche (nach der Wurzel)
    // schon einmal vorkam, kann der Gegner (oder man selbst) die Schleife beliebig fortsetzen -- das ist ein
    // Remis, ohne auf das dritte Vorkommen zu warten (Standard in starken Engines). Stellungen, die schon
    // VOR der Suche in der Partie standen, zaehlen nur bei dreifacher Wiederholung. Vorher wurde immer
    // erst das dritte Vorkommen erkannt: Die Engine sah Dauerschach-Remis zu spaet und lief in Wiederholungen,
    // ohne sie als Remis zu sehen.

    // ---------------------------------------------------------------------------
    // Quiescence-Search -- entspricht quiescence()
    // ---------------------------------------------------------------------------
    double quiescence(Board& board, double alpha, double beta, int color, int ply, int depth = 10) {
        NODE_COUNT++;

        // Zeitabbruch: Ist die Suche schon abgebrochen, sofort zurueck; sonst alle 1024 Knoten die
        // Uhr pruefen UND den Abbruch merken. Vorher setzte die Quiescence den Abbruch nicht --
        // in schachlastigen Stellungen (fast nur Quiescence-Knoten) lief die Suche dadurch
        // sekundenlang weiter, obwohl die Zeit laengst abgelaufen war.
        if (SEARCH_ABORTED || ((NODE_COUNT & 1023) == 0 && time_up())) {
            SEARCH_ABORTED = true;
            double v = eval_cached(board);
            return (color == BLACK) ? v : -v;
        }

        if (is_insufficient_material(board)) return 0.0;

        int own_idx = color;
        bool in_check_now = is_in_check(board, own_idx);

        // Zeitcheck nur alle 1024 Knoten -- steady_clock::now() ist kein Syscall
        // (vDSO), aber bei Millionen Aufrufen/Sekunde summiert sich das trotzdem.
        // NODE_COUNT wird oben schon inkrementiert, also kostet die Bitmaske
        // praktisch nichts; elapsed_seconds() wird dank Short-Circuit nur noch
        // in jedem 1024. Aufruf wirklich ausgefuehrt. Die Zeitlimit-Genauigkeit
        // wird dadurch nur um ~1024 Knoten (< 1ms bei ueblicher NPS) groeber.
        if ((NODE_COUNT & 1023) == 0 && time_up()) {
            double v = eval_cached(board);
            return (color == BLACK) ? v : -v;
        }
        if (depth <= 0 && !in_check_now) {
            double v = eval_cached(board);
            return (color == BLACK) ? v : -v;
        }
        if (depth <= -8) {
            double v = eval_cached(board);
            return (color == BLACK) ? v : -v;
        }

        int next_color = opposite(color);

        // Transposition Table: Wurde die Stellung schon bewertet (in der Quiescence oder tiefer in der
        // Hauptsuche), reicht oft der gespeicherte Wert. Quiescence-Eintraege haben die Tiefe 0.
        const double alpha_orig = alpha;
        uint32_t tt_move = NO_MOVE;
        const int tt_idx = tt_probe(board.hash);
        if (tt_idx != -1) {
            tt_move = TT[tt_idx].move;
            const double v = score_from_tt(TT[tt_idx].score, ply);
            const int bound = TT[tt_idx].bound;   // 0 = exakt, 1 = Untergrenze, 2 = Obergrenze
            if (bound == 0 || (bound == 1 && v >= beta) || (bound == 2 && v <= alpha)) return v;
        }
        uint32_t best_move = NO_MOVE;
        auto store = [&](double value) {
            const int bound = (value >= beta) ? 1 : (value <= alpha_orig) ? 2 : 0;
            tt_store(board.hash, 0, score_to_tt(value, ply), bound, TT_GENERATION, best_move);
        };

        if (in_check_now) {
            SeeCache see_cache_unused;
            Bitboard opp_attacks_bb = attacked_squares(board, next_color);
            auto moves_list = ordered_moves(board, generate_legal_moves(board), ply, -1, -1, -1, -1, opp_attacks_bb, see_cache_unused);
            if (moves_list.empty()) return -(MATE_VALUE - ply);
            if (tt_move != NO_MOVE) moves_list.move_to_front(tt_move);

            double best = -9999999.0;
            for (uint32_t move : moves_list) {
                make_move(board, move);
                double score = -quiescence(board, -beta, -alpha, next_color, ply + 1, depth - 1);
                unmake_move(board);
                if (SEARCH_ABORTED) return best;
                if (score > best) { best = score; best_move = move; }
                if (score > alpha) alpha = score;
                if (alpha >= beta) break;
            }
            store(best);
            return best;
        }

        double stand_pat = eval_cached(board);
        if (color != BLACK) stand_pat = -stand_pat;
        uint64_t corr_idx_qs = board.pawn_hash & CORR_HIST_MASK;
        stand_pat += CORRECTION_HISTORY[own_idx][corr_idx_qs];

        if (stand_pat >= beta) {
            store(stand_pat);
            return stand_pat;
        }
        if (stand_pat > alpha) alpha = stand_pat;

        auto candidate_moves = generate_legal_captures(board);
        struct Cand { double see_value; double mvv_lva; uint32_t move; };
        Cand capture_moves[MAX_MOVES];
        int capture_count = 0;

        for (uint32_t move : candidate_moves) {
            int captured_piece = mv_captured(move);
            int flag = mv_flag(move);
            bool is_real_capture = (captured_piece != NONE_PIECE) || (flag == EN_PASSANT);
            double see_value = is_real_capture ? SEE(board, move) : 800000.0;
            double mvv_lva_value = 0.0;
            if (is_real_capture) {
                int piece_moved = mv_piece(move);
                int captured_type = (flag == EN_PASSANT) ? PAWN : captured_piece;
                mvv_lva_value = MVV_LVA_VALUE[captured_type] * 10.0 - MVV_LVA_VALUE[piece_moved];
            }
            capture_moves[capture_count++] = Cand{see_value, mvv_lva_value, move};
        }
        std::stable_sort(capture_moves, capture_moves + capture_count, [](const Cand& a, const Cand& b) {
            if (a.see_value != b.see_value) return a.see_value > b.see_value;
            return a.mvv_lva > b.mvv_lva;
        });

        // Der Zug aus der TT kommt zuerst, die uebrige Reihenfolge bleibt.
        for (int i = 1; i < capture_count; i++) {
            if (capture_moves[i].move == tt_move) {
                std::rotate(capture_moves, capture_moves + i, capture_moves + i + 1);
                break;
            }
        }

        double best = stand_pat;
        for (int ci = 0; ci < capture_count; ci++) {
            const Cand& c = capture_moves[ci];
            if (c.see_value < 0) continue;
            int captured_piece = mv_captured(c.move);
            // Delta-Pruning: Reicht selbst der Gewinn der geschlagenen Figur plus Sicherheitsabstand nicht
            // an alpha heran, wird der Schlagzug uebersprungen. Gerechnet wird mit den Materialwerten der
            // Bewertung (nicht mit PIECE_VALUE 1/3/3/5/9). Umwandlungen werden nie uebersprungen.
            if (captured_piece != NONE_PIECE && mv_promotion(c.move) == NONE_PIECE && std::fabs(alpha) < MATE_THRESHOLD &&
                stand_pat + std::max(EVAL_MAT_MG[captured_piece], EVAL_MAT_EG[captured_piece]) / 100.0 + DELTA_MARGIN <= alpha) {
                continue;
            }
            make_move(board, c.move);
            double score = -quiescence(board, -beta, -alpha, next_color, ply + 1, depth - 1);
            unmake_move(board);
            if (SEARCH_ABORTED) return best;
            if (score > best) { best = score; best_move = c.move; }
            if (score > alpha) alpha = score;
            if (alpha >= beta) break;
        }

        if (depth == 10 && alpha < beta && std::fabs(alpha) < MATE_THRESHOLD && stand_pat + 1.0 > alpha) {
            int opp_idx = 1 - own_idx;
            Bitboard enemy_king_bb = board.bitboards[opp_idx][KING];
            if (enemy_king_bb) {
                int enemy_king_sq = lsb_index(enemy_king_bb);
                int candidates_scanned = 0;
                int checks_searched = 0;
                double check_futility_margin = 0.5;
                for (uint32_t move : generate_legal_moves(board)) {
                    int captured_piece_qc = mv_captured(move);
                    int flag_qc = mv_flag(move);
                    if (captured_piece_qc != NONE_PIECE || flag_qc == EN_PASSANT) continue;
                    if (candidates_scanned >= 12) break;
                    candidates_scanned++;
                    if (!gives_direct_check_fast(board, move, own_idx, enemy_king_sq)) continue;
                    if (stand_pat + check_futility_margin <= alpha) continue;
                    make_move(board, move);
                    double score = -quiescence(board, -beta, -alpha, next_color, ply + 1, depth - 1);
                    unmake_move(board);
                    if (SEARCH_ABORTED) return best;
                    if (score > best) { best = score; best_move = move; }
                    if (score > alpha) alpha = score;
                    checks_searched++;
                    if (alpha >= beta) break;
                    if (checks_searched >= 3) break;
                }
            }
        }

        store(best);
        return best;
    }

    // ---------------------------------------------------------------------------
    // Negamax -- entspricht negamax()
    // ---------------------------------------------------------------------------
    double negamax(Board& board, int depth, int color, double alpha, double beta,
                           bool is_null_move, int ply, bool cut_node,
                           uint32_t prev_move, uint32_t prev_move2, int ext_count) {
        double alpha_orig = alpha;
        NODE_COUNT++;

        // Zeitabbruch (siehe quiescence): bereits abgebrochen -> sofort zurueck.
        if (SEARCH_ABORTED || ((NODE_COUNT & 1023) == 0 && time_up())) {
            SEARCH_ABORTED = true;
            double v = eval_cached(board);
            return (color == BLACK) ? v : -v;
        }

        int own_idx = color;
        bool in_check_now = is_in_check(board, own_idx);
        bool is_pv = (beta - alpha) > NULL_WINDOW * 1.5;
        int prev_piece = (prev_move != NO_MOVE) ? mv_piece(prev_move) : -1;
        int prev_to = (prev_move != NO_MOVE) ? mv_to(prev_move) : -1;
        int prev_piece2 = (prev_move2 != NO_MOVE) ? mv_piece(prev_move2) : -1;
        int prev_to2 = (prev_move2 != NO_MOVE) ? mv_to(prev_move2) : -1;

        if (board.halfmove_clock >= 100) return 0.0;
        if (is_repetition_draw(board, ROOT_HISTORY_SIZE)) return 0.0;
        if (is_insufficient_material(board)) return 0.0;

        // Endspieltabellen: Das Ergebnis ist exakt, hier muss nicht weitergesucht werden.
        int tb_wdl;
        if (syzygy_probe_wdl(board, tb_wdl)) return tb_wdl == 0 ? 0.0 : tb_wdl * (SYZYGY_WIN - ply * 0.01);

        if (ply >= 127) {
            double v = eval_cached(board);
            return (color == BLACK) ? v : -v;
        }

        uint64_t zobrist_hash = board.hash;
        uint32_t tt_move = NO_MOVE;
        int idx = tt_probe(zobrist_hash);
        if (idx != -1) {
            int d = TT[idx].depth;
            tt_move = TT[idx].move;
            // Stand die Stellung schon einmal auf dem Brett, kennt der gespeicherte Wert die drohende dreifache
            // Wiederholung nicht. Dann nur den Zug uebernehmen und wirklich suchen.
            if (d >= depth && count_hash_occurrences(board, zobrist_hash) < 2) {
                double v = score_from_tt(TT[idx].score, ply);
                int bound = TT[idx].bound;
                if (bound == 0) return v;
                if (bound == 1) alpha = std::max(alpha, v);
                if (bound == 2) beta = std::min(beta, v);
                if (alpha >= beta) return v;
            }
        }

        int next_color = opposite(color);
        int piece_count_nm = popcount(board.all_occupancy);
        bool has_major_piece = popcount(board.bitboards[own_idx][ROOK] | board.bitboards[own_idx][QUEEN]) > 0;

        bool has_corr_idx = false;
        uint64_t corr_idx = 0;
        double static_eval;
        if (in_check_now) {
            static_eval = (ply > 0) ? -STATIC_EVAL[ply - 1] : 0.0;
        } else {
            double raw_eval = eval_cached(board);
            raw_eval = (color == BLACK) ? raw_eval : -raw_eval;
            corr_idx = board.pawn_hash & CORR_HIST_MASK;
            has_corr_idx = true;
            static_eval = raw_eval + CORRECTION_HISTORY[own_idx][corr_idx];
        }
        STATIC_EVAL[ply] = static_eval;
        bool improving = (!in_check_now) && ply >= 2 && static_eval > STATIC_EVAL[ply - 2];

        // Der TT-Wert ist oft genauer als die statische Bewertung. Passt seine Schranke, wird fuer die
        // Pruning-Entscheidungen er benutzt.
        double prune_eval = static_eval;
        if (idx != -1 && !in_check_now && tt_move != NO_MOVE) {
            const double v = score_from_tt(TT[idx].score, ply);
            const int bound = TT[idx].bound;
            if (std::fabs(v) < MATE_THRESHOLD && (bound == 0 || (bound == 1 && v > prune_eval) || (bound == 2 && v < prune_eval)))
                prune_eval = v;
        }

        // Reverse Futility Pruning
        if (depth <= 6 && !in_check_now && !is_null_move && !is_pv &&
            std::fabs(alpha) < MATE_THRESHOLD && std::fabs(beta) < MATE_THRESHOLD) {
            double rfp_margin = (improving ? 0.9 : 1.3) * depth;
            if (prune_eval - rfp_margin >= beta) return prune_eval;
        }

        // Null-Move-Pruning
        if (depth >= 3 && !in_check_now && !is_null_move && !is_pv && prune_eval >= beta &&
            piece_count_nm > 6 && has_major_piece && std::fabs(beta) < MATE_THRESHOLD) {
            // Reduktion waechst mit der Tiefe und damit, wie weit die Bewertung ueber beta liegt.
            const int r = 3 + depth / 4 + std::clamp(static_cast<int>((prune_eval - beta) / 2.0), 0, 2);
            make_null_move(board);
            double null_score = -negamax(board, std::max(0, depth - 1 - r), next_color, -beta, -beta + NULL_WINDOW,
                                          true, ply + 1, true, NO_MOVE, NO_MOVE, ext_count);
            unmake_null_move(board);
            if (null_score >= beta) return beta;
        }

        // Gleiche Ueberlegung wie in quiescence(): Zeitcheck nur alle 1024 Knoten.
        if ((NODE_COUNT & 1023) == 0 && time_up()) {
            SEARCH_ABORTED = true;
            double v = eval_cached(board);
            return (color == BLACK) ? v : -v;
        }

        // Internal Iterative Reduction
        if (tt_move == NO_MOVE && depth >= 4 && !in_check_now) depth -= 1;

        if (depth == 0) return quiescence(board, alpha, beta, color, ply);

        // Angriffs-Bitboard des Gegners EINMAL fuer den ganzen Knoten berechnen.
        // Der Board-Zustand ist ueberall dort, wo diese Info gebraucht wird
        // (move_score, LMP-Check, History-Update bei Cutoff), identisch --
        // Zuege werden dort jeweils vor dem Scoring bzw. nach unmake_move()
        // ausgewertet. Ersetzt vorher bis zu 4 einzelne is_square_attacked()-
        // Aufrufe (je 2 Magic-Bitboard-Lookups) PRO Zug durch einen einzigen
        // O(1)-Bittest gegen dieses Bitboard.
        Bitboard opp_attacks_bb = attacked_squares(board, next_color);

        MoveList raw_moves = generate_legal_moves(board);
        if (raw_moves.empty()) {
            if (in_check_now) return -(MATE_VALUE - ply);
            return 0.0;
        }

        SeeCache see_cache;

        MoveList moves_list = ordered_moves(board, raw_moves, ply, prev_piece, prev_to, prev_piece2, prev_to2, opp_attacks_bb, see_cache);
        moves_list.move_to_front(tt_move);

        // Singulaer-Extension/Multicut: testet mehrere Zug-Alternativen zum
        // TT-Zug bei reduzierter Tiefe, um zu pruefen, ob der TT-Zug "singulaer"
        // gut ist. Nur relevant bei depth>=6 mit brauchbarem TT-Zug -- ein
        // kleiner Teil aller Knoten.
        //
        // HINWEIS zur Historie: hier stand zwischenzeitlich ein "gestuftes"
        // Move-Ordering (TT-Zug -> gute Schlagzuege -> Killer -> ruhige Zuege
        // -> schlechte Schlagzuege, mit LAZY Bewertung der ruhigen Zuege, um bei
        // fruehem Cutoff Arbeit zu sparen). Das hatte einen echten Bug: HISTORY/
        // CONT_HISTORY sind GLOBALE Tabellen, geteilt ueber den ganzen Suchbaum.
        // Wird die Bewertung der ruhigen Zuege verzoegert, bis TT-Zug/
        // Schlagzuege/Killer schon rekursiv durchsucht wurden, hat sich die
        // Tabelle laengst durch voellig unabhaengige Aktivitaet TIEF in diesen
        // Teilbaeumen veraendert -- die Sortierung basierte dann auf
        // verunreinigten Daten statt auf dem Zustand beim Betreten des Knotens.
        // Das fuehrte in einer Testposition zu 5-7x mehr Knoten fuer dieselbe
        // Tiefe. Und selbst mit sofortiger (nicht-lazy) Bewertung war die
        // Aufteilung in mehrere Arrays/Sorts in einem 25-Stellungen-Benchmark in
        // JEDER einzelnen Stellung langsamer als die einfache Variante hier
        // (10-30% weniger NPS) -- der Overhead der Aufteilung hat sich nie
        // gelohnt, weil der einzige moegliche Vorteil (Arbeit sparen bei frueher
        // Cutoff) genau der Teil war, der den Bug verursacht hat. Deshalb: ein
        // einziger sortierter Pfad fuer alle Knoten, wie ursprünglich.
        int extension = 0;
        bool negative_extension = false;
        if (depth >= 6 && tt_move != NO_MOVE && idx != -1 && TT[idx].depth >= depth - 3 &&
            TT[idx].bound != 2 && ply > 0 && std::fabs(beta) < MATE_THRESHOLD && std::fabs(TT[idx].score) < MATE_THRESHOLD) {
            constexpr int MULTICUT_MAX_MOVES = 6;
            constexpr int MULTICUT_THRESHOLD = 3;
            double tt_score_local = score_from_tt(TT[idx].score, ply);
            double singular_beta = tt_score_local - (0.5 + 0.1 * depth);
            int reduced_depth = (depth - 1) / 2;
            int fail_high_count = 0;
            int mc_fail_high_count = 0;
            double best_alt_score = -9999999.0;
            int tested = 0;
            for (uint32_t alt_move : moves_list) {
                if (alt_move == tt_move) continue;
                tested++;
                make_move(board, alt_move);
                double alt_score = -negamax(board, reduced_depth, next_color, -singular_beta - NULL_WINDOW, -singular_beta,
                                             false, ply + 1, true, NO_MOVE, NO_MOVE, ext_count);
                unmake_move(board);
                if (alt_score > best_alt_score) best_alt_score = alt_score;
                if (alt_score >= beta) mc_fail_high_count++;
                if (alt_score >= singular_beta) {
                    fail_high_count++;
                    extension = 0;
                } else if (fail_high_count == 0) {
                    double singularity_margin = singular_beta - best_alt_score;
                    if (!is_pv && singularity_margin > 3.0) extension = 3;
                    else if (singularity_margin > 1.5) extension = 2;
                    else extension = 1;
                }
                if (!is_pv && cut_node && mc_fail_high_count >= MULTICUT_THRESHOLD) return beta;
                if (fail_high_count > 0 && mc_fail_high_count < MULTICUT_THRESHOLD) break;
                if (tested >= MULTICUT_MAX_MOVES) break;
            }
            if (fail_high_count > 0 && mc_fail_high_count < MULTICUT_THRESHOLD) negative_extension = true;
        }

        constexpr int MAX_EXTENSIONS = 16;

        double best_score = -9999999.0;
        uint32_t best_move_here = NO_MOVE;
        int move_index = 0;

        bool skip_futility = false;
        double futility_stand_pat = 0.0;
        bool has_futility_stand_pat = false;
        if (depth <= 3 && !in_check_now) {
            skip_futility = side_has_hanging_piece(board, own_idx);
            if (!skip_futility) { futility_stand_pat = static_eval; has_futility_stand_pat = true; }
        }

        struct QuietTried { int from_sq, to_sq, piece; };
        QuietTried quiet_tried[MAX_MOVES];
        int quiet_tried_count = 0;
        struct CaptureTried { int piece, to_sq, captured_type; };
        CaptureTried captures_tried[MAX_MOVES];
        int captures_tried_count = 0;

        // Gemeinsamer Zug-Body fuer beide Pfade (die eine volle sortierte Liste
        // ODER die gestuften Teil-Listen durchlaufen) -- unveraendert gegenueber
        // der alten Schleife, nur als Lambda gefasst, damit beide Pfade denselben
        // Code benutzen. Gibt true zurueck, wenn der Knoten wegen Beta-Cutoff
        // sofort abgebrochen werden soll.
        auto try_move = [&](uint32_t move) -> bool {
            int captured_piece = mv_captured(move);
            int flag = mv_flag(move);
            bool is_capture = (captured_piece != NONE_PIECE) || (flag == EN_PASSANT);
            bool is_promotion = mv_promotion(move) != NONE_PIECE;
            int from_sq_pv = mv_from(move);
            int to_sq_pv = mv_to(move);

            bool pruned = false;

            // Late Move Pruning
            if (move_index > 0 && depth <= 8 && !in_check_now && !is_pv && !is_capture && !is_promotion && move != tt_move) {
                int lmp_limit = improving ? (4 + 4 * depth) : (2 + 2 * depth);
                if (move_index >= lmp_limit) {
                    pruned = true;
                } else if (depth <= 5) {
                    int threat_idx_lmp = (((opp_attacks_bb >> from_sq_pv) & 1) ? 2 : 0)
                                        + (((opp_attacks_bb >> to_sq_pv) & 1) ? 1 : 0);
                    if (HISTORY[from_sq_pv][to_sq_pv][threat_idx_lmp] < -depth * 2000) pruned = true;
                }
            }

            // SEE-Pruning fuer Schlagzuege
            if (!pruned && move_index > 0 && depth <= 6 && is_capture && move != tt_move && !in_check_now && !is_pv) {
                double see_margin = -1.0 * depth;
                double see_val = see_cache.get_or_zero(move);
                if (see_val < see_margin) pruned = true;
            }

            // SEE-Pruning fuer ruhige Zuege
            if (!pruned && move_index > 0 && depth <= 6 && !is_capture && !is_promotion && !in_check_now && !is_pv && move != tt_move) {
                double quiet_see_margin = -1.0 * depth;
                if (SEE_quiet(board, move) < quiet_see_margin) pruned = true;
            }

            // Futility Pruning
            if (!pruned && move_index > 0 && depth <= 3 && !in_check_now && !is_pv && !is_capture && !is_promotion && !skip_futility) {
                double futility_margin = 1.0 + 1.5 * depth;
                if (has_futility_stand_pat && futility_stand_pat + futility_margin < alpha) pruned = true;
            }

            if (pruned) { move_index++; return false; }

            // Vor dem Zug merken, ob er laut SEE Material verliert (fuer die Schach-Verlaengerung).
            const bool loses_material = is_capture ? see_cache.get_or_zero(move) < 0 : SEE_quiet(board, move) < 0;
            make_move(board, move);
            int new_depth = depth - 1;
            bool gives_check_now = is_in_check(board, board.side_to_move);
            int new_ext_count = ext_count;
            if (gives_check_now && !loses_material && ply < 64 && new_ext_count < MAX_EXTENSIONS) {
                new_depth += 1;
                new_ext_count += 1;
            }
            if (move_index == 0) {
                if (extension > 0 && new_ext_count < MAX_EXTENSIONS) {
                    new_depth += extension;
                    new_ext_count += 1;
                } else if (negative_extension) {
                    new_depth -= 1;
                }
            }

            double score_result;
            if (move_index == 0) {
                score_result = -negamax(board, new_depth, next_color, -beta, -alpha, false, ply + 1, false,
                                         move, prev_move, new_ext_count);
            } else {
                uint32_t killer0 = KILLER[ply][0];
                uint32_t killer1 = KILLER[ply][1];
                int from_sq = mv_from(move);
                int to_sq = mv_to(move);
                bool is_killer = (killer0 != NO_MOVE && from_sq == mv_from(killer0) && to_sq == mv_to(killer0)) ||
                                  (killer1 != NO_MOVE && from_sq == mv_from(killer1) && to_sq == mv_to(killer1));
                bool can_reduce = move_index >= 3 && new_depth >= 2 && !is_capture && !is_promotion && !in_check_now && !is_killer;
                if (can_reduce && gives_check_now) can_reduce = false;

                int reduced_depth;
                if (can_reduce) {
                    int reduction = LMR_TABLE[std::min(new_depth, 63)][std::min(move_index, 63)];
                    if (cut_node) reduction += 1;
                    if (!improving) reduction += 1;
                    if (is_pv) reduction -= 1;   // Hauptvariante vorsichtiger reduzieren
                    // Ruhige Zuege mit guter History weniger, mit schlechter staerker reduzieren.
                    const int threat_idx_lmr = (((opp_attacks_bb >> from_sq) & 1) ? 2 : 0)
                                             + (((opp_attacks_bb >> to_sq) & 1) ? 1 : 0);
                    int stat = HISTORY[from_sq][to_sq][threat_idx_lmr] + CONT_HISTORY[mv_piece(move)][to_sq];
                    if (prev_piece != -1) stat += CONT_HIST_PREV[prev_piece][prev_to][mv_piece(move)][to_sq];
                    reduction -= std::clamp(stat / 12000, -2, 2);
                    reduction = std::max(reduction, 0);
                    reduced_depth = std::max(1, new_depth - reduction);
                } else {
                    reduced_depth = new_depth;
                }

                score_result = -negamax(board, reduced_depth, next_color, -alpha - NULL_WINDOW, -alpha, false, ply + 1, true,
                                         move, prev_move, new_ext_count);
                // PVS in drei Stufen: erst bei voller Tiefe mit Nullfenster bestaetigen, erst dann mit
                // offenem Fenster (nur in der Hauptvariante noetig).
                if (score_result > alpha && reduced_depth < new_depth) {
                    score_result = -negamax(board, new_depth, next_color, -alpha - NULL_WINDOW, -alpha, false, ply + 1, !cut_node,
                                             move, prev_move, new_ext_count);
                }
                if (score_result > alpha && is_pv) {
                    score_result = -negamax(board, new_depth, next_color, -beta, -alpha, false, ply + 1, false,
                                             move, prev_move, new_ext_count);
                }
            }

            unmake_move(board);

            // Nach einem Zeitabbruch sind die Rueckgabewerte nur noch Schaetzwerte: nichts mehr
            // lernen (Killer/History) und die Zugschleife verlassen.
            if (SEARCH_ABORTED) return true;

            if (score_result > best_score) { best_score = score_result; best_move_here = move; }
            if (score_result > alpha) alpha = score_result;

            if (alpha >= beta) {
                if (!is_capture) {
                    uint32_t killer0 = KILLER[ply][0];
                    int from_sq = mv_from(move);
                    int to_sq = mv_to(move);
                    if (killer0 == NO_MOVE || mv_from(killer0) != from_sq || mv_to(killer0) != to_sq) {
                        KILLER[ply][1] = KILLER[ply][0];
                        KILLER[ply][0] = move;
                    }
                    int threat_idx_upd = (((opp_attacks_bb >> from_sq) & 1) ? 2 : 0)
                                        + (((opp_attacks_bb >> to_sq) & 1) ? 1 : 0);
                    const int bonus = history_bonus(depth);
                    const int piece_moved = mv_piece(move);
                    history_update(HISTORY[from_sq][to_sq][threat_idx_upd], bonus);
                    history_update(CONT_HISTORY[piece_moved][to_sq], bonus);
                    if (prev_piece != -1) history_update(CONT_HIST_PREV[prev_piece][prev_to][piece_moved][to_sq], bonus);
                    if (prev_piece2 != -1) history_update(CONT_HIST_PREV2[prev_piece2][prev_to2][piece_moved][to_sq], bonus);
                    for (int qi = 0; qi < quiet_tried_count; qi++) {
                        QuietTried& qt = quiet_tried[qi];
                        int threat_idx_q = (((opp_attacks_bb >> qt.from_sq) & 1) ? 2 : 0)
                                          + (((opp_attacks_bb >> qt.to_sq) & 1) ? 1 : 0);
                        history_update(HISTORY[qt.from_sq][qt.to_sq][threat_idx_q], -bonus);
                        history_update(CONT_HISTORY[qt.piece][qt.to_sq], -bonus);
                        if (prev_piece != -1) history_update(CONT_HIST_PREV[prev_piece][prev_to][qt.piece][qt.to_sq], -bonus);
                        if (prev_piece2 != -1) history_update(CONT_HIST_PREV2[prev_piece2][prev_to2][qt.piece][qt.to_sq], -bonus);
                    }
                } else {
                    int to_sq = mv_to(move);
                    int piece_moved = mv_piece(move);
                    int captured_now = mv_captured(move);
                    int flag_now = mv_flag(move);
                    int captured_type_now = (flag_now == EN_PASSANT) ? PAWN : captured_now;
                    history_update(CAPTURE_HISTORY[piece_moved][to_sq][captured_type_now], history_bonus(depth));
                    for (int ci2 = 0; ci2 < captures_tried_count; ci2++) {
                        CaptureTried& ct = captures_tried[ci2];
                        history_update(CAPTURE_HISTORY[ct.piece][ct.to_sq][ct.captured_type], -history_bonus(depth));
                    }
                }
                return true;
            }

            if (!is_capture) {
                quiet_tried[quiet_tried_count++] = QuietTried{mv_from(move), mv_to(move), mv_piece(move)};
            } else {
                int to_sq_ct = mv_to(move);
                int piece_ct = mv_piece(move);
                int captured_ct = mv_captured(move);
                int flag_ct = mv_flag(move);
                int captured_type_ct = (flag_ct == EN_PASSANT) ? PAWN : captured_ct;
                captures_tried[captures_tried_count++] = CaptureTried{piece_ct, to_sq_ct, captured_type_ct};
            }
            move_index++;
            return false;
        };

        for (uint32_t move : moves_list) { if (try_move(move)) break; }

        if (!SEARCH_ABORTED) {
            if (!in_check_now && has_corr_idx && std::fabs(best_score) < MATE_THRESHOLD) {
                double error = best_score - static_eval;
                double updated = CORRECTION_HISTORY[own_idx][corr_idx] + 0.05 * (error - CORRECTION_HISTORY[own_idx][corr_idx]);
                CORRECTION_HISTORY[own_idx][corr_idx] = std::max(-2.0, std::min(2.0, updated));
            }

            if (best_score <= alpha_orig) tt_store(zobrist_hash, depth, score_to_tt(best_score, ply), 2, TT_GENERATION, best_move_here);
            else if (best_score >= beta) tt_store(zobrist_hash, depth, score_to_tt(best_score, ply), 1, TT_GENERATION, best_move_here);
            else tt_store(zobrist_hash, depth, score_to_tt(best_score, ply), 0, TT_GENERATION, best_move_here);
        }

        return best_score;
    }

    // ---------------------------------------------------------------------------
    // choose_move / choose_move_iterative
    // ---------------------------------------------------------------------------
    struct ChooseMoveResult { uint32_t move; double score; double node_fraction; double coverage; };

    // Bester Zug der Wurzel aus der letzten (Teil-)Suche. Die Wurzel wird nicht in die TT geschrieben,
    // deshalb merkt sie sich den Zug selbst und durchsucht ihn in der naechsten Iteration zuerst.
    uint32_t ROOT_BEST = NO_MOVE;

    ChooseMoveResult choose_move(Board& board, int color, int depth, double alpha, double beta) {
        SeeCache see_cache_unused;
        Bitboard opp_attacks_bb = attacked_squares(board, opposite(color));
        auto moves_list = ordered_moves(board, generate_legal_moves(board), 0, -1, -1, -1, -1, opp_attacks_bb, see_cache_unused);

        int idx = tt_probe(board.hash);
        if (idx != -1) {
            uint32_t tt_move = TT[idx].move;
            if (tt_move != NO_MOVE) {
                moves_list.move_to_front(tt_move);
            }
        }

        if (ROOT_BEST != NO_MOVE) moves_list.move_to_front(ROOT_BEST);

        if (moves_list.empty()) return ChooseMoveResult{NO_MOVE, 0.0, 0.0, 1.0};

        uint32_t best_move = NO_MOVE;
        double best_score = -9999999.0;
        int64_t best_move_nodes = 0;
        int move_index = 0;
        int moves_searched = 0;
        int next_color = opposite(color);
        int64_t total_nodes_start = NODE_COUNT;

        for (uint32_t move : moves_list) {
            int64_t nodes_before = NODE_COUNT;
            make_move(board, move);

            double evaluation;
            if (move_index == 0) {
                evaluation = -negamax(board, depth - 1, next_color, -beta, -alpha, false, 1, false, NO_MOVE, NO_MOVE, 0);
            } else {
                evaluation = -negamax(board, depth - 1, next_color, -alpha - NULL_WINDOW, -alpha, false, 1, true, NO_MOVE, NO_MOVE, 0);
                if (evaluation > alpha) {
                    evaluation = -negamax(board, depth - 1, next_color, -beta, -alpha, false, 1, false, NO_MOVE, NO_MOVE, 0);
                }
            }

            unmake_move(board);
            if (SEARCH_ABORTED) {
                // Der gerade durchsuchte Zug ist unvollstaendig -> nicht werten. Nur wenn noch gar kein
                // Zug fertig ist, dient er als Notloesung, damit immer ein Zug zurueckkommt.
                if (best_move == NO_MOVE) { best_move = move; best_score = evaluation; }
                break;
            }
            int64_t nodes_spent = NODE_COUNT - nodes_before;
            moves_searched++;

            if (evaluation > best_score) { best_score = evaluation; best_move = move; best_move_nodes = nodes_spent; }

            if (time_up()) { SEARCH_ABORTED = true; break; }

            if (evaluation > alpha) {
                ROOT_BEST = move;   // nur ein echter Treffer, kein Fail-Low-Wert
                alpha = evaluation;
                if (alpha >= beta) break;
            }
            move_index++;
        }

        int64_t total_nodes = NODE_COUNT - total_nodes_start;
        double node_fraction = (total_nodes > 0) ? static_cast<double>(best_move_nodes) / total_nodes : 1.0;
        double coverage = static_cast<double>(moves_searched) / moves_list.size();
        return ChooseMoveResult{best_move, best_score, node_fraction, coverage};
    }

    static constexpr double DEFAULT_THINKING_TIME = 21.0;

    uint32_t iterate(Board& board, int color, int max_depth, double time_limit, InfoCallback info_callback,
                                    double max_extra_time, double soft_time) {
        NODE_COUNT = 0;
        NULL_MOVE_STACK.clear();
        for (int i = 0; i < 64; i++) for (int j = 0; j < 64; j++) for (int k = 0; k < 4; k++) HISTORY[i][j][k] /= 2;
        for (int i = 0; i < 7; i++) for (int j = 0; j < 64; j++) CONT_HISTORY[i][j] /= 2;
        for (int pp = 0; pp < 7; pp++) for (int pt = 0; pt < 64; pt++) for (int p = 0; p < 7; p++) for (int t = 0; t < 64; t++)
            CONT_HIST_PREV[pp][pt][p][t] /= 2;
        for (int pp = 0; pp < 7; pp++) for (int pt = 0; pt < 64; pt++) for (int p = 0; p < 7; p++) for (int t = 0; t < 64; t++)
            CONT_HIST_PREV2[pp][pt][p][t] /= 2;
        for (int p = 0; p < 6; p++) for (int t = 0; t < 64; t++) for (int c = 0; c < 7; c++)
            CAPTURE_HISTORY[p][t][c] /= 2;

        ROOT_BEST = NO_MOVE;
        SEARCH_ABORTED = false;
        ROOT_HISTORY_SIZE = board.position_history.size();
        SEARCH_START = std::chrono::steady_clock::now();
        SEARCH_LIMIT = time_limit;
        const double soft_base = (soft_time > 0.0) ? soft_time : time_limit * 0.6;
        double soft_limit = soft_base;
        {
            double v = eval_cached(board);
            STATIC_EVAL[0] = (color == BLACK) ? v : -v;
        }

        uint32_t best_move_overall = NO_MOVE;
        bool has_prev_score = false;
        double prev_score = 0.0;
        uint32_t prev_move = NO_MOVE;
        int stability_count = 0;
        double aspiration_delta = 0.6;

        int depth_reached = 0;
        for (int depth = start_depth; depth <= max_depth; depth++) {
            depth_reached = depth;
            if (time_up()) break;
            if (depth > 1 && elapsed_seconds() > soft_limit) break;

            double window_alpha, window_beta;
            if (!has_prev_score) {
                window_alpha = -1000000.0;
                window_beta = 1000000.0;
            } else {
                aspiration_delta = 0.6;
                window_alpha = prev_score - aspiration_delta;
                window_beta = prev_score + aspiration_delta;
            }

            ChooseMoveResult r = choose_move(board, color, depth, window_alpha, window_beta);

            while (r.move != NO_MOVE && (r.score <= window_alpha || r.score >= window_beta)) {
                if (r.score <= window_alpha) window_alpha = std::max(-1000000.0, window_alpha - aspiration_delta);
                if (r.score >= window_beta) window_beta = std::min(1000000.0, window_beta + aspiration_delta);
                aspiration_delta *= 2;
                if (window_alpha <= -1000000.0 && window_beta >= 1000000.0) {
                    r = choose_move(board, color, depth, -1000000.0, 1000000.0);
                    break;
                }
                r = choose_move(board, color, depth, window_alpha, window_beta);
            }

            if (r.move != NO_MOVE && (!SEARCH_ABORTED || (r.coverage >= 0.5 && r.score > window_alpha))) {
                if (prev_move != NO_MOVE && r.move == prev_move) stability_count++;
                else stability_count = 0;
                double eval_swing = has_prev_score ? std::fabs(r.score - prev_score) : 0.0;

                double stability_factor = std::max(0.5, 1.0 - stability_count * 0.1);
                double eval_factor = 1.0 + std::min(1.0, eval_swing * 0.5);
                double node_factor = std::max(0.5, 1.5 - r.node_fraction);
                soft_limit = soft_base * stability_factor * eval_factor * node_factor;

                best_move_overall = r.move;
                prev_score = r.score;
                has_prev_score = true;
                prev_move = r.move;
            }

            if (info_callback != nullptr) {
                int64_t elapsed_ms = static_cast<int64_t>(elapsed_seconds() * 1000);
                info_callback(depth, r.score, NODE_COUNT, elapsed_ms, r.move);
            }

            if (SEARCH_ABORTED || r.move == NO_MOVE) break;

            if (time_up()) break;
            if (elapsed_seconds() > soft_limit) break;
        }
        (void)depth_reached;

        // Root-Sicherheitscheck (entspricht dem Block am Ende von choose_move_iterative)
        if (best_move_overall != NO_MOVE) {
            int captured_piece = mv_captured(best_move_overall);
            int move_flag = mv_flag(best_move_overall);
            bool is_capture = (captured_piece != NONE_PIECE) || (move_flag == EN_PASSANT);
            // Der Check darf nur laufen, wenn die Uhr Zusatzzeit hergibt. Vorher gab es immer
            // mindestens 0.5 s (bis 3 s) obendrauf, auch bei fast leerer Uhr -- das hat in
            // schnellen Partien regelmaessig zu Zeitueberschreitung und haengender Verbindung
            // gefuehrt.
            if (is_capture && has_prev_score && prev_score < 1.0 && max_extra_time >= 0.02) {
                double see_value = SEE(board, best_move_overall);
                if (see_value <= -2.0) {
                    double remaining = SEARCH_LIMIT - elapsed_seconds();
                    double extra_time = std::min(max_extra_time, std::max(0.5, remaining));
                    SEARCH_LIMIT = elapsed_seconds() + extra_time;
                    SEARCH_ABORTED = false;
                    ChooseMoveResult check = choose_move(board, color, depth_reached + 1, -1000000.0, 1000000.0);
                    if (check.move != NO_MOVE && check.coverage >= 0.5 && check.move != best_move_overall && check.score > prev_score) {
                        best_move_overall = check.move;
                    }
                }
            }
        }

        return best_move_overall;
    }
};

static std::vector<std::unique_ptr<SearchWorker>> WORKERS;

void refresh_eval_tables() {
    refresh_weight_tables();
    init_threat_tables();
    rebuild_value_tables();
    for (auto& w : WORKERS)
        for (int i = 0; i < SearchWorker::EVAL_CACHE_SIZE; i++) w->EVAL_CACHE[i].key = 0;
}

void set_thread_count(int n) {
    n = std::max(1, std::min(n, 64));
    while (static_cast<int>(WORKERS.size()) > n) WORKERS.pop_back();
    while (static_cast<int>(WORKERS.size()) < n) {
        WORKERS.push_back(std::make_unique<SearchWorker>());
        WORKERS.back()->is_helper = WORKERS.size() > 1;
        WORKERS.back()->start_depth = (WORKERS.size() % 2 == 0) ? 2 : 1;
    }
}

uint32_t choose_move_iterative(Board& board, int color, int max_depth, double time_limit, InfoCallback info_callback,
                                double max_extra_time, double soft_time) {
    // Stellung in den Endspieltabellen: Der Zug steht fest, es muss nicht gesucht werden.
    uint32_t tb_move;
    int tb_wdl;
    if (syzygy_probe_root(board, tb_move, tb_wdl)) {
        NODE_COUNT = 0;
        if (info_callback) info_callback(1, tb_wdl * SYZYGY_WIN, 0, 0, tb_move);
        return tb_move;
    }

    TT_GENERATION++;
    STOP_HELPERS = false;

    // Lazy SMP: Die Helfer durchsuchen dieselbe Stellung auf eigenen Brettkopien ohne Zeitlimit und
    // fuellen dabei die gemeinsame TT. Den Zug bestimmt allein der erste Thread.
    std::vector<std::thread> helpers;
    for (size_t i = 1; i < WORKERS.size(); i++) {
        SearchWorker* worker = WORKERS[i].get();
        helpers.emplace_back([worker, copy = board, color, max_depth]() mutable {
            worker->iterate(copy, color, max_depth, 1e9, nullptr, 0.0, 0.0);
        });
    }

    const uint32_t move = WORKERS[0]->iterate(board, color, max_depth, time_limit, info_callback, max_extra_time, soft_time);

    STOP_HELPERS = true;
    for (std::thread& t : helpers) t.join();

    NODE_COUNT = 0;
    for (const auto& w : WORKERS) NODE_COUNT += w->NODE_COUNT;
    return move;
}

void reset_position_state() {
    tt_clear();
    for (auto& w : WORKERS) {
        for (int i = 0; i < 128; i++) { w->KILLER[i][0] = NO_MOVE; w->KILLER[i][1] = NO_MOVE; }
        for (int i = 0; i < 64; i++) for (int j = 0; j < 64; j++) for (int k = 0; k < 4; k++) w->HISTORY[i][j][k] = 0;
    }
}

void init_search() {
    if (WORKERS.empty()) set_thread_count(1);
    set_hash_size_mb(128);   // 128 MB -> 4M Eintraege a 24 Byte (= bisherige feste Groesse)
    for (int d = 1; d < 64; d++) {
        for (int m = 1; m < 64; m++) {
            LMR_TABLE[d][m] = std::max(0, static_cast<int>(0.35 + std::log(d) * std::log(m) * 0.55));
        }
    }
    reset_position_state();
    // CONT_HISTORY, CONT_HIST_PREV(2), CAPTURE_HISTORY, CORRECTION_HISTORY,
    // EVAL_CACHE_* sind globale Arrays -- vom C++-Laufzeitsystem beim Programmstart
    // bereits automatisch auf 0 initialisiert (BSS-Segment), kein manuelles
    // Nullsetzen noetig (entspricht den Python-Listen-Initialisierungen oben in engine.py).
}
