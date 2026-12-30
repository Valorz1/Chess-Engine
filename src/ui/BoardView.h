// BoardView.h - the board as the player sees and touches it. Used by the game
// and by the review.
#pragma once

#include <optional>
#include <string>
#include <vector>

#include "../engine/Board.h"
#include "Widgets.h"

namespace ui {

// Where things go in the window. The bar is empty unless asked for.
struct Layout {
    Rectangle bar{}, board{}, side{};
};
Layout layOutWindow(const Painter& p, bool withBar);

class BoardView {
public:
    // What to point out on the board in this frame.
    struct Marks {
        chess::Move lastMove;
        int hintSquare = chess::kNoSquare;
        chess::Move arrow;
        std::optional<chess::Grade> badge;
        int badgeSquare = chess::kNoSquare;
    };

    explicit BoardView(Painter& painter) : p_(painter) {}

    void place(Rectangle board);
    bool flipped() const { return flipped_; }
    void flip() { flipped_ = !flipped_; }

    // Handles clicking, dragging and the promotion choice. Returns a legal move
    // once the player has completed one. Call only when a move is allowed.
    std::optional<chess::Move> input(const chess::Board& board, const chess::MoveList& legal);
    void dropSelection();
    bool hasSelection() const { return selected_ != chess::kNoSquare || promoting(); }
    bool promoting() const { return promotionFrom_ != chess::kNoSquare; }

    // Animates a move that has just been made on the board.
    void slide(const chess::Move& move);
    void stopSlides() { slides_.clear(); }

    void draw(const chess::Board& board, const chess::MoveList& legal, const Marks& marks);

private:
    struct Slide {
        int from, to;
        double startTime;
    };

    Rectangle squareRect(int sq) const;
    Vector2 centre(int sq) const;
    int squareAt(Vector2 point) const;  // kNoSquare if off the board
    std::optional<chess::Move> complete(const chess::MoveList& legal, int from, int to, bool dragged);
    std::optional<chess::Move> promotionInput(const chess::MoveList& legal);
    void slideRook(const chess::Move& castling);
    void drawArrow(int from, int to);
    void drawPromotionPicker(chess::Color side);

    Painter& p_;
    Rectangle board_{};
    float square_ = 0;
    bool flipped_ = false;

    int selected_ = chess::kNoSquare;
    bool dragging_ = false;
    bool wasSelected_ = false;  // the pressed piece was already selected
    int promotionFrom_ = chess::kNoSquare;
    int promotionTo_ = chess::kNoSquare;
    std::vector<Slide> slides_;
};

// The vertical bar that shows who is better.
class EvalBar {
public:
    void draw(Painter& p, Rectangle r, int whiteScore, bool flipped);

private:
    float shown_ = 0.5f;  // moves smoothly towards the true value
};

}  // namespace ui
