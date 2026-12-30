// GameReview.h - judges every move of a finished game, for both sides.
#pragma once

#include <array>
#include <atomic>
#include <vector>

#include "Coach.h"

namespace chess {

struct GameReport {
    std::vector<SearchResult> studies;  // best play in each position; one more than moves
    std::vector<int> whiteScores;       // the value of each position, for White
    std::vector<Review> moves;
    // Per side, by index(Color).
    std::array<double, 2> accuracy{};
    std::array<std::array<int, kGradeCount>, 2> counts{};
};

// `positions` holds the position before each move, and the final one. `progress`
// rises from 0 to 1. The work is shared among several threads.
GameReport reviewGame(const std::vector<Board>& positions, const std::vector<Move>& moves,
                      const std::atomic<bool>& stop, std::atomic<float>& progress);

// All positions of a game, from the first to the current one.
std::vector<Board> positionsOf(Board current);

}  // namespace chess
