#pragma once
// Board.h - a chess position plus everything needed to make and take back moves.
#pragma once

#include <array>
#include <string>
#include <vector>

#include "Types.h"

namespace chess {

class Board {
public:
    Board();  // the normal starting position

    // Forsyth-Edwards Notation, the standard text format for a position.
    // loadFen returns false and leaves the board unchanged if the text is bad.
    bool loadFen(const std::string& fen);
    std::string toFen() const;

    const Cell& at(int sq) const { return cells_[sq]; }
    Color sideToMove() const { return side_; }
    int enPassantSquare() const { return enPassant_; }
    int kingSquare(Color c) const { return king_[index(c)]; }
    bool canCastle(Color c, bool kingSide) const { return castling_ & castleBit(c, kingSide); }
    int halfmoveClock() const { return halfmoves_; }
    int fullmoveNumber() const { return fullmoves_; }
    // The move that led here, or an empty Move if there is none on record.
    Move lastMove() const { return history_.empty() ? Move{} : history_.back().move; }

    bool isAttacked(int sq, Color by) const;
    bool inCheck() const { return isAttacked(kingSquare(side_), opposite(side_)); }

    void pseudoLegalMoves(MoveList& out, bool capturesOnly = false) const;
    MoveList legalMoves();
    bool hasLegalMove();

    // makeMove expects a pseudo-legal move. undoMove reverts the latest one.
    void makeMove(const Move& move);
    void undoMove();
    // true if the side that just moved left its own king in check.
    bool leftKingInCheck() const { return isAttacked(kingSquare(opposite(side_)), side_); }

    // "Pass the turn", used by the AI's null-move pruning.
    void makeNullMove();
    void undoNullMove() { restoreState(); }

    // 64-bit Zobrist hash: equal positions always have equal keys.
    std::uint64_t key() const { return key_; }
    // how many times the current position has occurred, including now.
    int repetitionCount() const;
    // true if neither side has enough material to ever give checkmate.
    bool insufficientMaterial() const;

private:
    // what a move destroys, saved so that it can be undone.
    struct State {
        Move move;
        Cell captured;
        std::uint8_t castling;
        std::int8_t enPassant;
        int halfmoves;
        std::uint64_t key;
    };

    static std::uint8_t castleBit(Color c, bool kingSide) {
        return static_cast<std::uint8_t>((kingSide ? 1 : 2) << (2 * index(c)));
    }

    void put(int sq, Cell cell);
    void remove(int sq);
    void setEnPassant(int sq);
    void setCastling(std::uint8_t rights);
    bool enPassantIsPlayable(int epSquare);
    void saveState(const Move& move, Cell captured);
    void restoreState();
    std::uint64_t computeKey() const;

    std::array<Cell, 64> cells_{};
    std::array<int, 2> king_{};
    Color side_ = Color::White;
    std::uint8_t castling_ = 0;
    std::int8_t enPassant_ = kNoSquare;
    int halfmoves_ = 0;  // since the last capture or pawn move
    int fullmoves_ = 1;
    std::uint64_t key_ = 0;
    std::vector<State> history_;
};

}  // namespace chess
