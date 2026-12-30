// OpeningBook.h - a few well-known openings, so the AI's games vary.
#pragma once

#include <string>
#include <unordered_map>
#include <vector>

#include "../engine/Board.h"

namespace chess {

class OpeningBook {
public:
    OpeningBook();
    // Book moves for this position; empty if it is not in the book.
    std::vector<Move> movesFor(const Board& board) const;

    // The opening that this exact position gives its name to, or "".
    std::string nameOf(const Board& board) const;

private:
    // Hash table from position key to the moves the book knows there.
    std::unordered_map<std::uint64_t, std::vector<Move>> moves_;
    std::unordered_map<std::uint64_t, std::string> names_;
};

}  // namespace chess
