// AiPlayer.h - the computer opponent.
#pragma once

#include <optional>

#include "BackgroundTask.h"
#include "Search.h"

namespace chess {

class AiPlayer {
public:
    void setDifficulty(Difficulty d) { difficulty_ = d; }

    bool isThinking() const { return task_.running(); }
    // On the clock, secondsLeft makes the AI hurry when time gets short.
    void startThinking(const Board& board, std::optional<double> secondsLeft = std::nullopt);
    std::optional<Move> poll();
    void cancel() { task_.cancel(); }

private:
    Search search_;
    Difficulty difficulty_ = Difficulty::Medium;
    BackgroundTask<SearchResult> task_;  // last, so it stops before search_ goes
};

}  // namespace chess
