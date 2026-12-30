// evaluator.h - judges a position without looking ahead.
#pragma once

#include "../engine/Board.h"

namespace chess {

class Evaluator {
public:
    // score in centipawns from the point of view of the side to move:
    // +100 means "about one pawn better off".
    int evaluate(const Board& board) const;
};

}  // namespace chess
