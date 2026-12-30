// Notation.h - writing moves the way chess books do.
#pragma once

#include <string>

#include "Board.h"

namespace chess {

// standard Algebraic Notation for a legal move, e.g. "Nxe5+" or "O-O".
// The board is the position before the move; it is a private copy.
std::string moveToSan(Board board, const Move& move);

}  // namespace chess
