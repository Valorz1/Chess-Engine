// ChessClock.h - thinking time for both players.
#pragma once

#include <array>
#include <string>
#include <vector>

#include "Types.h"

namespace chess {

struct TimeControl {
    int baseSeconds = 0;       // 0 means no clock
    int incrementSeconds = 0;  // added after every move

    bool enabled() const { return baseSeconds > 0; }
};

// knows nothing about real time: the caller reports how many seconds passed.
class ChessClock {
public:
    explicit ChessClock(TimeControl control) : control_(control) { reset(); }

    bool enabled() const { return control_.enabled(); }
    void reset();
    void run(Color side, double seconds);  // uses up time
    void moveMade(Color side);             // adds the increment
    void undoMove();                       // back to the times after the move before

    double remaining(Color side) const { return left_[index(side)]; }
    bool expired(Color side) const { return enabled() && remaining(side) <= 0; }

    // "9:05", or "8.4" when there are under ten seconds left.
    static std::string format(double seconds);

private:
    TimeControl control_;
    std::array<double, 2> left_{};
    std::vector<std::array<double, 2>> history_;  // times after each move
};

}  // namespace chess
