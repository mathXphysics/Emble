#include "board.h"
#include "attacks.h"
#include "magic.h"
#include "zobrist.h"
#include "weights.h"
#include "moves.h"
#include "engine.h"
#include <iostream>
#include <chrono>
#include <cstdlib>
static const char* FENS[] = {
 "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1",
 "r1bqk2r/pppp1ppp/2n2n2/2b1p3/2B1P3/2P2N2/PP1P1PPP/RNBQK2R w KQkq - 1 5",
 "r1bqkb1r/1ppp1ppp/p1n2n2/4p3/B3P3/5N2/PPPP1PPP/RNBQ1RK1 b kq - 3 5",
 "r1b1k2r/pp2nppp/2n1p3/q1ppP3/3P4/P1P2N2/2P1BPPP/R1BQK2R w KQkq - 5 9",
 "r1bq1rk1/ppp1npbp/3p1np1/3Pp3/2P1P3/2N2N2/PP2BPPP/R1BQ1RK1 w - - 1 9",
 "r1bq1rk1/pp2ppbp/2n2np1/3p4/3NP3/2N1BP2/PPPQ2PP/2KR1B1R w - - 0 10",
 "rnbqk2r/ppp2p1p/3b1n2/3PN3/2B2ppP/8/PPPP2P1/RNBQK2R w KQkq - 1 8",
 "8/5k2/4p3/4P3/8/5K2/6P1/8 w - - 0 1",
 "8/1K1k4/8/8/8/8/1p6/1R6 w - - 0 1",
 "8/8/4k3/8/8/3QK3/8/6q1 w - - 0 1",
 "r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R w KQkq - 0 1",
 "r2q1rk1/ppp1bppp/2n2n2/3p4/3P4/2N1BN2/PPP1BPPP/2RQ1RK1 w - - 0 1",
};
int main(int argc, char** argv) {
    int depth = argc > 1 ? atoi(argv[1]) : 8;
    init_attack_tables(); init_magic_bitboards(); init_pext_bitboards();
    init_zobrist(); init_weights(); init_eval_tables(); init_search(); if (getenv("NOPEXT")) USE_PEXT = false;
    int64_t tn = 0; double tt = 0;
    for (const char* f : FENS) {
        reset_position_state();
        Board b(f);
        auto t0 = std::chrono::steady_clock::now();
        uint32_t m = choose_move_iterative(b, b.side_to_move, depth, 1e9, nullptr);
        double s = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
        tn += NODE_COUNT; tt += s;
        std::cout << "move=" << mv_from(m) << "-" << mv_to(m) << " nodes=" << NODE_COUNT << " t=" << s << "\n";
    }
    std::cout << "TOTAL nodes=" << tn << " time=" << tt << " nps=" << (long)(tn / tt) << "\n";
}
