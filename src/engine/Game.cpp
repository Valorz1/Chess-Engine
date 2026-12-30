#include "Game.h"

#include <algorithm>

#include "Notation.h"

namespace chess {

void Game::reset() {
    board_ = Board();
    record_.clear();
    refresh();
}

bool Game::loadFen(const std::string& fen) {
    if (!board_.loadFen(fen)) return false;
    record_.clear();
    refresh();
    return true;
}

// recomputes the legal moves and the status after the position changed.
void Game::refresh() {
    legal_ = board_.legalMoves();
    if (legal_.empty()) {
        status_ = board_.inCheck() ? GameStatus::Checkmate : GameStatus::Stalemate;
    } else if (board_.insufficientMaterial()) {
        status_ = GameStatus::InsufficientMaterial;
    } else if (board_.halfmoveClock() >= 100) {
        status_ = GameStatus::FiftyMoveRule;
    } else if (board_.repetitionCount() >= 3) {
        status_ = GameStatus::ThreefoldRepetition;
    } else {
        status_ = GameStatus::Ongoing;
    }
}

bool Game::play(const Move& move) {
    if (isOver()) return false;
    const auto it = std::find(legal_.begin(), legal_.end(), move);
    if (it == legal_.end()) return false;

    // use our own copy: it is certain to carry the right MoveKind.
    const Move legal = *it;
    Record entry;
    entry.move = legal;
    entry.san = moveToSan(board_, legal);
    if (legal.isCapture()) {
        entry.captured = legal.kind == MoveKind::EnPassant ? PieceType::Pawn
                                                           : board_.at(legal.to).type;
    }
    board_.makeMove(legal);
    refresh();
    record_.push_back(entry);
    return true;
}

bool Game::undo() {
    if (record_.empty()) return false;
    board_.undoMove();
    record_.pop_back();
    refresh();
    return true;
}

bool Game::flagFall() {
    if (isOver()) return false;
    // a player who runs out of time loses, unless the opponent has only a king
    // left and so could never have given checkmate.
    const Color opponent = opposite(board_.sideToMove());
    bool bareKing = true;
    for (int sq = 0; sq < 64; ++sq) {
        const Cell& c = board_.at(sq);
        if (!c.empty() && c.color == opponent && c.type != PieceType::King) bareKing = false;
    }
    status_ = bareKing ? GameStatus::TimeoutDraw : GameStatus::Timeout;
    return true;
}

std::vector<PieceType> Game::capturedBy(Color by) const {
    std::vector<PieceType> pieces;
    // white made the even-numbered moves, unless the game was set up from a
    // position with black to move.
    const bool sameAsNow = record_.size() % 2 == 0;
    Color mover = sameAsNow ? board_.sideToMove() : opposite(board_.sideToMove());
    for (const Record& r : record_) {
        if (mover == by && r.captured != PieceType::None) pieces.push_back(r.captured);
        mover = opposite(mover);
    }
    std::sort(pieces.begin(), pieces.end(),
              [](PieceType a, PieceType b) { return index(a) > index(b); });
    return pieces;
}

int Game::materialBalance() const {
    static constexpr int points[] = {0, 1, 3, 3, 5, 9, 0};
    int total = 0;
    for (int sq = 0; sq < 64; ++sq) {
        const Cell& c = board_.at(sq);
        total += c.color == Color::White ? points[index(c.type)] : -points[index(c.type)];
    }
    return total;
}

}  // namespace chess
