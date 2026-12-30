// Game.h - one game of chess from first move to result: move record, undo,
// captured pieces and end-of-game rules.
#pragma once

#include <string>
#include <vector>

#include "Board.h"

namespace chess {

enum class GameStatus {
    Ongoing,
    Checkmate,
    Stalemate,
    InsufficientMaterial,
    FiftyMoveRule,
    ThreefoldRepetition,
    Timeout,      // the side to move ran out of time and lost
    TimeoutDraw   // it ran out of time, but the opponent has only a king
};

class Game {
public:
    struct Record {
        Move move;
        std::string san;  // standard Algebraic Notation, e.g. "Nxe5+"
        PieceType captured = PieceType::None;
    };

    Game() { refresh(); }

    void reset();
    bool loadFen(const std::string& fen);

    const Board& board() const { return board_; }
    const std::vector<Record>& record() const { return record_; }
    const MoveList& legalMoves() const { return legal_; }

    GameStatus status() const { return status_; }
    bool isOver() const { return status_ != GameStatus::Ongoing; }
    bool isWon() const { return status_ == GameStatus::Checkmate || status_ == GameStatus::Timeout; }
    // only meaningful if isWon().
    Color winner() const { return opposite(board_.sideToMove()); }

    // plays the move if it is legal; returns false and does nothing otherwise.
    bool play(const Move& move);
    bool undo();
    // Ends the game because the side to move has no time left.
    bool flagFall();

    // the pieces `by` has captured, most valuable first.
    std::vector<PieceType> capturedBy(Color by) const;
    // Material on the board in pawns, White minus Black.
    int materialBalance() const;

private:
    void refresh();

    Board board_;
    MoveList legal_;
    GameStatus status_ = GameStatus::Ongoing;
    std::vector<Record> record_;
};

}  // namespace chess
