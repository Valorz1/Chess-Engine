// Types.h - small value types shared by the whole engine.
#pragma once

#include <array>
#include <cstdint>
#include <string>

namespace chess {

enum class Color : std::int8_t { White, Black };

inline Color opposite(Color c) { return c == Color::White ? Color::Black : Color::White; }
inline int index(Color c) { return static_cast<int>(c); }

enum class PieceType : std::int8_t { None, Pawn, Knight, Bishop, Rook, Queen, King };

inline int index(PieceType t) { return static_cast<int>(t); }

// What stands on one square of the board.
struct Cell {
    PieceType type = PieceType::None;
    Color color = Color::White;

    bool empty() const { return type == PieceType::None; }
    bool is(PieceType t, Color c) const { return type == t && color == c; }
};

// squares are numbered 0..63: a1 = 0, b1 = 1, ... h1 = 7, a2 = 8, ... h8 = 63.
constexpr int kNoSquare = -1;

inline int fileOf(int sq) { return sq & 7; }
inline int rankOf(int sq) { return sq >> 3; }
inline int makeSquare(int file, int rank) { return rank * 8 + file; }
inline bool onBoard(int file, int rank) { return file >= 0 && file < 8 && rank >= 0 && rank < 8; }

inline std::string squareName(int sq) {
    return {static_cast<char>('a' + fileOf(sq)), static_cast<char>('1' + rankOf(sq))};
}

enum class MoveKind : std::uint8_t { Quiet, Capture, DoublePush, EnPassant, Castle };

struct Move {
    std::int8_t from = 0;
    std::int8_t to = 0;
    PieceType promotion = PieceType::None;
    MoveKind kind = MoveKind::Quiet;

    // from == to never happens in chess, so it marks "no move".
    bool isNone() const { return from == to; }
    bool isCapture() const { return kind == MoveKind::Capture || kind == MoveKind::EnPassant; }

    bool operator==(const Move& o) const {
        return from == o.from && to == o.to && promotion == o.promotion;
    }
    bool operator!=(const Move& o) const { return !(*this == o); }

    // coordinate notation, e.g. "e2e4" or "a7a8q".
    std::string toUci() const {
        std::string s = squareName(from) + squareName(to);
        if (promotion != PieceType::None) s += " pnbrqk"[index(promotion)];
        return s;
    }
};

// fixed-capacity list. No chess position has more than 218 legal moves, and
// avoiding heap allocation matters because the AI fills millions of these.
class MoveList {
public:
    void add(const Move& m) { moves_[size_++] = m; }
    int size() const { return size_; }
    bool empty() const { return size_ == 0; }
    Move& operator[](int i) { return moves_[i]; }
    const Move& operator[](int i) const { return moves_[i]; }
    const Move* begin() const { return moves_.data(); }
    const Move* end() const { return moves_.data() + size_; }

private:
    std::array<Move, 256> moves_;
    int size_ = 0;
};

}  // namespace chess
