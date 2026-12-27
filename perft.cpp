#include "board.h"
#include "attacks.h"
#include "magic.h"
#include "zobrist.h"
#include "weights.h"
#include "moves.h"
#include "engine.h"
#include <iostream>
#include <chrono>
#include <cstring>
static uint64_t perft(Board& b, int d) {
    MoveList ml = generate_legal_moves(b);
    if (d == 1) return ml.size();
    uint64_t n = 0;
    for (uint32_t m : ml) { make_move(b, m); n += perft(b, d - 1); unmake_move(b); }
    return n;
}
struct T { const char* fen; int depth; uint64_t exp; };
int main(int argc, char** argv) {
    init_attack_tables(); init_magic_bitboards(); init_pext_bitboards();
    init_zobrist(); init_weights(); init_eval_tables(); init_search();
    if (argc > 1 && !strcmp(argv[1], "nopext")) USE_PEXT = false;
    T tests[] = {
        {"rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1", 5, 4865609ULL},
        {"r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R w KQkq - 0 1", 4, 4085603ULL},
        {"8/2p5/3p4/KP5r/1R3p1k/8/4P1P1/8 w - - 0 1", 5, 674624ULL},
        {"r3k2r/Pppp1ppp/1b3nbN/nP6/BBP1P3/q4N2/Pp1P2PP/R2Q1RK1 w kq - 0 1", 4, 422333ULL},
        {"rnbq1k1r/pp1Pbppp/2p5/8/2B5/8/PPP1NnPP/RNBQK2R w KQ - 1 8", 4, 2103487ULL},
        {"r4rk1/1pp1qppp/p1np1n2/2b1p1B1/2B1P1b1/P1NP1N2/1PP1QPPP/R4RK1 w - - 0 10", 4, 3894594ULL},
    };
    bool allok = true; uint64_t total = 0;
    auto t0 = std::chrono::steady_clock::now();
    for (auto& t : tests) {
        Board b(t.fen);
        uint64_t r = perft(b, t.depth); total += r;
        bool ok = (r == t.exp); allok &= ok;
        std::cout << (ok ? "OK   " : "FAIL ") << r << " (erwartet " << t.exp << ")\n";
    }
    double s = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
    std::cout << (allok ? "PERFT ALLE OK" : "PERFT FEHLER") << "  " << total << " Knoten in " << s << "s = " << (long)(total / s) << " nps\n";
    return allok ? 0 : 1;
}
