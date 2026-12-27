// tuner.cpp
// Texel-Tuning (Peter Osterlund) fuer die Eval-Gewichte aus weights.cpp.
//
//   Fehler E = 1/N * sum( (Ergebnis_i - sigmoid(K * Eval_i))^2 )     mit  sigmoid(x) = 1/(1+e^-x)
//
// Ergebnis_i = 1.0 / 0.5 / 0.0 (Weiss gewinnt / Remis / Schwarz gewinnt), Eval_i = statische
// Bewertung der Stellung aus Weiss-Sicht in Bauerneinheiten. K wird einmal am Anfang
// bestimmt (minimiert E bei unveraenderten Gewichten) und bleibt dann fest.
//
// Warum Koordinatenabstieg und nicht der analytische Gradient aus dem Ethereal-Paper:
// Der Gradient setzt voraus, dass sich die Eval als Linearkombination der Gewichte
// schreiben laesst. Die Eval hier hat viele bedingte Zweige (Freibauern, Koenigssicherheit,
// Outposts ...), also wird jeder Kandidat durch eine echte Eval-Berechnung bewertet.
// Das ist trotzdem schnell, weil nur bewerte_material() laeuft (keine Suche) und die
// Fehlerberechnung auf alle Kerne verteilt wird.
//
// Ablauf: fuer Schrittweiten 8,4,2,1 wird jedes Gewicht (mg und eg einzeln) um +-Schritt
// probiert; verbessert sich der Fehler auf den Trainingsdaten, wird die Aenderung
// uebernommen und sofort in die Gewichte-Datei geschrieben (jederzeit abbrechbar, ein
// erneuter Start macht GENAU an der Stelle weiter, an der abgebrochen wurde). Eine
// Schrittweite wird wiederholt, bis ein kompletter Durchlauf keine Verbesserung mehr bringt.
//
// Fortsetzbarkeit: Nach JEDEM probierten Parameter wird in tuned_weights.txt (atomar, in
// derselben Datei wie die Gewichte) zusaetzlich der Fortschritt gespeichert: K, Ausgangs-
// gewichte, Schrittweite, Durchlauf, naechster Parameter und ein Fingerabdruck der Daten.
// Rechner herunterfahren, Fenster schliessen oder Absturz sind damit unkritisch. Aendern sich
// die Datendateien zwischen zwei Laeufen, passt der Fingerabdruck nicht mehr und der Tuner
// beginnt (mit den aktuellen Gewichten als Ausgangspunkt) neu. "--fresh" erzwingt das.
// Ein Teil der Daten (--val-frac, Standard 10 %) wird NIE zum Tunen benutzt und dient nur zur
// Kontrolle auf Ueberanpassung. Er wird pro Datei als zusammenhaengender Block am Ende abgetrennt,
// damit Stellungen aus derselben Partie nicht in Training UND Validierung liegen.
//
// Aufruf:  tuner dataset_1.txt dataset_2.txt ... [--weights tuned_weights.txt]
//                [--threads N] [--val-frac 0.1] [--steps 8,4,2,1] [--max-sweeps 50]
//                [--max-positions N] [--freeze NAME,NAME] [--k WERT] [--fresh]
//                [--groups weights,material,pst,mobility]   (Standard: weights)
//                [--mirror]   Tabellen (pst) links/rechts gespiegelt tunen: a=h, b=g, c=f, d=e
#include "board.h"
#include "attacks.h"
#include "magic.h"
#include "zobrist.h"
#include "weights.h"
#include "moves.h"
#include "engine.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <random>
#include <set>
#include <sstream>
#include <string>
#include <thread>
#include <vector>

namespace {

struct Pos {
    Board board;
    double result;
};

// Ein einstellbarer Wert: entweder ein Eval-Gewicht (double) oder Material/Tabellenwert (int).
struct Param {
    std::string name;          // z.B. "OUTPOST_KNIGHT mg", "MAT_KNIGHT eg", "PST_MG KNIGHT 2 3"
    std::string base;          // fuer --freeze: Gewichtsname, "MAT_KNIGHT" oder "PST_KNIGHT"
    double* dptr = nullptr;
    int* iptr = nullptr;
    int* iptr2 = nullptr;      // optional zweites Feld (links/rechts gespiegelt, --mirror): bekommt immer denselben Wert
    double lo = 0.0, hi = 0.0; // erlaubter Bereich
    bool affects_scores = false;  // Material/Tabelle: Board::mg_score/eg_score muessen neu berechnet werden

    double get() const { return dptr ? *dptr : static_cast<double>(*iptr); }
    void set(double v) {
        if (dptr) { *dptr = v; return; }
        *iptr = static_cast<int>(std::lround(v));
        if (iptr2) *iptr2 = *iptr;
    }
};

struct Options {
    std::vector<std::string> files;
    std::string weights_path = "tuned_weights.txt";
    unsigned threads = 0;                 // 0 = alle Kerne
    double val_frac = 0.1;
    std::vector<int> steps = {8, 4, 2, 1};
    int max_sweeps = 50;
    size_t max_positions = 0;             // 0 = alle
    std::set<std::string> frozen;
    double fixed_k = 0.0;                 // 0 = automatisch bestimmen
    bool fresh = false;                   // gespeicherten Fortschritt ignorieren
    std::set<std::string> groups = {"weights"};   // weights, material, pst
    bool steps_given = false;
    bool mirror = false;                  // Tabellen links/rechts gespiegelt tunen (a=h, b=g, c=f, d=e)
};

std::vector<Pos> g_pos;
size_t g_train_count = 0;                 // g_pos[0 .. g_train_count) = Training, Rest = Validierung
unsigned g_threads = 1;
std::string g_fingerprint;                // identifiziert die Daten (Reihenfolge, Ergebnisse, Aufteilung)

bool g_scores_dirty = false;              // Material/Tabelle geaendert -> Summen in den Boards neu berechnen
bool g_rescore_needed = false;            // true, wenn eine Gruppe mit Material/Tabellen getunt wird

// ---------------------------------------------------------------------------
// Daten laden
// ---------------------------------------------------------------------------
bool parse_line(const std::string& line, std::string& fen, double& result) {
    size_t br = line.rfind('[');
    if (br == std::string::npos) return false;
    if (line.compare(br, 5, "[1.0]") == 0) result = 1.0;
    else if (line.compare(br, 5, "[0.5]") == 0) result = 0.5;
    else if (line.compare(br, 5, "[0.0]") == 0) result = 0.0;
    else return false;
    fen = line.substr(0, br);
    while (!fen.empty() && fen.back() == ' ') fen.pop_back();
    return !fen.empty();
}

void load_dataset(const Options& opt) {
    // Jede Datei wird in ihrer Reihenfolge gelesen. datagen schreibt jede Partie zusammenhaengend
    // in die Datei, aufeinanderfolgende Zeilen gehoeren also meist zur selben Partie. Deshalb wird
    // die Validierung als zusammenhaengender Block am Ende jeder Datei abgetrennt (statt Stellungen
    // zufaellig zu mischen): Stellungen derselben Partie sehen sich sehr aehnlich und haben dasselbe
    // Ergebnis -- laegen sie in Training UND Validierung, waere die Validierung zu optimistisch und
    // wuerde Ueberanpassung nicht bemerken. Nur die eine Partie an der Blockgrenze ist geteilt.
    struct Entry { std::string fen; double result; };
    std::vector<std::vector<Entry>> per_file;
    size_t total = 0;
    for (const std::string& path : opt.files) {
        std::ifstream in(path);
        if (!in) { std::cerr << "Kann " << path << " nicht lesen\n"; std::exit(1); }
        std::vector<Entry> lines;
        std::string line, fen;
        double r;
        size_t bad = 0;
        while (std::getline(in, line)) {
            if (parse_line(line, fen, r)) lines.push_back({fen, r}); else if (!line.empty()) bad++;
        }
        std::cerr << "  " << path << ": " << lines.size() << " Stellungen"
                  << (bad ? " (" + std::to_string(bad) + " Zeilen ignoriert)" : "") << "\n";
        total += lines.size();
        per_file.push_back(std::move(lines));
    }
    if (total == 0) { std::cerr << "Keine Stellungen gefunden.\n"; std::exit(1); }

    // --max-positions: pro Datei den vorderen Teil behalten (gleicher Anteil je Datei, Partien bleiben zusammen).
    if (opt.max_positions && total > opt.max_positions) {
        double ratio = static_cast<double>(opt.max_positions) / static_cast<double>(total);
        for (auto& lines : per_file) lines.resize(static_cast<size_t>(lines.size() * ratio));
    }

    std::vector<Entry> train, val;
    for (auto& lines : per_file) {
        size_t v = static_cast<size_t>(lines.size() * opt.val_frac);
        size_t cut = lines.size() - v;
        for (size_t i = 0; i < cut; i++) train.push_back(std::move(lines[i]));
        for (size_t i = cut; i < lines.size(); i++) val.push_back(std::move(lines[i]));
    }
    g_train_count = train.size();

    // Fingerabdruck (FNV-1a) ueber Stellungen, Ergebnisse und Aufteilung (in endgueltiger Reihenfolge).
    uint64_t fp = 1469598103934665603ULL;
    auto mix = [&](uint64_t v) { fp ^= v; fp *= 1099511628211ULL; };
    g_pos.reserve(train.size() + val.size());
    for (const std::vector<Entry>* group : {&train, &val}) {
        for (const Entry& e : *group) {
            for (unsigned char ch : e.fen) mix(ch);
            mix(static_cast<uint64_t>(e.result * 2.0 + 0.5));
            Board b(e.fen);
            // Board() legt eine Zughistorie an, die hier nicht gebraucht wird (und pro Stellung
            // mehrere KB belegen wuerde) -- freigeben.
            std::vector<UndoInfo>().swap(b.history);
            std::vector<uint64_t>().swap(b.position_history);
            g_pos.push_back(Pos{std::move(b), e.result});
        }
    }
    mix(g_train_count);
    char buf[32];
    std::snprintf(buf, sizeof buf, "%016llx", static_cast<unsigned long long>(fp));
    g_fingerprint = buf;
    std::cerr << "  " << g_pos.size() << " Stellungen (Training " << g_train_count << ", Validierung " << val.size()
              << "), ca. " << (g_pos.size() * sizeof(Pos) / (1024 * 1024)) << " MB\n";
}

// ---------------------------------------------------------------------------
// Fehlerberechnung (parallel, deterministisch: feste Blockgrenzen, Summen in fester Reihenfolge)
// ---------------------------------------------------------------------------
double sigmoid(double k, double e) { return 1.0 / (1.0 + std::exp(-k * e)); }

// Eval aus Weiss-Sicht in Bauerneinheiten. bewerte_material() ist aus Schwarz-Sicht
// definiert (Weiss besser = negativ), deshalb das Minus.
double white_eval(const Board& b) { return -bewerte_material(b); }

template <typename F>
void parallel_ranges(size_t begin, size_t end, F&& fn) {
    size_t n = end - begin;
    unsigned t = static_cast<unsigned>(std::min<size_t>(g_threads, std::max<size_t>(n, 1)));
    std::vector<std::thread> pool;
    size_t chunk = (n + t - 1) / t;
    for (unsigned i = 0; i < t; i++) {
        size_t b = begin + i * chunk, e = std::min(end, b + chunk);
        if (b >= e) break;
        pool.emplace_back([=, &fn] { fn(i, b, e); });
    }
    for (auto& th : pool) th.join();
}

double error_range(size_t begin, size_t end, double k) {
    std::vector<double> partial(g_threads, 0.0);
    parallel_ranges(begin, end, [&](unsigned slot, size_t b, size_t e) {
        double s = 0.0;
        for (size_t i = b; i < e; i++) {
            double d = g_pos[i].result - sigmoid(k, white_eval(g_pos[i].board));
            s += d * d;
        }
        partial[slot] = s;
    });
    double total = 0.0;
    for (double p : partial) total += p;
    return total / static_cast<double>(end - begin);
}

// K minimiert E bei festen Gewichten: Evals einmal berechnen, danach ist jeder K-Wert nur noch
// eine Summe ueber das Array. Der Fehler ist in K unimodal -> Goldener Schnitt.
double fit_k() {
    std::vector<double> evals(g_train_count);
    parallel_ranges(0, g_train_count, [&](unsigned, size_t b, size_t e) {
        for (size_t i = b; i < e; i++) evals[i] = white_eval(g_pos[i].board);
    });
    auto err = [&](double k) {
        double s = 0.0;
        for (size_t i = 0; i < g_train_count; i++) { double d = g_pos[i].result - sigmoid(k, evals[i]); s += d * d; }
        return s / static_cast<double>(g_train_count);
    };
    const double phi = (std::sqrt(5.0) - 1.0) / 2.0;
    double lo = 0.01, hi = 10.0;
    double x1 = hi - phi * (hi - lo), x2 = lo + phi * (hi - lo);
    double f1 = err(x1), f2 = err(x2);
    for (int i = 0; i < 60; i++) {
        if (f1 < f2) { hi = x2; x2 = x1; f2 = f1; x1 = hi - phi * (hi - lo); f1 = err(x1); }
        else         { lo = x1; x1 = x2; f1 = f2; x2 = lo + phi * (hi - lo); f2 = err(x2); }
    }
    return (lo + hi) / 2.0;
}

// ---------------------------------------------------------------------------
// Tuning
// ---------------------------------------------------------------------------
// Bereitet die Bewertung vor: Tabellen neu bauen und, falls Material/Tabellen veraendert wurden, die
// mitgefuehrten Summen (mg_score/eg_score) in ALLEN Stellungen neu berechnen.
void prepare_eval() {
    refresh_eval_tables();
    if (g_scores_dirty) {
        parallel_ranges(0, g_pos.size(), [&](unsigned, size_t b, size_t e) {
            for (size_t i = b; i < e; i++) {
                Board& bd = g_pos[i].board;
                compute_material_and_phase(bd, bd.mg_score, bd.eg_score, bd.phase);
            }
        });
        g_scores_dirty = false;
    }
}

double train_error(double k) {
    prepare_eval();
    return error_range(0, g_train_count, k);
}

double val_error(double k) {
    if (g_train_count >= g_pos.size()) return 0.0;
    prepare_eval();
    return error_range(g_train_count, g_pos.size(), k);
}

// ---------------------------------------------------------------------------
// Fortschritt speichern / laden (steht als Kommentarzeilen in der Gewichte-Datei)
// ---------------------------------------------------------------------------
struct TunerState {
    bool valid = false;
    std::string fingerprint;
    double k = 0.0;
    int step = 0, sweep = 1, accepted = 0, done = 0;
    size_t next_param = 0;
    std::vector<double> start;      // Ausgangswerte aller Parameter (in Parameter-Reihenfolge)
};

std::string serialize_state(const TunerState& s) {
    std::ostringstream o;
    char kbuf[40];
    std::snprintf(kbuf, sizeof kbuf, "%.17g", s.k);
    o << "# tuner state fp=" << s.fingerprint << " k=" << kbuf << " step=" << s.step << " sweep=" << s.sweep
      << " next=" << s.next_param << " accepted=" << s.accepted << " done=" << s.done << "\n";
    o << "# tuner startvec " << s.start.size();
    for (double v : s.start) o << " " << v;
    o << "\n";
    return o.str();
}

TunerState load_state(const std::string& path) {
    TunerState s;
    std::ifstream in(path);
    if (!in) return s;
    std::string line;
    bool have_start = false;
    while (std::getline(in, line)) {
        if (line.rfind("# tuner state ", 0) == 0) {
            std::istringstream iss(line.substr(14));
            std::string tok;
            while (iss >> tok) {
                size_t eq = tok.find('=');
                if (eq == std::string::npos) continue;
                std::string key = tok.substr(0, eq), val = tok.substr(eq + 1);
                if (key == "fp") s.fingerprint = val;
                else if (key == "k") s.k = std::stod(val);
                else if (key == "step") s.step = std::stoi(val);
                else if (key == "sweep") s.sweep = std::stoi(val);
                else if (key == "next") s.next_param = std::stoull(val);
                else if (key == "accepted") s.accepted = std::stoi(val);
                else if (key == "done") s.done = std::stoi(val);
            }
        } else if (line.rfind("# tuner startvec ", 0) == 0) {
            std::istringstream iss(line.substr(17));
            size_t n = 0;
            if (iss >> n) {
                s.start.resize(n);
                have_start = true;
                for (size_t i = 0; i < n && have_start; i++) have_start = static_cast<bool>(iss >> s.start[i]);
            }
        }
    }
    s.valid = !s.fingerprint.empty() && s.k > 0.0 && have_start;
    return s;
}

std::vector<int> parse_steps(const std::string& s) {
    std::vector<int> v;
    std::stringstream ss(s);
    std::string tok;
    while (std::getline(ss, tok, ',')) v.push_back(std::max(1, std::stoi(tok)));
    return v;
}

constexpr double kMinWeight = 0.0;      // Vorzeichen nicht umdrehen lassen: ein "Malus" bleibt ein Malus
constexpr double kMaxWeight = 1000.0;
constexpr double kMinImprovement = 1e-10;

}  // namespace

std::vector<Param> build_params(const Options& opt) {
    std::vector<Param> params;
    static const char* const piece_names[6] = {"PAWN", "KNIGHT", "BISHOP", "ROOK", "QUEEN", "KING"};
    auto frozen = [&](const std::string& base) { return opt.frozen.count(base) > 0; };

    if (opt.groups.count("weights")) {
        for (int i = 0; i < NUM_WEIGHTS; i++) {
            if (frozen(weight_name(i))) continue;
            for (int eg = 0; eg < 2; eg++) {
                Param p;
                p.name = std::string(weight_name(i)) + (eg ? " eg" : " mg");
                p.base = weight_name(i);
                p.dptr = eg ? &WEIGHTS_EG[i] : &WEIGHTS_MG[i];
                p.lo = 0.0;       // Vorzeichen nicht umdrehen lassen: ein "Malus" bleibt ein Malus
                p.hi = 1000.0;
                params.push_back(p);
            }
        }
    }
    if (opt.groups.count("material")) {
        // Ankerwert: Bauer im Mittelspiel bleibt 100, sonst verschiebt sich die ganze Skala (und K).
        // Der Koenig hat kein Material (immer gleich viele auf beiden Seiten).
        for (int pt = PAWN; pt <= QUEEN; pt++) {
            std::string base = std::string("MAT_") + piece_names[pt];
            if (frozen(base)) continue;
            for (int eg = 0; eg < 2; eg++) {
                if (pt == PAWN && !eg) continue;
                Param p;
                p.name = base + (eg ? " eg" : " mg");
                p.base = base;
                p.iptr = eg ? &EVAL_MAT_EG[pt] : &EVAL_MAT_MG[pt];
                p.lo = 20.0; p.hi = 2000.0;
                p.affects_scores = true;
                params.push_back(p);
            }
        }
    }
    if (opt.groups.count("mobility")) {
        for (int p = 0; p < 4; p++) {
            std::string base = std::string("MOB_") + piece_names[p + 1];
            if (frozen(base)) continue;
            for (int eg = 0; eg < 2; eg++) {
                for (int n = 0; n < MOB_COUNT[p]; n++) {
                    Param q;
                    q.name = base + (eg ? " eg " : " mg ") + std::to_string(n);
                    q.base = base;
                    q.iptr = eg ? &EVAL_MOB_EG[p][n] : &EVAL_MOB_MG[p][n];
                    q.lo = -300.0; q.hi = 500.0;   // wenige Felder duerfen ein Malus sein
                    params.push_back(q);
                }
            }
        }
    }
    if (opt.groups.count("pst")) {
        for (int pt = PAWN; pt <= KING; pt++) {
            std::string base = std::string("PST_") + piece_names[pt];
            if (frozen(base)) continue;
            for (int eg = 0; eg < 2; eg++) {
                for (int r = 0; r < 8; r++) {
                    if (pt == PAWN && (r == 0 || r == 7)) continue;   // Bauern stehen nie auf der 1./8. Reihe
                    for (int f = 0; f < 8; f++) {
                        if (opt.mirror && f > 3) continue;   // gespiegelt: nur a-d tunen, e-h folgen
                        Param p;
                        p.name = std::string(eg ? "PST_EG " : "PST_MG ") + piece_names[pt] + " " + std::to_string(r) + " " + std::to_string(f);
                        p.base = base;
                        p.iptr = eg ? &EVAL_PST_EG[pt][r][f] : &EVAL_PST_MG[pt][r][f];
                        if (opt.mirror) {
                            p.iptr2 = eg ? &EVAL_PST_EG[pt][r][7 - f] : &EVAL_PST_MG[pt][r][7 - f];
                            // Gespiegelt beginnen: ungleiche Ausgangswerte (z.B. aus einem frueheren
                            // ungespiegelten Lauf) werden gemittelt, damit beide Seiten gleich sind.
                            int avg = static_cast<int>(std::lround((*p.iptr + *p.iptr2) / 2.0));
                            *p.iptr = *p.iptr2 = avg;
                        }
                        p.lo = -500.0; p.hi = 500.0;
                        p.affects_scores = true;
                        params.push_back(p);
                    }
                }
            }
        }
    }
    return params;
}

int main(int argc, char** argv) {
    Options opt;
    for (int i = 1; i < argc; i++) {
        std::string a = argv[i];
        auto next = [&]() -> std::string {
            if (i + 1 >= argc) { std::cerr << "Fehlender Wert fuer " << a << "\n"; std::exit(2); }
            return argv[++i];
        };
        if (a == "--weights") opt.weights_path = next();
        else if (a == "--threads") opt.threads = static_cast<unsigned>(std::stoul(next()));
        else if (a == "--val-frac") opt.val_frac = std::stod(next());
        else if (a == "--steps") { opt.steps = parse_steps(next()); opt.steps_given = true; }
        else if (a == "--max-sweeps") opt.max_sweeps = std::stoi(next());
        else if (a == "--max-positions") opt.max_positions = std::stoull(next());
        else if (a == "--k") opt.fixed_k = std::stod(next());
        else if (a == "--fresh") opt.fresh = true;
        else if (a == "--mirror") opt.mirror = true;
        else if (a == "--groups") {
            opt.groups.clear();
            std::stringstream ss(next());
            std::string tok;
            while (std::getline(ss, tok, ',')) {
                if (tok != "weights" && tok != "material" && tok != "pst" && tok != "mobility") {
                    std::cerr << "Unbekannte Gruppe: " << tok << " (erlaubt: weights, material, pst, mobility)\n";
                    return 2;
                }
                opt.groups.insert(tok);
            }
        }
        else if (a == "--freeze") {
            std::stringstream ss(next());
            std::string tok;
            while (std::getline(ss, tok, ',')) opt.frozen.insert(tok);
        }
        else if (!a.empty() && a[0] == '-') { std::cerr << "Unbekannte Option: " << a << "\n"; return 2; }
        else opt.files.push_back(a);
    }
    if (opt.files.empty()) { std::cerr << "Aufruf: tuner <dataset-Dateien...> [Optionen]\n"; return 2; }
    if (opt.groups.empty()) { std::cerr << "--groups darf nicht leer sein\n"; return 2; }
    g_rescore_needed = opt.groups.count("material") || opt.groups.count("pst");
    if (!opt.steps_given && (g_rescore_needed || opt.groups.count("mobility"))) opt.steps = {16, 8, 4, 2, 1};   // Material/Tabellen haben groessere Werte
    g_threads = opt.threads ? opt.threads : std::max(1u, std::thread::hardware_concurrency());

    init_attack_tables(); init_magic_bitboards(); init_pext_bitboards();
    init_zobrist(); init_weights(); init_eval_tables(); init_search();
    // init_weights() hat tuned_weights.txt aus dem Arbeitsverzeichnis schon geladen. Wurde ein
    // anderer Pfad angegeben, haben dessen Werte (falls vorhanden) Vorrang.
    if (opt.weights_path != "tuned_weights.txt") {
        int n = load_weights_file(opt.weights_path);
        if (n >= 0) std::cerr << opt.weights_path << " geladen (" << n << " Eintraege)\n";
        refresh_eval_tables();
    }

    std::cerr << "Lade Daten ...\n";
    load_dataset(opt);

    std::vector<Param> params = build_params(opt);
    if (params.empty()) { std::cerr << "Keine Parameter zum Tunen.\n"; return 2; }
    if (opt.mirror && !opt.groups.count("pst")) std::cerr << "Hinweis: --mirror wirkt nur zusammen mit --groups pst\n";
    std::string groups_text;
    for (const std::string& g : opt.groups) groups_text += (groups_text.empty() ? "" : ",") + g;
    std::cerr << params.size() << " Parameter (" << groups_text << "), " << g_threads << " Threads\n";

    // Fingerabdruck: Daten + Parameterliste (Gruppen, --freeze).
    uint64_t pfp = 1469598103934665603ULL;
    for (const Param& p : params) { for (unsigned char ch : p.name) { pfp ^= ch; pfp *= 1099511628211ULL; } }
    char pbuf[32];
    std::snprintf(pbuf, sizeof pbuf, "%08llx", static_cast<unsigned long long>(pfp & 0xffffffffULL));
    const std::string fingerprint = g_fingerprint + "-p" + std::to_string(params.size()) + "-" + pbuf;

    auto snapshot = [&] { std::vector<double> v(params.size()); for (size_t i = 0; i < params.size(); i++) v[i] = params[i].get(); return v; };
    auto apply = [&](const std::vector<double>& v) {
        for (size_t i = 0; i < params.size(); i++) params[i].set(v[i]);
        g_scores_dirty = true;
    };

    TunerState st = load_state(opt.weights_path);
    size_t step_idx = 0;
    int sweep = 1, accepted = 0;
    size_t next_param = 0;
    double K = 0.0;
    std::vector<double> start;
    bool resumed = false;

    if (st.valid && !opt.fresh && st.fingerprint == fingerprint && st.start.size() == params.size()) {
        auto it = std::find(opt.steps.begin(), opt.steps.end(), st.step);
        if (st.done) {
            std::printf("Das Tuning ist laut %s bereits abgeschlossen. Mit --fresh beginnst du von vorn.\n", opt.weights_path.c_str());
            return 0;
        }
        if (it != opt.steps.end()) {
            resumed = true;
            step_idx = static_cast<size_t>(it - opt.steps.begin());
            sweep = st.sweep; accepted = st.accepted; next_param = st.next_param; K = st.k;
            start = st.start;
            std::printf("Fortsetzung: Schritt %d, Durchlauf %d, Parameter %zu/%zu\n", st.step, sweep, next_param, params.size());
        } else {
            std::printf("Gespeicherte Schrittweite %d steht nicht in --steps -> Neustart.\n", st.step);
        }
    } else if (st.valid && !opt.fresh) {
        std::printf("Daten oder Parameter haben sich seit dem gespeicherten Fortschritt geaendert -> Neustart "
                    "(aktuelle Werte als Ausgangspunkt).\n");
    }

    // Beim Laden der Stellungen wurden mg_score/eg_score mit den damaligen Tabellen berechnet --
    // das passt zu den aktuell geladenen Werten. Ausnahme: --mirror hat die Tabellen oben eventuell
    // symmetrisiert, dann muessen die Summen neu berechnet werden.
    g_scores_dirty = opt.mirror && opt.groups.count("pst");
    if (!resumed) {
        start = snapshot();
        refresh_eval_tables();
        K = opt.fixed_k > 0.0 ? opt.fixed_k : fit_k();
    }

    auto persist = [&](int step, int sw, size_t next, int acc, int done) {
        TunerState s;
        s.fingerprint = fingerprint; s.k = K; s.step = step; s.sweep = sw; s.next_param = next;
        s.accepted = acc; s.done = done; s.start = start;
        if (!save_weights_file(opt.weights_path, serialize_state(s))) std::cerr << "WARNUNG: Speichern fehlgeschlagen\n";
    };

    double best = train_error(K);
    double start_val;
    {
        // Validierungsfehler der AUSGANGSwerte (fuer den Vergleich am Ende), auch nach Fortsetzung.
        std::vector<double> cur = snapshot();
        apply(start);
        start_val = val_error(K);
        apply(cur);
        prepare_eval();
    }
    std::printf("K = %.5f   Aktuell: Training %.8f   Validierung(Start) %.8f\n", K, best, start_val);
    std::fflush(stdout);
    if (!resumed) persist(opt.steps[0], 1, 0, 0, 0);

    auto t0 = std::chrono::steady_clock::now();
    auto elapsed = [&] { return static_cast<int>(std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count()); };

    for (; step_idx < opt.steps.size(); step_idx++, sweep = 1, accepted = 0, next_param = 0) {
        int step = opt.steps[step_idx];
        for (; sweep <= opt.max_sweeps; sweep++, accepted = 0, next_param = 0) {
            for (size_t pi = next_param; pi < params.size(); pi++) {
                Param& p = params[pi];
                double old = p.get();
                bool improved = false;
                for (int dir : {+1, -1}) {
                    double cand = std::min(p.hi, std::max(p.lo, old + dir * step));
                    if (cand == old) continue;
                    p.set(cand);
                    if (p.affects_scores) g_scores_dirty = true;
                    double e = train_error(K);
                    if (e < best - kMinImprovement) { best = e; improved = true; break; }
                    p.set(old);
                    if (p.affects_scores) g_scores_dirty = true;
                }
                if (improved) accepted++;
                // Nach JEDEM Parameter speichern: gewaehlte Werte und Fortschritt zusammen, atomar.
                persist(step, sweep, pi + 1, accepted, 0);
                if ((pi + 1) % 100 == 0 && pi + 1 < params.size()) {
                    std::printf("  Parameter %zu/%zu   Training %.8f   (%d s)\n", pi + 1, params.size(), best, elapsed());
                    std::fflush(stdout);
                }
            }
            std::printf("Schritt %d, Durchlauf %d: %d Aenderungen   Training %.8f   Validierung %.8f   (%d s)\n",
                        step, sweep, accepted, best, val_error(K), elapsed());
            std::fflush(stdout);
            if (accepted == 0) break;
        }
    }

    double final_val = val_error(K);
    std::printf("\nEnde: Training %.8f, Validierung %.8f (Start %.8f)\n", best, final_val, start_val);
    if (g_train_count < g_pos.size() && final_val >= start_val) {
        // Auf den ungesehenen Daten nicht besser geworden -> reine Ueberanpassung, Ausgangswerte zurueck.
        apply(start);
        prepare_eval();
        persist(opt.steps.back(), opt.max_sweeps, params.size(), 0, 1);
        std::printf("Validierung nicht verbessert -> urspruengliche Werte wiederhergestellt.\n");
        return 0;
    }
    persist(opt.steps.back(), opt.max_sweeps, params.size(), 0, 1);

    // Ausgabe: Gewichte und Material als Liste, Tabellen als 8x8-Raster.
    size_t changed = 0;
    std::printf("\n%-34s %8s   %8s\n", "Wert", "alt", "neu");
    for (size_t i = 0; i < params.size(); i++) {
        if (params[i].get() == start[i]) continue;
        changed++;
        if (params[i].name.rfind("PST_", 0) == 0) continue;   // Tabellen unten als Raster
        std::printf("%-34s %8.0f   %8.0f\n", params[i].name.c_str(), start[i], params[i].get());
    }
    std::printf("(%zu von %zu Werten veraendert)\n", changed, params.size());
    if (opt.groups.count("pst")) {
        static const char* const names[6] = {"PAWN", "KNIGHT", "BISHOP", "ROOK", "QUEEN", "KING"};
        for (int eg = 0; eg < 2; eg++)
            for (int pt = 0; pt < 6; pt++) {
                std::printf("\nPST_%s %s (Zeile oben = 8. Reihe)\n", eg ? "EG" : "MG", names[pt]);
                for (int r = 0; r < 8; r++) {
                    for (int f = 0; f < 8; f++) std::printf("%5d", eg ? EVAL_PST_EG[pt][r][f] : EVAL_PST_MG[pt][r][f]);
                    std::printf("\n");
                }
            }
    }
    std::printf("\nGespeichert in %s. Vor dem Einsatz per SPRT gegen die alte Version pruefen.\n", opt.weights_path.c_str());
    return 0;
}