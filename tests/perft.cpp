// perft.cpp - checks the rules by counting every line of play to a fixed depth
// and comparing with the published counts:
// https://www.chessprogramming.org/Perft_Results
#include <cstdio>

#include "../src/engine/Board.h"

static long long perft(chess::Board& board, int depth) {
    if (depth == 0) return 1;
    long long count = 0;
    for (const chess::Move& move : board.legalMoves()) {
        board.makeMove(move);
        count += perft(board, depth - 1);
        board.undoMove();
    }
    return count;
}

int main() {
    const struct {
        const char* name;
        const char* fen;
        int depth;
        long long expected;
    } tests[] = {
        {"start position", "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1", 5, 4865609},
        {"castling and pins", "r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R w KQkq - 0 1", 4, 4085603},
        {"en passant", "8/2p5/3p4/KP5r/1R3p1k/8/4P1P1/8 w - - 0 1", 5, 674624},
        {"promotion, white", "r3k2r/Pppp1ppp/1b3nbN/nP6/BBP1P3/q4N2/Pp1P2PP/R2Q1RK1 w kq - 0 1", 4, 422333},
        {"promotion, black", "r2q1rk1/pP1p2pp/Q4n2/bbp1p3/Np6/1B3NBn/pPPP1PPP/R3K2R b KQ - 0 1", 4, 422333},
        {"promotion with check", "rnbq1k1r/pp1Pbppp/2p5/8/2B5/8/PPP1NnPP/RNBQK2R w KQ - 1 8", 4, 2103487},
        {"middlegame", "r4rk1/1pp1qppp/p1np1n2/2b1p1B1/2B1P1b1/P1NP1N2/1PP1QPPP/R4RK1 w - - 0 10", 4, 3894594},
    };

    int failures = 0;
    for (const auto& test : tests) {
        chess::Board board;
        const bool loaded = board.loadFen(test.fen);
        const std::uint64_t key = board.key();
        const long long count = loaded ? perft(board, test.depth) : -1;
        // undoing every move must also bring back the exact starting position.
        const bool ok = count == test.expected && board.toFen() == test.fen && board.key() == key;
        if (!ok) ++failures;
        std::printf("%s  %s, depth %d: %lld (expected %lld)\n", ok ? "ok  " : "FAIL", test.name,
                    test.depth, count, test.expected);
    }
    return failures ? 1 : 0;
}
