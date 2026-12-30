#include "Piece.h"

#include "Board.h"

namespace chess {

const Piece& Piece::of(PieceType type) {
    static const Pawn pawn;
    static const Knight knight;
    static const Bishop bishop;
    static const Rook rook;
    static const Queen queen;
    static const King king;
    static const Piece* const table[] = {&pawn, &pawn, &knight, &bishop, &rook, &queen, &king};
    return *table[index(type)];
}

bool Piece::tryStep(const Board& board, int from, int file, int rank, MoveList& out,
                    bool capturesOnly) {
    if (!onBoard(file, rank)) return false;
    const int to = makeSquare(file, rank);
    const Cell& target = board.at(to);

    Move move;
    move.from = static_cast<std::int8_t>(from);
    move.to = static_cast<std::int8_t>(to);

    if (target.empty()) {
        if (!capturesOnly) out.add(move);
        return true;
    }
    if (target.color != board.at(from).color) {
        move.kind = MoveKind::Capture;
        out.add(move);
    }
    return false;
}

// ---------------------------------------------------------------- sliders

void SlidingPiece::slide(const Board& board, int from, int df, int dr, MoveList& out,
                         bool capturesOnly) {
    int file = fileOf(from) + df;
    int rank = rankOf(from) + dr;
    while (tryStep(board, from, file, rank, out, capturesOnly)) {
        file += df;
        rank += dr;
    }
}

void SlidingPiece::slideDiagonals(const Board& board, int from, MoveList& out, bool capturesOnly) {
    slide(board, from, 1, 1, out, capturesOnly);
    slide(board, from, 1, -1, out, capturesOnly);
    slide(board, from, -1, 1, out, capturesOnly);
    slide(board, from, -1, -1, out, capturesOnly);
}

void SlidingPiece::slideStraights(const Board& board, int from, MoveList& out, bool capturesOnly) {
    slide(board, from, 1, 0, out, capturesOnly);
    slide(board, from, -1, 0, out, capturesOnly);
    slide(board, from, 0, 1, out, capturesOnly);
    slide(board, from, 0, -1, out, capturesOnly);
}

void Bishop::generateMoves(const Board& board, int from, MoveList& out, bool capturesOnly) const {
    slideDiagonals(board, from, out, capturesOnly);
}

void Rook::generateMoves(const Board& board, int from, MoveList& out, bool capturesOnly) const {
    slideStraights(board, from, out, capturesOnly);
}

void Queen::generateMoves(const Board& board, int from, MoveList& out, bool capturesOnly) const {
    slideDiagonals(board, from, out, capturesOnly);
    slideStraights(board, from, out, capturesOnly);
}

// ----------------------------------------------------------------- knight

void Knight::generateMoves(const Board& board, int from, MoveList& out, bool capturesOnly) const {
    static constexpr int jumps[8][2] = {{1, 2},   {2, 1},   {2, -1}, {1, -2},
                                        {-1, -2}, {-2, -1}, {-2, 1}, {-1, 2}};
    for (const auto& j : jumps) {
        tryStep(board, from, fileOf(from) + j[0], rankOf(from) + j[1], out, capturesOnly);
    }
}

// ------------------------------------------------------------------- pawn

void Pawn::generateMoves(const Board& board, int from, MoveList& out, bool capturesOnly) const {
    const Color us = board.at(from).color;
    const int forward = us == Color::White ? 1 : -1;
    const int startRank = us == Color::White ? 1 : 6;
    const int lastRank = us == Color::White ? 7 : 0;
    const int file = fileOf(from);
    const int rank = rankOf(from) + forward;
    if (!onBoard(file, rank)) return;

    const auto add = [&](int to, MoveKind kind) {
        Move move;
        move.from = static_cast<std::int8_t>(from);
        move.to = static_cast<std::int8_t>(to);
        move.kind = kind;
        if (rankOf(to) == lastRank) {
            for (PieceType p :
                 {PieceType::Queen, PieceType::Rook, PieceType::Bishop, PieceType::Knight}) {
                move.promotion = p;
                out.add(move);
            }
        } else {
            out.add(move);
        }
    };

    // Forward moves. A promotion counts as a "loud" move even without a capture.
    const int one = makeSquare(file, rank);
    if (board.at(one).empty()) {
        if (!capturesOnly || rank == lastRank) add(one, MoveKind::Quiet);
        if (!capturesOnly && rankOf(from) == startRank) {
            const int two = makeSquare(file, rank + forward);
            if (board.at(two).empty()) add(two, MoveKind::DoublePush);
        }
    }

    // Diagonal captures, including en passant.
    for (int df : {-1, 1}) {
        if (!onBoard(file + df, rank)) continue;
        const int to = makeSquare(file + df, rank);
        const Cell& target = board.at(to);
        if (!target.empty() && target.color != us) {
            add(to, MoveKind::Capture);
        } else if (to == board.enPassantSquare() && us == board.sideToMove()) {
            add(to, MoveKind::EnPassant);
        }
    }
}

// ------------------------------------------------------------------- king

void King::generateMoves(const Board& board, int from, MoveList& out, bool capturesOnly) const {
    for (int df = -1; df <= 1; ++df) {
        for (int dr = -1; dr <= 1; ++dr) {
            if (df == 0 && dr == 0) continue;
            tryStep(board, from, fileOf(from) + df, rankOf(from) + dr, out, capturesOnly);
        }
    }
    if (capturesOnly) return;

    // Castling: the right must remain, the squares between must be empty, and
    // the king may not start on, cross, or land on an attacked square. (The
    // landing square is covered by the general "king not in check" filter.)
    const Color us = board.at(from).color;
    const Color them = opposite(us);
    const bool kingSide = board.canCastle(us, true);
    const bool queenSide = board.canCastle(us, false);
    if ((!kingSide && !queenSide) || board.isAttacked(from, them)) return;

    Move move;
    move.from = static_cast<std::int8_t>(from);
    move.kind = MoveKind::Castle;

    if (kingSide && board.at(from + 1).empty() && board.at(from + 2).empty() &&
        !board.isAttacked(from + 1, them)) {
        move.to = static_cast<std::int8_t>(from + 2);
        out.add(move);
    }
    if (queenSide && board.at(from - 1).empty() && board.at(from - 2).empty() &&
        board.at(from - 3).empty() && !board.isAttacked(from - 1, them)) {
        move.to = static_cast<std::int8_t>(from - 2);
        out.add(move);
    }
}

}  // namespace chess
