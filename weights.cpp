// weights.cpp
#include "weights.h"
#include "engine.h"
#include <cstdio>
#include <fstream>
#include <sstream>
#include <filesystem>

double WEIGHTS_MG[NUM_WEIGHTS];
double WEIGHTS_EG[NUM_WEIGHTS];
double W_TABLE[NUM_WEIGHTS][25];

static const char* const WEIGHT_NAMES[] = {
    "PASSED_RANK_SQ",
    "PASSED_UNSTOPPABLE",
    "BISHOP_PAIR",
    "DOUBLED_PAWN",
    "ISOLATED_PAWN",
    "UNDEVELOPED_MINOR",
    "KING_SHIELD_FULL_PT",
    "KING_SHIELD_HALF_PT",
    "KING_SHIELD_WEIGHT",
    "KING_CENTER_FILE",
    "KING_FILE_OPEN",
    "KING_FILE_SEMI_OPEN",
    "KING_ZONE_MAJOR_ATTACK",
    "ROOK_OPEN_FILE",
    "ROOK_SEMI_OPEN_FILE",
    "ROOK_ON_7TH",
    "OUTPOST_KNIGHT",
    "REACHABLE_OUTPOST_KNIGHT",
    "REACHABLE_OUTPOST_BISHOP",
    "THREAT_BY_MINOR_1",
    "THREAT_BY_MINOR_2",
    "THREAT_BY_MINOR_3",
    "THREAT_BY_MINOR_4",
    "THREAT_BY_MINOR_5",
    "THREAT_BY_ROOK_1",
    "THREAT_BY_ROOK_2",
    "THREAT_BY_ROOK_3",
    "THREAT_BY_ROOK_5",
    "HANGING",
    "TEMPO",
};
static_assert(sizeof(WEIGHT_NAMES) / sizeof(WEIGHT_NAMES[0]) == NUM_WEIGHTS,
              "WEIGHT_NAMES muss zum enum WeightName in weights.h passen");

void init_weights() {
    // Standardwerte (Texel-Tuning inkl. Mobilitaet). Eine tuned_weights.txt ueberschreibt sie.
    WEIGHTS_MG[PASSED_RANK_SQ] = 1;              WEIGHTS_EG[PASSED_RANK_SQ] = 4;
    WEIGHTS_MG[PASSED_UNSTOPPABLE] = 0;          WEIGHTS_EG[PASSED_UNSTOPPABLE] = 80;
    WEIGHTS_MG[BISHOP_PAIR] = 38;                WEIGHTS_EG[BISHOP_PAIR] = 70;
    WEIGHTS_MG[DOUBLED_PAWN] = 18;               WEIGHTS_EG[DOUBLED_PAWN] = 30;
    WEIGHTS_MG[ISOLATED_PAWN] = 17;              WEIGHTS_EG[ISOLATED_PAWN] = 10;
    WEIGHTS_MG[UNDEVELOPED_MINOR] = 0;           WEIGHTS_EG[UNDEVELOPED_MINOR] = 11;
    WEIGHTS_MG[KING_SHIELD_FULL_PT] = 161;       WEIGHTS_EG[KING_SHIELD_FULL_PT] = 0;
    WEIGHTS_MG[KING_SHIELD_HALF_PT] = 88;        WEIGHTS_EG[KING_SHIELD_HALF_PT] = 0;
    WEIGHTS_MG[KING_SHIELD_WEIGHT] = 8;          WEIGHTS_EG[KING_SHIELD_WEIGHT] = 0;
    WEIGHTS_MG[KING_CENTER_FILE] = 9;            WEIGHTS_EG[KING_CENTER_FILE] = 0;
    WEIGHTS_MG[KING_FILE_OPEN] = 52;             WEIGHTS_EG[KING_FILE_OPEN] = 0;
    WEIGHTS_MG[KING_FILE_SEMI_OPEN] = 15;        WEIGHTS_EG[KING_FILE_SEMI_OPEN] = 0;
    WEIGHTS_MG[KING_ZONE_MAJOR_ATTACK] = 40;     WEIGHTS_EG[KING_ZONE_MAJOR_ATTACK] = 40;
    WEIGHTS_MG[ROOK_OPEN_FILE] = 54;             WEIGHTS_EG[ROOK_OPEN_FILE] = 0;
    WEIGHTS_MG[ROOK_SEMI_OPEN_FILE] = 31;        WEIGHTS_EG[ROOK_SEMI_OPEN_FILE] = 3;
    WEIGHTS_MG[ROOK_ON_7TH] = 0;                 WEIGHTS_EG[ROOK_ON_7TH] = 8;
    WEIGHTS_MG[OUTPOST_KNIGHT] = 12;             WEIGHTS_EG[OUTPOST_KNIGHT] = 11;
    WEIGHTS_MG[REACHABLE_OUTPOST_KNIGHT] = 20;   WEIGHTS_EG[REACHABLE_OUTPOST_KNIGHT] = 10;
    WEIGHTS_MG[REACHABLE_OUTPOST_BISHOP] = 2;    WEIGHTS_EG[REACHABLE_OUTPOST_BISHOP] = 0;
    WEIGHTS_MG[THREAT_BY_MINOR_1] = 2;           WEIGHTS_EG[THREAT_BY_MINOR_1] = 14;
    WEIGHTS_MG[THREAT_BY_MINOR_2] = 45;          WEIGHTS_EG[THREAT_BY_MINOR_2] = 33;
    WEIGHTS_MG[THREAT_BY_MINOR_3] = 54;          WEIGHTS_EG[THREAT_BY_MINOR_3] = 62;
    WEIGHTS_MG[THREAT_BY_MINOR_4] = 66;          WEIGHTS_EG[THREAT_BY_MINOR_4] = 22;
    WEIGHTS_MG[THREAT_BY_MINOR_5] = 57;          WEIGHTS_EG[THREAT_BY_MINOR_5] = 4;
    WEIGHTS_MG[THREAT_BY_ROOK_1] = 0;            WEIGHTS_EG[THREAT_BY_ROOK_1] = 26;
    WEIGHTS_MG[THREAT_BY_ROOK_2] = 20;           WEIGHTS_EG[THREAT_BY_ROOK_2] = 42;
    WEIGHTS_MG[THREAT_BY_ROOK_3] = 29;           WEIGHTS_EG[THREAT_BY_ROOK_3] = 46;
    WEIGHTS_MG[THREAT_BY_ROOK_5] = 78;           WEIGHTS_EG[THREAT_BY_ROOK_5] = 31;
    WEIGHTS_MG[HANGING] = 27;                    WEIGHTS_EG[HANGING] = 26;
    WEIGHTS_MG[TEMPO] = 22;                      WEIGHTS_EG[TEMPO] = 13;

    int loaded = load_weights_file("tuned_weights.txt");
    if (loaded >= 0) std::fprintf(stderr, "info string tuned_weights.txt geladen (%d Eintraege)\n", loaded);

    refresh_weight_tables();
}

const char* weight_name(int index) { return WEIGHT_NAMES[index]; }

void refresh_weight_tables() {
    for (int n = 0; n < NUM_WEIGHTS; n++)
        for (int phase = 0; phase <= 24; phase++)
            W_TABLE[n][phase] = (WEIGHTS_MG[n] * phase + WEIGHTS_EG[n] * (24 - phase)) / 2400.0;
}

static const char* const PIECE_NAMES[6] = {"PAWN", "KNIGHT", "BISHOP", "ROOK", "QUEEN", "KING"};

static int piece_index(const std::string& name) {
    for (int i = 0; i < 6; i++) if (name == PIECE_NAMES[i]) return i;
    return -1;
}

int load_weights_file(const std::string& path) {
    std::ifstream in(path);
    if (!in) return -1;
    int count = 0;
    std::string line;
    while (std::getline(in, line)) {
        size_t hash_pos = line.find('#');
        if (hash_pos != std::string::npos) line.erase(hash_pos);
        std::istringstream iss(line);
        std::string name;
        double mg, eg;
        if (!(iss >> name)) continue;            // Leerzeile
        if (name == "MAT") {                     // Material:   MAT <FIGUR> mg eg   (Centipawn)
            std::string piece;
            int img, ieg;
            int p = (iss >> piece >> img >> ieg) ? piece_index(piece) : -1;
            if (p < 0) { std::fprintf(stderr, "weights: ungueltige MAT-Zeile ignoriert\n"); continue; }
            EVAL_MAT_MG[p] = img;
            EVAL_MAT_EG[p] = ieg;
            count++;
            continue;
        }
        if (name == "PST_MG" || name == "PST_EG") {   // Tabelle: PST_MG <FIGUR> 64 Zahlen (Zeile 0 = 8. Reihe)
            std::string piece;
            iss >> piece;
            int p = piece_index(piece);
            int vals[64];
            bool ok = p >= 0;
            for (int i = 0; i < 64 && ok; i++) ok = static_cast<bool>(iss >> vals[i]);
            if (!ok) { std::fprintf(stderr, "weights: ungueltige %s-Zeile ignoriert\n", name.c_str()); continue; }
            int (*dst)[8] = (name == "PST_MG") ? EVAL_PST_MG[p] : EVAL_PST_EG[p];
            for (int i = 0; i < 64; i++) dst[i / 8][i % 8] = vals[i];
            count++;
            continue;
        }
        if (name == "MOB_MG" || name == "MOB_EG") {   // Mobilitaet: MOB_MG <FIGUR> Werte fuer 0, 1, 2 ... Felder
            std::string piece;
            iss >> piece;
            int p = piece_index(piece) - 1;   // KNIGHT=0 ... QUEEN=3
            int vals[MOB_MAX];
            bool ok = p >= 0 && p < 4;
            for (int i = 0; ok && i < MOB_COUNT[p]; i++) ok = static_cast<bool>(iss >> vals[i]);
            if (!ok) { std::fprintf(stderr, "weights: ungueltige %s-Zeile ignoriert\n", name.c_str()); continue; }
            int* dst = (name == "MOB_MG") ? EVAL_MOB_MG[p] : EVAL_MOB_EG[p];
            for (int i = 0; i < MOB_COUNT[p]; i++) dst[i] = vals[i];
            count++;
            continue;
        }
        if (!(iss >> mg >> eg)) {
            std::fprintf(stderr, "weights: Zeile ohne zwei Zahlen ignoriert: %s\n", name.c_str());
            continue;
        }
        int idx = -1;
        for (int i = 0; i < NUM_WEIGHTS; i++) if (name == WEIGHT_NAMES[i]) { idx = i; break; }
        if (idx < 0) { std::fprintf(stderr, "weights: unbekanntes Gewicht ignoriert: %s\n", name.c_str()); continue; }
        WEIGHTS_MG[idx] = mg;
        WEIGHTS_EG[idx] = eg;
        count++;
    }
    return count;
}

bool save_weights_file(const std::string& path, const std::string& extra_comment_lines) {
    std::string tmp = path + ".tmp";
    {
        std::ofstream out(tmp, std::ios::trunc);
        if (!out) return false;
        out << "# Emble Gewichte: NAME mg eg\n";
        out << extra_comment_lines;
        for (int i = 0; i < NUM_WEIGHTS; i++)
            out << WEIGHT_NAMES[i] << " " << WEIGHTS_MG[i] << " " << WEIGHTS_EG[i] << "\n";
        // Material und Figur-Feld-Tabellen (immer vollstaendig, damit die Datei den ganzen Stand beschreibt).
        for (int p = 0; p < 6; p++) out << "MAT " << PIECE_NAMES[p] << " " << EVAL_MAT_MG[p] << " " << EVAL_MAT_EG[p] << "\n";
        for (int phase = 0; phase < 2; phase++) {
            for (int p = 0; p < 6; p++) {
                out << (phase == 0 ? "PST_MG " : "PST_EG ") << PIECE_NAMES[p];
                for (int r = 0; r < 8; r++)
                    for (int f = 0; f < 8; f++) out << " " << (phase == 0 ? EVAL_PST_MG[p][r][f] : EVAL_PST_EG[p][r][f]);
                out << "\n";
            }
        }
        for (int phase = 0; phase < 2; phase++)
            for (int p = 0; p < 4; p++) {
                out << (phase == 0 ? "MOB_MG " : "MOB_EG ") << PIECE_NAMES[p + 1];
                for (int i = 0; i < MOB_COUNT[p]; i++) out << " " << (phase == 0 ? EVAL_MOB_MG[p][i] : EVAL_MOB_EG[p][i]);
                out << "\n";
            }
        if (!out) return false;
    }
    std::error_code ec;
    std::filesystem::rename(tmp, path, ec);          // ersetzt eine vorhandene Datei
    return !ec;
}
