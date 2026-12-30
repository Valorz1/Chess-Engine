#include "OpeningBook.h"

#include <algorithm>
#include <sstream>
#include <string>

namespace chess {

namespace {

struct Line {
    const char* name;
    std::size_t namedAfter;  // the opening gets its name after this many half-moves
    const char* moves;
};

const Line kLines[] = {
    {"Italian Game", 5,
     "e2e4 e7e5 g1f3 b8c6 f1c4 f8c5 c2c3 g8f6 d2d3 d7d6"},
    {"Italian Game", 5,
     "e2e4 e7e5 g1f3 b8c6 f1c4 g8f6 d2d3 f8c5 c2c3 d7d6"},
    {"Ruy Lopez", 5,
     "e2e4 e7e5 g1f3 b8c6 f1b5 a7a6 b5a4 g8f6 e1g1 f8e7 f1e1 b7b5 a4b3 d7d6"},
    {"Ruy Lopez", 5,
     "e2e4 e7e5 g1f3 b8c6 f1b5 g8f6 e1g1 f6e4 d2d4 e4d6"},
    {"Scotch Game", 5,
     "e2e4 e7e5 g1f3 b8c6 d2d4 e5d4 f3d4 g8f6 d4c6 b7c6"},
    {"Petrov Defence", 4,
     "e2e4 e7e5 g1f3 g8f6 f3e5 d7d6 e5f3 f6e4 d2d4 d6d5"},
    {"Sicilian Defence", 2,
     "e2e4 c7c5 g1f3 d7d6 d2d4 c5d4 f3d4 g8f6 b1c3 a7a6"},
    {"Sicilian Defence", 2,
     "e2e4 c7c5 g1f3 b8c6 d2d4 c5d4 f3d4 g8f6 b1c3 e7e5 d4b5 d7d6"},
    {"Sicilian Defence", 2,
     "e2e4 c7c5 g1f3 e7e6 d2d4 c5d4 f3d4 a7a6"},
    {"French Defence", 2,
     "e2e4 e7e6 d2d4 d7d5 b1c3 g8f6 c1g5 f8e7"},
    {"French Defence", 2,
     "e2e4 e7e6 d2d4 d7d5 e4e5 c7c5 c2c3 b8c6 g1f3 d8b6"},
    {"Caro-Kann Defence", 2,
     "e2e4 c7c6 d2d4 d7d5 b1c3 d5e4 c3e4 c8f5 e4g3 f5g6"},
    {"Caro-Kann Defence", 2,
     "e2e4 c7c6 d2d4 d7d5 e4e5 c8f5 g1f3 e7e6 f1e2 c6c5"},
    {"Queen's Gambit Declined", 4,
     "d2d4 d7d5 c2c4 e7e6 b1c3 g8f6 c1g5 f8e7 e2e3 e8g8"},
    {"Slav Defence", 4,
     "d2d4 d7d5 c2c4 c7c6 g1f3 g8f6 b1c3 d5c4 a2a4 c8f5"},
    {"Queen's Gambit Accepted", 4,
     "d2d4 d7d5 c2c4 d5c4 g1f3 g8f6 e2e3 e7e6 f1c4 c7c5"},
    {"London System", 5,
     "d2d4 d7d5 g1f3 g8f6 c1f4 c7c5 e2e3 b8c6"},
    {"King's Indian Defence", 6,
     "d2d4 g8f6 c2c4 g7g6 b1c3 f8g7 e2e4 d7d6 g1f3 e8g8"},
    {"Nimzo-Indian Defence", 6,
     "d2d4 g8f6 c2c4 e7e6 b1c3 f8b4 e2e3 e8g8 f1d3 d7d5"},
    {"Queen's Indian Defence", 6,
     "d2d4 g8f6 c2c4 e7e6 g1f3 b7b6 g2g3 c8b7 f1g2 f8e7"},
    {"English Opening", 1,
     "c2c4 e7e5 b1c3 g8f6 g1f3 b8c6 g2g3 d7d5 c4d5 f6d5"},
    {"Reti Opening", 1,
     "g1f3 d7d5 g2g3 g8f6 f1g2 e7e6 e1g1 f8e7 d2d3 e8g8"},
};

}  // namespace

OpeningBook::OpeningBook() {
    for (const Line& line : kLines) {
        Board board;
        std::istringstream words(line.moves);
        std::string word;
        std::size_t played = 0;
        while (words >> word) {
            const MoveList legal = board.legalMoves();
            const auto it = std::find_if(legal.begin(), legal.end(),
                                         [&](const Move& m) { return m.toUci() == word; });
            if (it == legal.end()) break;  // a typo above cannot cause an illegal move
            auto& known = moves_[board.key()];
            if (std::find(known.begin(), known.end(), *it) == known.end()) known.push_back(*it);
            board.makeMove(*it);
            if (++played == line.namedAfter) names_[board.key()] = line.name;
        }
    }
}

std::vector<Move> OpeningBook::movesFor(const Board& board) const {
    const auto it = moves_.find(board.key());
    return it == moves_.end() ? std::vector<Move>{} : it->second;
}

std::string OpeningBook::nameOf(const Board& board) const {
    const auto it = names_.find(board.key());
    return it == names_.end() ? std::string{} : it->second;
}

}  // namespace chess
