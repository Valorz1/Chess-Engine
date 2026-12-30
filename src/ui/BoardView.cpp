#include "BoardView.h"

#include <algorithm>
#include <cmath>

namespace ui {

using chess::kNoSquare;
using chess::PieceType;

namespace {
constexpr double kSlideSeconds = 0.16;
const PieceType kPromotions[] = {PieceType::Queen, PieceType::Knight, PieceType::Rook,
                                 PieceType::Bishop};
}  // namespace

Layout layOutWindow(const Painter& p, bool withBar) {
    const float width = static_cast<float>(GetScreenWidth());
    const float height = static_cast<float>(GetScreenHeight());
    const float margin = p.px(24);
    const float bar = withBar ? p.px(24) : 0;
    const float barGap = withBar ? p.px(14) : 0;

    const float forBoard = width - p.px(290) - 3 * margin - bar - barGap;
    const float size = std::floor(std::min(height - 2 * margin, forBoard) / 8) * 8;
    const float sideWidth = std::min(width - size - 3 * margin - bar - barGap, p.px(360));
    const float left = std::floor((width - size - sideWidth - margin - bar - barGap) / 2);
    const float top = std::floor((height - size) / 2);

    Layout l;
    l.bar = {left, top, bar, size};
    l.board = {left + bar + barGap, top, size, size};
    const float sideTop = std::min(top, margin);
    l.side = {l.board.x + size + margin, sideTop, sideWidth, height - 2 * sideTop};
    return l;
}

// --------------------------------------------------------------- geometry

void BoardView::place(Rectangle board) {
    board_ = board;
    square_ = board.width / 8;
}

Rectangle BoardView::squareRect(int sq) const {
    const int col = flipped_ ? 7 - chess::fileOf(sq) : chess::fileOf(sq);
    const int row = flipped_ ? chess::rankOf(sq) : 7 - chess::rankOf(sq);
    return {board_.x + col * square_, board_.y + row * square_, square_, square_};
}

Vector2 BoardView::centre(int sq) const {
    const Rectangle r = squareRect(sq);
    return {r.x + square_ / 2, r.y + square_ / 2};
}

int BoardView::squareAt(Vector2 point) const {
    if (!CheckCollisionPointRec(point, board_)) return kNoSquare;
    const int col = std::min(7, static_cast<int>((point.x - board_.x) / square_));
    const int row = std::min(7, static_cast<int>((point.y - board_.y) / square_));
    return flipped_ ? chess::makeSquare(7 - col, row) : chess::makeSquare(col, 7 - row);
}

// ------------------------------------------------------------------ input

void BoardView::dropSelection() {
    selected_ = promotionFrom_ = promotionTo_ = kNoSquare;
    dragging_ = false;
}

// Both styles work: click a piece and then its target, or drag it there.
std::optional<chess::Move> BoardView::input(const chess::Board& board, const chess::MoveList& legal) {
    if (promoting()) return promotionInput(legal);
    const int hovered = squareAt(GetMousePosition());

    if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT) && hovered != kNoSquare) {
        const chess::Cell& cell = board.at(hovered);
        if (!cell.empty() && cell.color == board.sideToMove()) {
            wasSelected_ = selected_ == hovered;
            selected_ = hovered;
            dragging_ = true;
        } else if (selected_ != kNoSquare) {
            const int from = selected_;
            selected_ = kNoSquare;
            return complete(legal, from, hovered, false);
        }
    } else if (dragging_ && IsMouseButtonReleased(MOUSE_BUTTON_LEFT)) {
        dragging_ = false;
        const bool possible = std::any_of(legal.begin(), legal.end(), [&](const chess::Move& m) {
            return m.from == selected_ && m.to == hovered;
        });
        if (hovered == selected_) {
            if (wasSelected_) selected_ = kNoSquare;  // second click lets go again
        } else if (possible) {
            const int from = selected_;
            selected_ = kNoSquare;
            return complete(legal, from, hovered, true);
        }
    }
    return std::nullopt;
}

std::optional<chess::Move> BoardView::complete(const chess::MoveList& legal, int from, int to,
                                               bool dragged) {
    for (const chess::Move& m : legal) {
        if (m.from != from || m.to != to) continue;
        if (m.promotion != PieceType::None) {
            promotionFrom_ = from;  // the choice of piece is still open
            promotionTo_ = to;
            return std::nullopt;
        }
        stopSlides();
        if (dragged) slideRook(m);  // the hand has moved the king already
        else slide(m);
        return m;
    }
    return std::nullopt;
}

std::optional<chess::Move> BoardView::promotionInput(const chess::MoveList& legal) {
    if (!IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) return std::nullopt;
    const int hovered = squareAt(GetMousePosition());
    const int step = chess::rankOf(promotionTo_) == 7 ? -8 : 8;
    const int from = promotionFrom_, to = promotionTo_;
    dropSelection();  // clicking elsewhere takes the move back
    for (int i = 0; i < 4; ++i) {
        if (hovered != to + i * step) continue;
        for (const chess::Move& m : legal)
            if (m.from == from && m.to == to && m.promotion == kPromotions[i]) return m;
    }
    return std::nullopt;
}

void BoardView::slide(const chess::Move& move) {
    stopSlides();
    slides_.push_back({move.from, move.to, GetTime()});
    slideRook(move);
}

void BoardView::slideRook(const chess::Move& m) {
    if (m.kind != chess::MoveKind::Castle) return;
    const bool kingSide = m.to > m.from;
    slides_.push_back({kingSide ? m.to + 1 : m.to - 2, kingSide ? m.to - 1 : m.to + 1, GetTime()});
}

// ---------------------------------------------------------------- drawing

void BoardView::draw(const chess::Board& board, const chess::MoveList& legal, const Marks& marks) {
    p_.boardFrame(board_);
    for (int sq = 0; sq < 64; ++sq)
        p_.boardSquare(squareRect(sq), (chess::fileOf(sq) + chess::rankOf(sq)) % 2 == 0);

    if (!marks.lastMove.isNone()) {
        const Color c = marks.badge && marks.badgeSquare == marks.lastMove.to
                            ? Fade(gradeColor(*marks.badge), 0.5f) : theme::lastMove;
        DrawRectangleRec(squareRect(marks.lastMove.from), c);
        DrawRectangleRec(squareRect(marks.lastMove.to), c);
    }
    if (board.inCheck())
        DrawRectangleRec(squareRect(board.kingSquare(board.sideToMove())), theme::check);
    if (marks.hintSquare != kNoSquare) DrawRectangleRec(squareRect(marks.hintSquare), theme::hint);
    if (selected_ != kNoSquare) DrawRectangleRec(squareRect(selected_), theme::selected);

    // Coordinates in the corners of the edge squares.
    for (int i = 0; i < 8; ++i) {
        const int file = flipped_ ? 7 - i : i;
        const int rank = flipped_ ? i : 7 - i;
        const Color onDark = theme::lightSquare, onLight{128, 80, 54, 255};
        p_.text(std::string(1, static_cast<char>('1' + rank)), board_.x + p_.px(4),
                board_.y + i * square_ + p_.px(2), 13, i % 2 ? onDark : onLight, true);
        const std::string letter(1, static_cast<char>('a' + file));
        p_.text(letter, board_.x + (i + 1) * square_ - p_.textWidth(letter, 13, true) - p_.px(4),
                board_.y + board_.height - p_.px(17), 13, i % 2 ? onLight : onDark, true);
    }

    // Pieces that stand still.
    const double now = GetTime();
    slides_.erase(std::remove_if(slides_.begin(), slides_.end(),
                                 [&](const Slide& s) {
                                     return now - s.startTime > kSlideSeconds || board.at(s.to).empty();
                                 }),
                  slides_.end());
    for (int sq = 0; sq < 64; ++sq) {
        const chess::Cell& cell = board.at(sq);
        if (cell.empty() || (dragging_ && sq == selected_) || sq == promotionFrom_) continue;
        if (std::any_of(slides_.begin(), slides_.end(), [&](const Slide& s) { return s.to == sq; }))
            continue;
        const Vector2 c = centre(sq);
        p_.piece(cell.type, cell.color, c.x, c.y, square_);
    }

    // Where the selected piece can go: a dot, or marked corners for a capture.
    if (selected_ != kNoSquare) {
        for (const chess::Move& m : legal) {
            if (m.from != selected_) continue;
            // A promotion is four moves to one square; mark the square once.
            if (m.promotion != PieceType::None && m.promotion != PieceType::Queen) continue;
            const Rectangle r = squareRect(m.to);
            if (!m.isCapture()) {
                p_.block({r.x + square_ * 0.36f, r.y + square_ * 0.36f, square_ * 0.28f, square_ * 0.28f},
                         theme::target);
                continue;
            }
            const float thick = 2 * p_.pixel(), length = std::round(square_ * 0.26f);
            for (const float x : {r.x, r.x + square_ - length})
                for (const float y : {r.y, r.y + square_ - thick})
                    DrawRectangleRec({x, y, length, thick}, theme::target);
            for (const float x : {r.x, r.x + square_ - thick})
                for (const float y : {r.y + thick, r.y + square_ - length})
                    DrawRectangleRec({x, y, thick, length - thick}, theme::target);
        }
    }

    // Pieces in motion go on top of everything.
    for (const Slide& s : slides_) {
        const float t = static_cast<float>((now - s.startTime) / kSlideSeconds);
        const float eased = 1 - (1 - t) * (1 - t);
        const Vector2 a = centre(s.from), b = centre(s.to);
        const chess::Cell& cell = board.at(s.to);
        p_.piece(cell.type, cell.color, a.x + (b.x - a.x) * eased, a.y + (b.y - a.y) * eased, square_);
    }
    if (!marks.arrow.isNone()) drawArrow(marks.arrow.from, marks.arrow.to);
    if (marks.badge && marks.badgeSquare != kNoSquare && slides_.empty()) {
        const Rectangle r = squareRect(marks.badgeSquare);
        const float radius = square_ * 0.19f;
        // On the corner of the square, but never outside the board.
        const float x = std::min(r.x + square_ - radius * 0.3f, board_.x + board_.width - radius);
        const float y = std::max(r.y + radius * 0.3f, board_.y + radius);
        p_.badge(*marks.badge, x, y, radius);
    }
    if (dragging_ && selected_ != kNoSquare) {
        const chess::Cell& cell = board.at(selected_);
        const Vector2 mouse = GetMousePosition();
        p_.piece(cell.type, cell.color, mouse.x, mouse.y, square_);
    }
    if (promoting()) drawPromotionPicker(board.sideToMove());
}

void BoardView::drawArrow(int from, int to) {
    const Vector2 a = centre(from), b = centre(to);
    const float dx = b.x - a.x, dy = b.y - a.y, length = std::sqrt(dx * dx + dy * dy);
    const Vector2 unit{dx / length, dy / length}, across{-unit.y, unit.x};
    const float head = square_ * 0.36f, half = square_ * 0.24f, shaft = square_ * 0.085f;
    const auto at = [&](float along, float side) {
        return Vector2{a.x + unit.x * along + across.x * side, a.y + unit.y * along + across.y * side};
    };
    // Shaft and head do not overlap, so the see-through colour stays even.
    const float start = square_ * 0.2f, neck = length - head;
    DrawTriangle(at(start, shaft), at(neck, shaft), at(neck, -shaft), theme::arrow);
    DrawTriangle(at(start, shaft), at(neck, -shaft), at(start, -shaft), theme::arrow);
    DrawTriangle(at(neck, half), at(length, 0), at(neck, -half), theme::arrow);
}

void BoardView::drawPromotionPicker(chess::Color side) {
    DrawRectangleRec(board_, Color{15, 20, 25, 130});
    const int step = chess::rankOf(promotionTo_) == 7 ? -8 : 8;
    const Vector2 mouse = GetMousePosition();
    for (int i = 0; i < 4; ++i) {
        const Rectangle r = squareRect(promotionTo_ + i * step);
        DrawRectangleRec(r, CheckCollisionPointRec(mouse, r) ? theme::accentHover : theme::lightSquare);
        p_.piece(kPromotions[i], side, r.x + square_ / 2, r.y + square_ / 2, square_);
    }
}

// --------------------------------------------------------------- eval bar

void EvalBar::draw(Painter& p, Rectangle r, int whiteScore, bool flipped) {
    const float target = static_cast<float>(chess::Coach::winChance(whiteScore));
    shown_ += (target - shown_) * std::min(1.0f, GetFrameTime() * 7);

    // White's share grows from White's side of the board.
    const float white = r.height * shown_;
    const float u = p.pixel();
    p.block({r.x - u, r.y - u, r.width + 2 * u, r.height + 2 * u}, theme::outline);
    DrawRectangleRec(r, theme::ink);
    DrawRectangleRec({r.x, flipped ? r.y : r.y + r.height - white, r.width, white}, theme::ivory);

    // The number stands at the end of the side that is better.
    const bool whiteBetter = whiteScore >= 0;
    std::string text = scoreText(whiteScore);
    if (text[0] == '+' || text[0] == '-') text.erase(0, 1);
    const bool atBottom = whiteBetter != flipped;
    const float y = atBottom ? r.y + r.height - p.px(20) : r.y + p.px(4);
    p.text(text, r.x + (r.width - p.textWidth(text, 11, true)) / 2, y, 11,
           whiteBetter ? theme::ink : theme::ivory, true);
}

}  // namespace ui
