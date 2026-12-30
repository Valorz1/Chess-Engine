#include "Notation.h"

#include "Piece.h"

namespace chess {

std::string moveToSan(Board board, const Move& move) {
    std::string san;
    const PieceType type = board.at(move.from).type;

    if (move.kind == MoveKind::Castle) {
        san = move.to > move.from ? "O-O" : "O-O-O";
    } else {
        if (type == PieceType::Pawn) {
            if (move.isCapture()) san += static_cast<char>('a' + fileOf(move.from));
        } else {
            san += Piece::of(type).letter();
            // if another piece of this kind can reach the same square, say which
            // one is meant: by file if that is enough, else by rank, else by both.
            bool ambiguous = false, sameFile = false, sameRank = false;
            for (const Move& other : board.legalMoves()) {
                if (other.to != move.to || other.from == move.from) continue;
                if (board.at(other.from).type != type) continue;
                ambiguous = true;
                sameFile |= fileOf(other.from) == fileOf(move.from);
                sameRank |= rankOf(other.from) == rankOf(move.from);
            }
            if (ambiguous) {
                const std::string from = squareName(move.from);
                if (!sameFile) san += from[0];
                else if (!sameRank) san += from[1];
                else san += from;
            }
        }
        if (move.isCapture()) san += 'x';
        san += squareName(move.to);
        if (move.promotion != PieceType::None) {
            san += '=';
            san += Piece::of(move.promotion).letter();
        }
    }

    board.makeMove(move);
    if (board.inCheck()) san += board.hasLegalMove() ? '+' : '#';
    return san;
}

}  // namespace chess
