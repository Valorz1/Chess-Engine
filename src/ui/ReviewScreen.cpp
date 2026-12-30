#include "ReviewScreen.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

#include "../engine/Notation.h"

namespace ui {

using chess::Grade;

ReviewScreen::ReviewScreen(App& app, const chess::Game& game, bool flipped)
    : Screen(app), positions_(chess::positionsOf(game.board())), view_(app.painter()) {
    for (const auto& r : game.record()) {
        moves_.push_back(r.move);
        sans_.push_back(r.san);
    }
    if (flipped) view_.flip();
    index_ = static_cast<int>(moves_.size());
    if (hasGame()) {
        reporting_.start([this](const std::atomic<bool>& stop) {
            return chess::reviewGame(positions_, moves_, stop, progress_);
        });
    } else {
        tab_ = Tab::Moves;
    }
    positionChanged();
}

const chess::Board& ReviewScreen::current() const {
    return exploring() ? branch_.back().board : positions_[index_];
}

void ReviewScreen::frame() {
    const Layout layout = layOutWindow(app_.painter(), true);
    view_.place(layout.board);
    handleKeys();
    if (const auto move = view_.input(current(), legal_)) tryMove(*move);
    updateAnalysis();

    BoardView::Marks marks;
    if (exploring()) marks.lastMove = branch_.back().move;
    else if (index_ > 0) marks.lastMove = moves_[index_ - 1];
    if (const auto best = bestMoveHere()) marks.arrow = *best;
    if (report_ && !exploring() && index_ > 0) {
        marks.badge = report_->moves[index_ - 1].grade;
        marks.badgeSquare = moves_[index_ - 1].to;
    }

    evalBar_.draw(app_.painter(), layout.bar, whiteScore(), view_.flipped());
    view_.draw(current(), legal_, marks);
    drawSide(layout.side);
}

// ------------------------------------------------------------- navigation

void ReviewScreen::handleKeys() {
    if (IsKeyPressed(KEY_RIGHT) || IsKeyPressedRepeat(KEY_RIGHT)) forward();
    if (IsKeyPressed(KEY_LEFT) || IsKeyPressedRepeat(KEY_LEFT)) back();
    if (IsKeyPressed(KEY_HOME)) goTo(0);
    if (IsKeyPressed(KEY_END)) goTo(static_cast<int>(moves_.size()));
    if (IsKeyPressed(KEY_F)) view_.flip();
    if (IsKeyPressed(KEY_ESCAPE)) {
        if (view_.hasSelection()) view_.dropSelection();
        else if (exploring() && hasGame()) goTo(index_);
        else app_.showMenu();
    }
}

void ReviewScreen::goTo(int position) {
    position = std::clamp(position, 0, static_cast<int>(moves_.size()));
    const bool oneForward = !exploring() && position == index_ + 1;
    if (position == index_ && !exploring()) return;
    branch_.clear();
    index_ = position;
    if (oneForward) view_.slide(moves_[index_ - 1]);
    else view_.stopSlides();
    tab_ = Tab::Moves;
    positionChanged();
}

void ReviewScreen::forward() {
    if (!exploring()) goTo(index_ + 1);
}

void ReviewScreen::back() {
    if (!exploring()) {
        goTo(index_ - 1);
        return;
    }
    branch_.pop_back();
    view_.stopSlides();
    positionChanged();
}

// A move that was played in the game steps forward; any other starts a branch.
void ReviewScreen::tryMove(const chess::Move& move) {
    if (!exploring() && index_ < static_cast<int>(moves_.size()) && moves_[index_] == move) {
        ++index_;
    } else {
        BranchMove next{move, chess::moveToSan(current(), move), current()};
        next.board.makeMove(move);
        branch_.push_back(std::move(next));
    }
    tab_ = Tab::Moves;
    positionChanged();
}

void ReviewScreen::positionChanged() {
    view_.dropSelection();
    chess::Board board = current();
    legal_ = board.legalMoves();
    thinking_.cancel();
    live_.reset();
    liveLine_.clear();
    livePass_ = 0;
}

// --------------------------------------------------------------- analysis

void ReviewScreen::updateAnalysis() {
    if (auto report = reporting_.poll()) report_ = std::move(*report);

    // Positions of the game are covered by the report. For the player's own
    // ideas, give a quick answer first and then a deeper one.
    const bool covered = hasGame() && !exploring();
    if (!covered && !legal_.empty() && !thinking_.running() && livePass_ < 2) {
        engine_.setPace(livePass_ == 0 ? 400 : 2500);
        thinking_.start([this, board = current()](const std::atomic<bool>& stop) {
            return engine_.studyLine(board, stop);
        });
        ++livePass_;
    }
    if (const auto result = thinking_.poll()) {
        live_ = *result;
        liveLine_.clear();
        chess::Board board = current();
        for (std::size_t i = 0; i < result->line.size() && i < 5; ++i) {
            liveLine_ += (i ? " " : "") + chess::moveToSan(board, result->line[i]);
            board.makeMove(result->line[i]);
        }
    }

    // Keep the previous value while a new one is being computed.
    const bool whiteToMove = current().sideToMove() == chess::Color::White;
    if (legal_.empty())
        lastScore_ = !current().inCheck() ? 0 : whiteToMove ? -chess::Search::kMate : chess::Search::kMate;
    else if (covered && report_) lastScore_ = report_->whiteScores[index_];
    else if (live_) lastScore_ = whiteToMove ? live_->score : -live_->score;
}

int ReviewScreen::whiteScore() const { return lastScore_; }

// In the game: the move that would have been better than the one just made.
// While exploring: the best move from here.
std::optional<chess::Move> ReviewScreen::bestMoveHere() const {
    if (exploring() || !hasGame()) {
        if (live_) return live_->move;
    } else if (report_ && index_ > 0 && !report_->moves[index_ - 1].correction.empty()) {
        return report_->studies[index_ - 1].move;
    }
    return std::nullopt;
}

// ------------------------------------------------------------- side panel

void ReviewScreen::drawSide(Rectangle r) {
    Painter& p = app_.painter();
    const float gap = p.px(10);
    float top = r.y;
    float end = r.y + r.height;

    const float buttonsHeight = p.px(38 * 2 + 8);
    end -= buttonsHeight;
    drawButtons({r.x, end, r.width, buttonsHeight});
    end -= gap;

    if (hasGame()) {
        const float half = (r.width - p.px(6)) / 2, h = p.px(34);
        const auto tab = [&](Tab t, const char* label, float x) {
            const auto style = tab_ == t ? ButtonStyle::Selected : ButtonStyle::Normal;
            if (button(p, {x, top, half, h}, label, style, true, 15)) tab_ = t;
        };
        tab(Tab::Summary, "Summary", r.x);
        tab(Tab::Moves, "Moves", r.x + half + p.px(6));
        top += h + gap;

        if (!report_) {
            const Rectangle box{r.x, top, r.width, p.px(84)};
            p.panel(box, theme::panel);
            const float percent = progress_ * 100;
            p.text("Reviewing the game\xE2\x80\xA6 " + std::to_string(std::lround(percent)) + "%",
                   box.x + p.px(16), box.y + p.px(18), 16, theme::text);
            const Rectangle track{box.x + p.px(16), box.y + p.px(52), box.width - p.px(32), p.px(8)};
            p.block(track, theme::panelRaised);
            if (percent > 3) p.block({track.x, track.y, track.width * percent / 100, track.height}, theme::accent);
            top += box.height + gap;
        } else {
            const float graphHeight = p.px(88);
            drawGraph({r.x, top, r.width, graphHeight});
            top += graphHeight + gap;
        }
    }

    if (tab_ == Tab::Summary) {
        if (!report_) return;
        const float accuracyHeight = p.px(66);
        drawAccuracy({r.x, top, r.width, accuracyHeight});
        top += accuracyHeight + gap;
        drawGradeTable({r.x, top, r.width, std::min(end - top, p.px(320))});
        return;
    }

    const float commentHeight = std::min(drawComment({r.x, top, r.width, 0}, false), end - top);
    p.panel({r.x, top, r.width, commentHeight}, theme::panel);
    drawComment({r.x, top, r.width, commentHeight}, true);
    top += commentHeight + gap;
    if (end - top > p.px(40)) drawMoves({r.x, top, r.width, end - top});
}

// White's winning chances over the game, with a dot on every notable move.
void ReviewScreen::drawGraph(Rectangle r) {
    Painter& p = app_.painter();
    const auto& scores = report_->whiteScores;
    const int last = static_cast<int>(scores.size()) - 1;
    const float inset = p.px(7);
    const auto point = [&](int i) {
        const float chance = static_cast<float>(chess::Coach::winChance(scores[i]));
        return Vector2{r.x + inset + (r.width - 2 * inset) * i / std::max(1, last),
                       r.y + r.height - inset - (r.height - 2 * inset) * chance};
    };

    const float u = p.pixel();
    p.block({r.x - u, r.y - u, r.width + 2 * u, r.height + 2 * u}, theme::outline);
    DrawRectangleRec(r, theme::panelRaised);
    const float bottom = r.y + r.height;
    DrawRectangleRec({r.x, point(0).y, inset, bottom - point(0).y}, theme::ivory);
    for (int i = 0; i < last; ++i) {
        const Vector2 a = point(i), b = point(i + 1);
        DrawTriangle(a, {a.x, bottom}, {b.x, bottom}, theme::ivory);
        DrawTriangle(a, {b.x, bottom}, b, theme::ivory);
    }
    DrawRectangleRec({point(last).x, point(last).y, r.x + r.width - point(last).x, bottom - point(last).y},
                     theme::ivory);
    DrawLineEx({r.x, r.y + r.height / 2}, {r.x + r.width, r.y + r.height / 2}, p.px(1.5f),
               Color{130, 140, 148, 255});

    // Where we are now, and dots for moves worth looking at.
    const float here = point(index_).x;
    DrawLineEx({here, r.y}, {here, bottom}, p.px(2), theme::accent);
    for (int i = 1; i <= last; ++i) {
        const Grade g = report_->moves[i - 1].grade;
        if (g > Grade::Tricky && !isError(g)) continue;
        const Vector2 c = point(i);
        p.block({c.x - p.px(6), c.y - p.px(6), p.px(12), p.px(12)}, theme::outline);
        p.block({c.x - p.px(4.5f), c.y - p.px(4.5f), p.px(9), p.px(9)}, gradeColor(g));
    }

    const Vector2 mouse = GetMousePosition();
    if (CheckCollisionPointRec(mouse, r) && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
        const float share = (mouse.x - r.x - inset) / (r.width - 2 * inset);
        goTo(static_cast<int>(std::lround(share * last)));
    }
}

void ReviewScreen::drawAccuracy(Rectangle r) {
    Painter& p = app_.painter();
    p.panel(r, theme::panel);
    p.text("Accuracy", r.x + p.px(16), r.y + p.px(33), 16, theme::text, true);
    for (int side = 0; side < 2; ++side) {
        const float cx = r.x + r.width * (side == 0 ? 0.52f : 0.84f);
        const float w = p.px(66);
        p.textCentered(side == 0 ? "White" : "Black", {cx - w / 2, r.y + p.px(5), w, p.px(18)}, 13,
                       theme::textMuted);
        const Rectangle box{cx - w / 2, r.y + p.px(26), w, p.px(31)};
        p.panel(box, side == 0 ? theme::ivory : theme::ink);
        // A side that has not moved yet has no accuracy.
        const bool moved = static_cast<int>(moves_.size()) > side;
        char value[16];
        std::snprintf(value, sizeof value, "%.1f", report_->accuracy[side]);
        p.textCentered(moved ? value : "-", box, 18, side == 0 ? theme::ink : theme::ivory, true);
    }
}

// How often each side played each kind of move. Clicking a number jumps to the
// next move of that kind.
void ReviewScreen::drawGradeTable(Rectangle r) {
    Painter& p = app_.painter();
    p.panel(r, theme::panel);
    const float pad = p.px(6);
    const float row = (r.height - 2 * pad) / chess::kGradeCount;
    const float text = std::min(16.0f, row / p.px(1) * 0.62f);
    for (int g = 0; g < chess::kGradeCount; ++g) {
        const Grade grade = static_cast<Grade>(g);
        const float y = r.y + pad + g * row;
        const float middle = y + row / 2;
        p.textCentered(chess::gradeName(grade), {r.x + p.px(16), y, p.textWidth(chess::gradeName(grade), text), row},
                       text, theme::text);
        p.badge(grade, r.x + r.width * 0.68f, middle, std::min(p.px(11), row * 0.42f));
        for (int side = 0; side < 2; ++side) {
            const int count = report_->counts[side][g];
            const float cx = r.x + r.width * (side == 0 ? 0.52f : 0.84f);
            const Rectangle cell{cx - p.px(20), y + p.px(1), p.px(40), row - p.px(2)};
            const bool hover = count > 0 && CheckCollisionPointRec(GetMousePosition(), cell);
            if (hover) p.block(cell, theme::panelHover);
            p.textCentered(std::to_string(count), cell, text + 1,
                           count ? gradeColor(grade) : Fade(theme::textMuted, 0.5f), true);
            if (!hover || !IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) continue;
            // Search onwards from the current move, and wrap around at the end.
            const int n = static_cast<int>(moves_.size());
            for (int step = 0; step < n; ++step) {
                const int move = (index_ + step) % n;
                if (move % 2 == side && report_->moves[move].grade == grade) {
                    if (move + 1 == index_) tab_ = Tab::Moves;
                    goTo(move + 1);
                    return;
                }
            }
        }
    }
}

// What there is to say about the position on the board. Returns the height.
float ReviewScreen::drawComment(Rectangle r, bool paint) {
    Painter& p = app_.painter();
    const float pad = p.px(16), width = r.width - 2 * pad, x = r.x + pad;
    float y = r.y + p.px(12);
    const auto paragraph = [&](const std::string& s, Color c) {
        if (!s.empty()) y += p.paragraph(s, x, y, width, 15.5f, c, paint) + p.px(6);
    };
    const auto title = [&](const std::string& s, std::optional<Grade> grade) {
        if (paint) {
            if (grade) p.badge(*grade, x + p.px(10), y + p.px(10), p.px(10));
            p.text(s, x + (grade ? p.px(27) : 0), y, 16, grade ? gradeColor(*grade) : theme::text, true);
            const bool pending = !legal_.empty() && (exploring() || !hasGame() ? !live_ : !report_);
            const std::string score = pending ? "" : scoreText(whiteScore());
            p.text(score, x + width - p.textWidth(score, 16, true), y, 16, theme::text, true);
        }
        y += p.px(24);
    };

    if (paint)
        BeginScissorMode(static_cast<int>(r.x), static_cast<int>(r.y), static_cast<int>(r.width),
                         static_cast<int>(r.height));
    if (exploring() || !hasGame()) {
        title(exploring() ? (hasGame() ? "Your idea: " : "") + branch_.back().san : "Analysis board", {});
        if (legal_.empty()) paragraph(current().inCheck() ? "Checkmate." : "Stalemate.", theme::textMuted);
        else if (!live_) paragraph("Thinking\xE2\x80\xA6", theme::textMuted);
        else paragraph("Best play: " + liveLine_, theme::textSoft);
        if (!exploring()) paragraph("Move the pieces of either side to try out ideas.", theme::textMuted);
    } else if (index_ == 0) {
        title("Starting position", {});
        paragraph("Step through the game with the arrow keys. Move any piece to try an idea of your own.",
                  theme::textMuted);
    } else if (!report_) {
        title(sans_[index_ - 1], {});
        paragraph("The comment appears when the review is done.", theme::textMuted);
    } else {
        const chess::Review& review = report_->moves[index_ - 1];
        title(sans_[index_ - 1] + ": " + chess::gradeName(review.grade), review.grade);
        paragraph(review.comment, theme::textSoft);
        paragraph(review.correction, theme::textSoft);
    }
    if (paint) EndScissorMode();
    return y + p.px(6) - r.y;
}

// The game, or the game up to here followed by the player's own line.
void ReviewScreen::drawMoves(Rectangle r) {
    Painter& p = app_.painter();
    p.panel(r, theme::panel);
    std::vector<MoveListView::Item> items;
    const std::size_t fromGame = exploring() ? static_cast<std::size_t>(index_) : moves_.size();
    for (std::size_t i = 0; i < fromGame; ++i)
        items.push_back({sans_[i], report_ ? std::optional<Grade>(report_->moves[i].grade) : std::nullopt});
    for (const BranchMove& m : branch_) items.push_back({m.san, std::nullopt});

    const int current = exploring() ? static_cast<int>(items.size()) - 1 : index_ - 1;
    const int clicked = moveList_.draw(
        p, {r.x + p.px(8), r.y + p.px(8), r.width - p.px(16), r.height - p.px(16)}, items, current, true);
    if (clicked < 0) return;
    if (clicked < static_cast<int>(fromGame)) {
        goTo(clicked + 1);
    } else {
        branch_.resize(static_cast<std::size_t>(clicked) - fromGame + 1);
        view_.stopSlides();
        positionChanged();
    }
}

void ReviewScreen::drawButtons(Rectangle r) {
    Painter& p = app_.painter();
    const float gap = p.px(8), h = p.px(38);
    const float quarter = (r.width - 3 * gap) / 4;
    const int last = static_cast<int>(moves_.size());
    const bool canBack = index_ > 0 || exploring();
    const bool canForward = !exploring() && index_ < last;
    const auto slot = [&](int i) { return Rectangle{r.x + i * (quarter + gap), r.y, quarter, h}; };
    if (button(p, slot(0), "|<", ButtonStyle::Normal, canBack)) goTo(0);
    if (button(p, slot(1), "<", ButtonStyle::Normal, canBack)) back();
    if (button(p, slot(2), ">", ButtonStyle::Normal, canForward)) forward();
    if (button(p, slot(3), ">|", ButtonStyle::Normal, canForward)) goTo(last);

    const float half = (r.width - gap) / 2, y = r.y + h + gap;
    if (exploring() && hasGame()) {
        if (button(p, {r.x, y, half, h}, "Back to game", ButtonStyle::Primary)) goTo(index_);
    } else if (button(p, {r.x, y, half, h}, "Flip board")) {
        view_.flip();
    }
    if (button(p, {r.x + half + gap, y, half, h}, "Menu")) app_.showMenu();
}

}  // namespace ui
