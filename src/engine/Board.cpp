#include "Board.h"

#include <cctype>
#include <random>
#include <sstream>

#include "Piece.h"

namespace chess {

namespace {

const char* const kStartFen = "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1";

// random numbers for Zobrist hashing. XOR-ing the numbers of everything that is
// true about a position gives a key that is cheap to update move by move.
struct Zobrist {
    std::uint64_t piece[2][7][64];
    std::uint64_t castling[16];
    std::uint64_t enPassantFile[8];
    std::uint64_t blackToMove;

    Zobrist() {
        std::mt19937_64 rng(20240607);  // fixed seed: same keys on every run
        for (auto& color : piece)
            for (auto& type : color)
                for (auto& sq : type) sq = rng();
        for (auto& c : castling) c = rng();
        for (auto& f : enPassantFile) f = rng();
        blackToMove = rng();
    }
};

const Zobrist& zobrist() {
    static const Zobrist z;
    return z;
}

PieceType typeFromLetter(char c) {
    switch (std::toupper(static_cast<unsigned char>(c))) {
        case 'P': return PieceType::Pawn;
        case 'N': return PieceType::Knight;
        case 'B': return PieceType::Bishop;
        case 'R': return PieceType::Rook;
        case 'Q': return PieceType::Queen;
        case 'K': return PieceType::King;
        default: return PieceType::None;
    }
}

}  // namespace

Board::Board() {
    history_.reserve(512);
    loadFen(kStartFen);
}

// -------------------------------------------------------------------- FEN

bool Board::loadFen(const std::string& fen) {
    std::istringstream in(fen);
    std::string placement, side, castling, ep;
    int halfmoves = 0, fullmoves = 1;
    if (!(in >> placement >> side >> castling >> ep)) return false;
    if (!(in >> halfmoves >> fullmoves)) {
        halfmoves = 0;
        fullmoves = 1;
    }
    if ((side != "w" && side != "b") || halfmoves < 0 || fullmoves < 1) return false;

    std::array<Cell, 64> cells{};
    int kings[2] = {0, 0};
    std::array<int, 2> kingSquares{};
    int file = 0, rank = 7;
    for (char c : placement) {
        if (c == '/') {
            if (file != 8 || rank == 0) return false;
            file = 0;
            --rank;
        } else if (c >= '1' && c <= '8') {
            file += c - '0';
            if (file > 8) return false;
        } else {
            const PieceType type = typeFromLetter(c);
            if (type == PieceType::None || file > 7) return false;
            if (type == PieceType::Pawn && (rank == 0 || rank == 7)) return false;
            const Color color =
                std::isupper(static_cast<unsigned char>(c)) ? Color::White : Color::Black;
            const int sq = makeSquare(file, rank);
            cells[sq] = {type, color};
            if (type == PieceType::King) {
                ++kings[index(color)];
                kingSquares[index(color)] = sq;
            }
            ++file;
        }
    }
    if (rank != 0 || file != 8 || kings[0] != 1 || kings[1] != 1) return false;

    // everything parsed: only now touch the board.
    Board next(*this);
    next.cells_ = cells;
    next.king_ = kingSquares;
    next.side_ = side == "w" ? Color::White : Color::Black;
    next.halfmoves_ = halfmoves;
    next.fullmoves_ = fullmoves;
    next.enPassant_ = kNoSquare;
    next.history_.clear();

    // Keep a castling right only if the king and rook really are at home.
    next.castling_ = 0;
    for (char c : castling) {
        const Color color = std::isupper(static_cast<unsigned char>(c)) ? Color::White : Color::Black;
        const bool kingSide = std::toupper(static_cast<unsigned char>(c)) == 'K';
        if (!kingSide && std::toupper(static_cast<unsigned char>(c)) != 'Q') continue;
        const int home = color == Color::White ? 0 : 56;
        if (cells[home + 4].is(PieceType::King, color) &&
            cells[home + (kingSide ? 7 : 0)].is(PieceType::Rook, color)) {
            next.castling_ |= castleBit(color, kingSide);
        }
    }

    // the side that is not on move may not be in check.
    if (next.leftKingInCheck()) return false;

    if (ep.size() == 2 && ep[0] >= 'a' && ep[0] <= 'h' && ep[1] == (side == "w" ? '6' : '3')) {
        const int sq = makeSquare(ep[0] - 'a', ep[1] - '1');
        const int pawn = sq + (next.side_ == Color::White ? -8 : 8);
        if (cells[sq].empty() && cells[pawn].is(PieceType::Pawn, opposite(next.side_)) &&
            next.enPassantIsPlayable(sq)) {
            next.enPassant_ = static_cast<std::int8_t>(sq);
        }
    }
    next.key_ = next.computeKey();
    *this = next;
    return true;
}

std::string Board::toFen() const {
    std::ostringstream out;
    for (int rank = 7; rank >= 0; --rank) {
        int empty = 0;
        for (int file = 0; file < 8; ++file) {
            const Cell& c = at(makeSquare(file, rank));
            if (c.empty()) {
                ++empty;
                continue;
            }
            if (empty) out << empty;
            empty = 0;
            const char letter = Piece::of(c.type).letter();
            out << (c.color == Color::White ? letter : static_cast<char>(std::tolower(letter)));
        }
        if (empty) out << empty;
        if (rank) out << '/';
    }
    out << (side_ == Color::White ? " w " : " b ");
    if (!castling_) out << '-';
    if (canCastle(Color::White, true)) out << 'K';
    if (canCastle(Color::White, false)) out << 'Q';
    if (canCastle(Color::Black, true)) out << 'k';
    if (canCastle(Color::Black, false)) out << 'q';
    out << ' ' << (enPassant_ == kNoSquare ? "-" : squareName(enPassant_));
    out << ' ' << halfmoves_ << ' ' << fullmoves_;
    return out.str();
}

// ---------------------------------------------------------------- attacks

// looks outward from the square: if a knight on `sq` could jump to an enemy
// knight, that knight attacks `sq`, and likewise for the other pieces.
bool Board::isAttacked(int sq, Color by) const {
    const int file = fileOf(sq), rank = rankOf(sq);

    // A white pawn attacks upward, so it would stand one rank below.
    const int pawnRank = rank + (by == Color::White ? -1 : 1);
    for (int df : {-1, 1}) {
        if (onBoard(file + df, pawnRank) &&
            at(makeSquare(file + df, pawnRank)).is(PieceType::Pawn, by))
            return true;
    }

    static constexpr int jumps[8][2] = {{1, 2},   {2, 1},   {2, -1}, {1, -2},
                                        {-1, -2}, {-2, -1}, {-2, 1}, {-1, 2}};
    for (const auto& j : jumps) {
        if (onBoard(file + j[0], rank + j[1]) &&
            at(makeSquare(file + j[0], rank + j[1])).is(PieceType::Knight, by))
            return true;
    }

    for (int df = -1; df <= 1; ++df) {
        for (int dr = -1; dr <= 1; ++dr) {
            if (df == 0 && dr == 0) continue;
            const PieceType slider = (df != 0 && dr != 0) ? PieceType::Bishop : PieceType::Rook;
            int f = file + df, r = rank + dr;
            for (int distance = 1; onBoard(f, r); ++distance, f += df, r += dr) {
                const Cell& c = at(makeSquare(f, r));
                if (c.empty()) continue;
                if (c.color == by && (c.type == slider || c.type == PieceType::Queen ||
                                      (distance == 1 && c.type == PieceType::King)))
                    return true;
                break;
            }
        }
    }
    return false;
}

// --------------------------------------------------------- move generation

void Board::pseudoLegalMoves(MoveList& out, bool capturesOnly) const {
    for (int sq = 0; sq < 64; ++sq) {
        const Cell& c = cells_[sq];
        if (!c.empty() && c.color == side_) {
            Piece::of(c.type).generateMoves(*this, sq, out, capturesOnly);
        }
    }
}

MoveList Board::legalMoves() {
    MoveList pseudo, legal;
    pseudoLegalMoves(pseudo);
    for (const Move& m : pseudo) {
        makeMove(m);
        if (!leftKingInCheck()) legal.add(m);
        undoMove();
    }
    return legal;
}

bool Board::hasLegalMove() {
    MoveList pseudo;
    pseudoLegalMoves(pseudo);
    for (const Move& m : pseudo) {
        makeMove(m);
        const bool ok = !leftKingInCheck();
        undoMove();
        if (ok) return true;
    }
    return false;
}

// ----------------------------------------------------- making moves

void Board::put(int sq, Cell cell) {
    cells_[sq] = cell;
    key_ ^= zobrist().piece[index(cell.color)][index(cell.type)][sq];
    if (cell.type == PieceType::King) king_[index(cell.color)] = sq;
}

void Board::remove(int sq) {
    const Cell cell = cells_[sq];
    key_ ^= zobrist().piece[index(cell.color)][index(cell.type)][sq];
    cells_[sq] = Cell{};
}

void Board::setEnPassant(int sq) {
    if (enPassant_ != kNoSquare) key_ ^= zobrist().enPassantFile[fileOf(enPassant_)];
    enPassant_ = static_cast<std::int8_t>(sq);
    if (enPassant_ != kNoSquare) key_ ^= zobrist().enPassantFile[fileOf(enPassant_)];
}

void Board::setCastling(std::uint8_t rights) {
    key_ ^= zobrist().castling[castling_] ^ zobrist().castling[rights];
    castling_ = rights;
}

void Board::saveState(const Move& move, Cell captured) {
    history_.push_back({move, captured, castling_, enPassant_, halfmoves_, key_});
}

void Board::restoreState() {
    const State& s = history_.back();
    castling_ = s.castling;
    enPassant_ = s.enPassant;
    halfmoves_ = s.halfmoves;
    key_ = s.key;
    side_ = opposite(side_);
    if (side_ == Color::Black) --fullmoves_;
    history_.pop_back();
}

void Board::makeMove(const Move& move) {
    // castling rights survive only while king and rooks stay untouched. Clearing
    // the bits of both squares also handles a rook captured on its home square.
    const auto rightsLostAt = [](int sq) -> int {
        switch (sq) {
            case 0: return castleBit(Color::White, false);
            case 4: return castleBit(Color::White, false) | castleBit(Color::White, true);
            case 7: return castleBit(Color::White, true);
            case 56: return castleBit(Color::Black, false);
            case 60: return castleBit(Color::Black, false) | castleBit(Color::Black, true);
            case 63: return castleBit(Color::Black, true);
            default: return 0;
        }
    };

    const Color us = side_;
    Cell piece = cells_[move.from];
    const int capturedSquare =
        move.kind == MoveKind::EnPassant ? makeSquare(fileOf(move.to), rankOf(move.from)) : move.to;
    const Cell captured = cells_[capturedSquare];

    saveState(move, captured);

    if (!captured.empty()) remove(capturedSquare);
    const bool resetsClock = piece.type == PieceType::Pawn || !captured.empty();
    remove(move.from);
    if (move.promotion != PieceType::None) piece.type = move.promotion;
    put(move.to, piece);

    if (move.kind == MoveKind::Castle) {
        const bool kingSide = move.to > move.from;
        const int rookFrom = kingSide ? move.to + 1 : move.to - 2;
        const int rookTo = kingSide ? move.to - 1 : move.to + 1;
        const Cell rook = cells_[rookFrom];
        remove(rookFrom);
        put(rookTo, rook);
    }

    setCastling(static_cast<std::uint8_t>(castling_ &
                                          ~(rightsLostAt(move.from) | rightsLostAt(move.to))));
    halfmoves_ = resetsClock ? 0 : halfmoves_ + 1;
    if (us == Color::Black) ++fullmoves_;
    side_ = opposite(us);
    key_ ^= zobrist().blackToMove;

    int ep = kNoSquare;
    if (move.kind == MoveKind::DoublePush) {
        const int skipped = (move.from + move.to) / 2;
        if (enPassantIsPlayable(skipped)) ep = skipped;
    }
    setEnPassant(ep);
}

void Board::undoMove() {
    const State s = history_.back();
    const Color us = opposite(side_);
    const Move& move = s.move;

    Cell piece = cells_[move.to];
    if (move.promotion != PieceType::None) piece.type = PieceType::Pawn;
    cells_[move.to] = Cell{};
    cells_[move.from] = piece;
    if (piece.type == PieceType::King) king_[index(us)] = move.from;

    if (!s.captured.empty()) {
        const int sq = move.kind == MoveKind::EnPassant
                           ? makeSquare(fileOf(move.to), rankOf(move.from))
                           : move.to;
        cells_[sq] = s.captured;
    }
    if (move.kind == MoveKind::Castle) {
        const bool kingSide = move.to > move.from;
        const int rookFrom = kingSide ? move.to + 1 : move.to - 2;
        const int rookTo = kingSide ? move.to - 1 : move.to + 1;
        cells_[rookFrom] = cells_[rookTo];
        cells_[rookTo] = Cell{};
    }
    restoreState();
}

void Board::makeNullMove() {
    saveState(Move{}, Cell{});
    setEnPassant(kNoSquare);
    halfmoves_ = 0;  // stops repetition detection from looking past the null move
    if (side_ == Color::Black) ++fullmoves_;
    side_ = opposite(side_);
    key_ ^= zobrist().blackToMove;
}

// two positions only count as "the same" for threefold repetition if the same
// moves are possible, so the en passant square is recorded only when the side
// to move really has a legal en passant capture.
bool Board::enPassantIsPlayable(int epSquare) {
    const int pawnSquare = epSquare + (side_ == Color::White ? -8 : 8);
    for (int df : {-1, 1}) {
        if (!onBoard(fileOf(pawnSquare) + df, rankOf(pawnSquare))) continue;
        const int from = pawnSquare + df;
        if (!cells_[from].is(PieceType::Pawn, side_)) continue;

        // Try the capture directly on the squares and look at our king.
        const Cell ours = cells_[from], theirs = cells_[pawnSquare];
        cells_[epSquare] = ours;
        cells_[from] = cells_[pawnSquare] = Cell{};
        const bool legal = !isAttacked(kingSquare(side_), opposite(side_));
        cells_[epSquare] = Cell{};
        cells_[from] = ours;
        cells_[pawnSquare] = theirs;
        if (legal) return true;
    }
    return false;
}

std::uint64_t Board::computeKey() const {
    std::uint64_t k = zobrist().castling[castling_];
    for (int sq = 0; sq < 64; ++sq) {
        const Cell& c = cells_[sq];
        if (!c.empty()) k ^= zobrist().piece[index(c.color)][index(c.type)][sq];
    }
    if (enPassant_ != kNoSquare) k ^= zobrist().enPassantFile[fileOf(enPassant_)];
    if (side_ == Color::Black) k ^= zobrist().blackToMove;
    return k;
}

// ------------------------------------------------------------ draw rules

int Board::repetitionCount() const {
    // a capture or pawn move can never be reversed, so only the moves since the
    // last one need checking, and only those with the same side to move.
    int count = 1;
    const int size = static_cast<int>(history_.size());
    const int oldest = size - halfmoves_;
    for (int i = size - 2; i >= 0 && i >= oldest; i -= 2) {
        if (history_[i].key == key_) ++count;
    }
    return count;
}

bool Board::insufficientMaterial() const {
    int knights = 0;
    int bishops[2] = {0, 0};  // by square colour
    for (int sq = 0; sq < 64; ++sq) {
        switch (cells_[sq].type) {
            case PieceType::Pawn:
            case PieceType::Rook:
            case PieceType::Queen: return false;
            case PieceType::Knight: ++knights; break;
            case PieceType::Bishop: ++bishops[(fileOf(sq) + rankOf(sq)) & 1]; break;
            default: break;
        }
    }
    if (knights == 0) return bishops[0] == 0 || bishops[1] == 0;  // all on one colour
    return knights == 1 && bishops[0] + bishops[1] == 0;
}

}  // namespace chess
