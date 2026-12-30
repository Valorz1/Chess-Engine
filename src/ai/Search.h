// Search.h - the "thinking" part of the AI: alpha-beta search.
#pragma once

#include <atomic>
#include <chrono>
#include <random>
#include <vector>

#include "../engine/Board.h"
#include "Evaluator.h"
#include "OpeningBook.h"

namespace chess {

enum class Difficulty { Easy, Medium, Hard };

struct SearchSettings {
    int maxDepth;       // how many half-moves to look ahead
    int timeLimitMs;    // stop after this long and use the best move so far
    int carelessness;   // may pick a move up to this many centipawns worse
    bool useBook;
    bool analysis = false;  // always return a real score, even for forced moves
    Move exclude = {};      // ignore this move, to find out what the second best is

    static SearchSettings forDifficulty(Difficulty d);
};

struct SearchResult {
    Move move;
    int score = 0;  // centipawns, for the side to move
    int depth = 0;
    long long nodes = 0;
    std::vector<Move> line;  // the best play for both sides, starting with `move`
};

class Search {
public:
    Search();

    // Finds a move for the side to move. The board is a private copy. If `stop`
    // becomes true, returns at once with the best move known so far.
    SearchResult findBestMove(Board board, const SearchSettings& settings,
                              const std::atomic<bool>& stop);

    static constexpr int kMate = 100000;  // minus the number of plies to the mate
    static bool isMateScore(int score) { return score > kMate - 1000 || score < -kMate + 1000; }

private:
    enum class Bound : std::uint8_t { None, Exact, Lower, Upper };

    // Transposition table entry: what an earlier search learned of a position.
    struct Entry {
        std::uint64_t key = 0;
        Move move;
        std::int32_t score = 0;
        std::int8_t depth = 0;
        Bound bound = Bound::None;
    };

    static constexpr int kMaxPly = 100;

    int negamax(int depth, int alpha, int beta, int ply, bool allowNull);
    int quiescence(int alpha, int beta, int ply);
    int scoreMove(const Move& m, const Move& ttMove, int ply) const;
    void scoreMoves(const MoveList& moves, int* scores, const Move& ttMove, int ply) const;
    static void pickNext(MoveList& moves, int* scores, int from);
    SearchResult chooseCarelessMove(MoveList& moves, const SearchSettings& settings);
    bool outOfTime();
    std::vector<Move> mainLine(const Move& first);

    Entry& entryFor(std::uint64_t key) { return table_[key & (table_.size() - 1)]; }

    Evaluator evaluator_;
    OpeningBook book_;
    std::mt19937 rng_;
    std::vector<Entry> table_;

    // State of the search in progress.
    Board board_;
    Move killers_[kMaxPly + 1][2];
    int history_[2][64][64] = {};
    const std::atomic<bool>* stop_ = nullptr;
    std::chrono::steady_clock::time_point deadline_;
    bool aborted_ = false;
    long long nodes_ = 0;
};

}  // namespace chess
