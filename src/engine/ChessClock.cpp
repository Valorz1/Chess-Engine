#include "ChessClock.h"

#include <algorithm>
#include <cmath>

namespace chess {

void ChessClock::reset() {
    left_.fill(control_.baseSeconds);
    history_.clear();
}

void ChessClock::run(Color side, double seconds) {
    if (enabled()) left_[index(side)] = std::max(0.0, left_[index(side)] - seconds);
}

void ChessClock::moveMade(Color side) {
    left_[index(side)] += control_.incrementSeconds;
    history_.push_back(left_);
}

void ChessClock::undoMove() {
    if (history_.empty()) return;
    history_.pop_back();
    if (history_.empty()) left_.fill(control_.baseSeconds);
    else left_ = history_.back();
}

std::string ChessClock::format(double seconds) {
    if (seconds < 10) {
        // round up, so that "0.0" is shown only when time is really gone.
        const int tenths = std::min(99, static_cast<int>(std::ceil(std::max(0.0, seconds) * 10)));
        return std::to_string(tenths / 10) + "." + std::to_string(tenths % 10);
    }
    const int whole = static_cast<int>(std::ceil(seconds));
    const std::string s = std::to_string(whole % 60);
    return std::to_string(whole / 60) + (s.size() < 2 ? ":0" : ":") + s;
}

}  // namespace chess
