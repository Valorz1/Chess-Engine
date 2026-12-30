#include "AiPlayer.h"

#include <algorithm>

namespace chess {

void AiPlayer::startThinking(const Board& board, std::optional<double> secondsLeft) {
    task_.cancel();
    SearchSettings settings = SearchSettings::forDifficulty(difficulty_);
    if (secondsLeft) 
    {
        // plan for about 30 more moves.
        const int share = static_cast<int>(*secondsLeft * 1000 / 30);
        settings.timeLimitMs = std::max(20, std::min(settings.timeLimitMs, share));
    }
    // the board is copied into the job, so the threads share no position data.
    task_.start([this, board, settings](const std::atomic<bool>& stop) {
        return search_.findBestMove(board, settings, stop);
    });
}
std::optional<Move> AiPlayer::poll(){
    if(const auto result = task_.poll()) 
    return result->move;
    return std::nullopt;
}

} //namespace chess   