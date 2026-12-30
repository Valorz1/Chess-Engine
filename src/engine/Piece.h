// Piece.h - the piece class hierarchy.
//
// each class knows how its kind of piece moves. The objects hold no state
// (position and colour live on the Board), so one shared instance of each
// class is enough. This is the "flyweight" pattern.
#pragma once

#include "Types.h"

namespace chess {

class Board;

class Piece {
public:
    virtual ~Piece() = default;

    virtual PieceType type() const = 0;
    virtual char letter() const = 0;   // 'P', 'N', 'B', 'R', 'Q', 'K'
    virtual int value() const = 0;     // in centipawns (a pawn is 100)

    // adds every move the piece on `from` can make by its own movement rules.
    // the result is "pseudo-legal": it may leave the king in check, which
    // board::legalMoves() filters out. With capturesOnly, only captures and
    // promotions are added.
    virtual void generateMoves(const Board& board, int from, MoveList& out,
                               bool capturesOnly) const = 0;

    // The shared instance for a piece type (must not be None).
    static const Piece& of(PieceType type);

protected:
    // adds the move if the target is on the board and not a friendly piece.
    // returns true if the target square was empty, so a slide may continue.
    static bool tryStep(const Board& board, int from, int file, int rank, MoveList& out,
                        bool capturesOnly);
};

// bishop, rook and queen all slide along lines; only the directions differ.
class SlidingPiece : public Piece {
protected:
    static void slide(const Board& board, int from, int df, int dr, MoveList& out,
                      bool capturesOnly);
    static void slideDiagonals(const Board& board, int from, MoveList& out, bool capturesOnly);
    static void slideStraights(const Board& board, int from, MoveList& out, bool capturesOnly);
};

class Pawn final : public Piece {
public:
    PieceType type() const override { return PieceType::Pawn; }
    char letter() const override { return 'P'; }
    int value() const override { return 100; }
    void generateMoves(const Board&, int from, MoveList&, bool capturesOnly) const override;
};

class Knight final : public Piece {
public:
    PieceType type() const override { return PieceType::Knight; }
    char letter() const override { return 'N'; }
    int value() const override { return 320; }
    void generateMoves(const Board&, int from, MoveList&, bool capturesOnly) const override;
};

class Bishop final : public SlidingPiece {
public:
    PieceType type() const override { return PieceType::Bishop; }
    char letter() const override { return 'B'; }
    int value() const override { return 330; }
    void generateMoves(const Board&, int from, MoveList&, bool capturesOnly) const override;
};

class Rook final : public SlidingPiece {
public:
    PieceType type() const override { return PieceType::Rook; }
    char letter() const override { return 'R'; }
    int value() const override { return 500; }
    void generateMoves(const Board&, int from, MoveList&, bool capturesOnly) const override;
};

class Queen final : public SlidingPiece {
public:
    PieceType type() const override { return PieceType::Queen; }
    char letter() const override { return 'Q'; }
    int value() const override { return 950; }
    void generateMoves(const Board&, int from, MoveList&, bool capturesOnly) const override;
};

class King final : public Piece {
public:
    PieceType type() const override { return PieceType::King; }
    char letter() const override { return 'K'; }
    int value() const override { return 0; }  // never captured, so never counted
    void generateMoves(const Board&, int from, MoveList&, bool capturesOnly) const override;
};

}  // namespace chess
