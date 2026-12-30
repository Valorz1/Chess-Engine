#include "GameScreen.h"

#include <algorithm>
#include <cmath>

namespace ui {

using chess::GameStatus;
using chess::PieceType;

namespace {
constexpr double kMinimumThinkSeconds = 0.45;  // instant replies are hard to follow
constexpr double kLowTimeSeconds = 20;
}  // namespace

GameScreen::GameScreen(App& app, const GameConfig& config)
    : Screen(app), config_(config), clock_(config.time), view_(app.painter()) {
    if (vsComputer() && (config.side == GameConfig::Side::Black ||
                         (config.side == GameConfig::Side::Random && GetRandomValue(0, 1) == 1))) {
        humanSide_ = chess::Color::Black;
        view_.flip();
    }
    if (config.opponent == GameConfig::Opponent::Coach)
        coach_ = std::make_unique<CoachPanel>(app.painter(), humanSide_);
}

void GameScreen::frame() {
    // The click or key that opens a dialog must not also answer it.
    const bool dialogWasOpen = dialog_ != Dialog::None;
    const Layout layout = layOutWindow(app_.painter(), coach_ != nullptr);
    view_.place(layout.board);

    updateClock();
    // A dialog covers everything else, so nothing behind it may react.
    if (dialog_ == Dialog::None) {
        handleKeys();
        if (humanToMove()) {
            if (const auto move = view_.input(game_.board(), game_.legalMoves())) play(*move);
        }
    }
    if (coach_) coach_->update(game_);
    updateComputer();

    BoardView::Marks marks;
    if (!game_.record().empty()) marks.lastMove = game_.record().back().move;
    if (coach_) {
        marks.hintSquare = coach_->hintSquare();
        marks.arrow = coach_->hintArrow();
        // The grade stays on the player's last move, also after the reply.
        const std::size_t played = game_.record().size();
        for (std::size_t back = 1; back <= std::min<std::size_t>(2, played) && !marks.badge; ++back) {
            const chess::Move move = game_.record()[played - back].move;
            if (game_.board().at(move.to).empty()) continue;
            if (back == 2 && move.to == marks.lastMove.to) continue;  // it was captured
            marks.badge = coach_->gradeOf(played - back);
            marks.badgeSquare = move.to;
        }
        evalBar_.draw(app_.painter(), layout.bar, coach_->whiteScore(), view_.flipped());
    }
    view_.draw(game_.board(), game_.legalMoves(), marks);
    drawSidePanel(layout.side);
    if (dialog_ != Dialog::None) drawDialog(layout.board, dialogWasOpen);
}

void GameScreen::handleKeys() {
    if (IsKeyPressed(KEY_U) || IsKeyPressed(KEY_LEFT)) undo();
    if (IsKeyPressed(KEY_F)) view_.flip();
    if (IsKeyPressed(KEY_R)) requestRestart();
    if (IsKeyPressed(KEY_ESCAPE)) {
        if (view_.hasSelection()) view_.dropSelection();
        else requestMenu();
    }
}

bool GameScreen::humanToMove() const {
    return !game_.isOver() && (!vsComputer() || game_.board().sideToMove() == humanSide_);
}

void GameScreen::play(const chess::Move& move) {
    const chess::Board before = game_.board();
    if (!game_.play(move)) return;
    view_.dropSelection();
    clock_.moveMade(before.sideToMove());
    if (coach_) {
        const chess::Game::Record& r = game_.record().back();
        if (before.sideToMove() == humanSide_) coach_->playerMoved(before, r.move, r.san);
        else coach_->coachMoved(before, r.move, r.san);
    }
    if (game_.isOver()) dialog_ = Dialog::Result;
}

// ------------------------------------------------------- clock, computer

// The clocks start after White's first move. They stand still while a question
// is open and while the coach is talking about a move.
void GameScreen::updateClock() {
    if (!clock_.enabled() || game_.isOver() || game_.record().empty() || dialog_ != Dialog::None ||
        (coach_ && coach_->holdsGame()))
        return;
    const chess::Color side = game_.board().sideToMove();
    clock_.run(side, GetFrameTime());
    if (!clock_.expired(side)) return;
    computer_.cancel();
    view_.dropSelection();
    game_.flagFall();
    dialog_ = Dialog::Result;
}

void GameScreen::updateComputer() {
    if (!vsComputer() || game_.isOver() || humanToMove()) return;
    if (coach_ && coach_->holdsGame()) return;
    if (!computer_.isThinking()) {
        // Wait while a confirmation is open: the player may be about to leave.
        if (dialog_ != Dialog::None) return;
        computer_.setDifficulty(coach_ && config_.adaptive ? coach_->suggestedLevel()
                                                           : config_.difficulty);
        computerStartTime_ = GetTime();
        if (clock_.enabled())
            computer_.startThinking(game_.board(), clock_.remaining(game_.board().sideToMove()));
        else
            computer_.startThinking(game_.board());
        return;
    }
    if (dialog_ != Dialog::None || GetTime() - computerStartTime_ < kMinimumThinkSeconds) return;
    if (const auto move = computer_.poll()) {
        view_.slide(*move);
        play(*move);
    }
}

// ---------------------------------------------------------------- actions

// Against the computer, undo goes back to the player's own previous turn, so
// there must be a move by the player to take back.
bool GameScreen::canUndo() const {
    const std::size_t played = game_.record().size();
    return played > (vsComputer() && humanSide_ == chess::Color::Black ? 1u : 0u);
}

void GameScreen::undo() {
    if (!canUndo()) return;
    computer_.cancel();
    do {
        game_.undo();
        clock_.undoMove();
    } while (vsComputer() && game_.board().sideToMove() != humanSide_);
    view_.dropSelection();
    view_.stopSlides();
    if (coach_) coach_->rewind(game_.record().size());
}

void GameScreen::restart() {
    computer_.cancel();
    game_.reset();
    clock_.reset();
    view_.dropSelection();
    view_.stopSlides();
    if (coach_) coach_->rewind(0);
    dialog_ = Dialog::None;
}

// Ask first only if there is an unfinished game to lose.
void GameScreen::requestRestart() {
    view_.dropSelection();
    if (game_.record().empty() || game_.isOver()) restart();
    else dialog_ = Dialog::ConfirmRestart;
}

void GameScreen::requestMenu() {
    view_.dropSelection();
    if (game_.record().empty() || game_.isOver()) app_.showMenu();
    else dialog_ = Dialog::ConfirmMenu;
}

void GameScreen::openReview() { app_.showReview(game_, view_.flipped()); }

// ------------------------------------------------------------- side panel

std::string GameScreen::statusText() const {
    const bool whiteToMove = game_.board().sideToMove() == chess::Color::White;
    const std::string winner = whiteToMove ? "Black" : "White";
    switch (game_.status()) {
        case GameStatus::Checkmate: return winner + " wins by checkmate";
        case GameStatus::Timeout: return winner + " wins on time";
        case GameStatus::TimeoutDraw: return "Draw: out of time against a bare king";
        case GameStatus::Stalemate: return "Draw by stalemate";
        case GameStatus::InsufficientMaterial: return "Draw: too few pieces to mate";
        case GameStatus::FiftyMoveRule: return "Draw by the fifty-move rule";
        case GameStatus::ThreefoldRepetition: return "Draw by repetition";
        case GameStatus::Ongoing: break;
    }
    std::string s = whiteToMove ? "White to move" : "Black to move";
    if (game_.board().inCheck()) s += ", in check";
    return s;
}

void GameScreen::drawSidePanel(Rectangle r) {
    Painter& p = app_.painter();
    const float gap = p.px(10);
    const float playerHeight = p.px(66);
    const float buttonHeight = p.px(38);

    // As at a real board, the player at the bottom is the one sitting there.
    const chess::Color bottom = view_.flipped() ? chess::Color::Black : chess::Color::White;
    float top = r.y;
    float end = r.y + r.height;

    drawPlayer(chess::opposite(bottom), {r.x, top, r.width, playerHeight});
    top += playerHeight + gap;

    // Buttons, from the bottom up.
    const float half = (r.width - p.px(8)) / 2;
    const float right = r.x + half + p.px(8);
    const bool active = dialog_ == Dialog::None && !view_.promoting();
    end -= buttonHeight;
    if (button(p, {r.x, end, half, buttonHeight}, "Restart", ButtonStyle::Normal, active)) requestRestart();
    if (button(p, {right, end, half, buttonHeight}, "Menu", ButtonStyle::Normal, active)) requestMenu();
    end -= buttonHeight + p.px(8);
    if (game_.isOver()) {
        if (button(p, {r.x, end, half, buttonHeight}, "Review game", ButtonStyle::Primary, active)) openReview();
    } else if (button(p, {r.x, end, half, buttonHeight}, "Undo", ButtonStyle::Normal, active && canUndo())) {
        undo();
    }
    if (button(p, {right, end, half, buttonHeight}, "Flip board", ButtonStyle::Normal, active)) view_.flip();

    end -= gap + playerHeight;
    drawPlayer(bottom, {r.x, end, r.width, playerHeight});
    end -= gap;

    if (coach_) {
        const float height = std::min(coach_->height(r.width), end - top);
        if (coach_->draw({r.x, top, r.width, height}, active) == CoachPanel::Action::TakeBack) undo();
        top += height + gap;
    }
    if (end - top > p.px(74)) drawMoves({r.x, top, r.width, end - top});
}

void GameScreen::drawPlayer(chess::Color side, Rectangle r) {
    Painter& p = app_.painter();
    const bool toMove = !game_.isOver() && game_.board().sideToMove() == side;
    p.panel(r, theme::panel);
    if (toMove) p.block({r.x, r.y, p.px(6), r.height}, theme::accent);

    std::string name = side == chess::Color::White ? "White" : "Black";
    if (vsComputer()) {
        static const char* const levels[] = {"easy", "medium", "hard"};
        const std::string level =
            coach_ && config_.adaptive ? "adaptive" : levels[static_cast<int>(config_.difficulty)];
        name = side == humanSide_ ? "You" : (coach_ ? "Coach (" : "Computer (") + level + ")";
    }
    const float x = r.x + p.px(18);
    p.text(name, x, r.y + p.px(10), 17, theme::text, true);

    if (clock_.enabled()) {
        const double left = clock_.remaining(side);
        const Rectangle box{r.x + r.width - p.px(90), r.y + p.px(6), p.px(82), p.px(28)};
        const bool low = left < kLowTimeSeconds;
        const Color ink = low ? (toMove ? WHITE : theme::danger) : (toMove ? theme::ink : theme::textMuted);
        p.panel(box, toMove ? (low ? theme::danger : theme::ivory) : theme::panelRaised);
        p.textCentered(chess::ChessClock::format(left), box, 21, ink, true);
    } else if (computer_.isThinking() && toMove) {
        const std::string thinking = "Thinking\xE2\x80\xA6";
        p.text(thinking, r.x + r.width - p.textWidth(thinking, 15) - p.px(14), r.y + p.px(12), 15,
               theme::accent);
    }

    // Captured pieces, overlapping when equal, and the lead in points. They lie in a
    // light tray because the black pieces hardly show on a dark panel.
    const float icon = p.px(22);
    const float y = r.y + p.px(47);
    const auto captured = game_.capturedBy(side);
    std::vector<float> places;
    float cursor = x + icon * 0.3f;
    for (std::size_t i = 0; i < captured.size(); ++i) {
        if (i > 0) cursor += captured[i] == captured[i - 1] ? icon * 0.36f : icon * 0.8f;
        places.push_back(cursor);
    }
    if (!captured.empty())
        p.block({x - p.px(4), r.y + p.px(36), cursor + icon * 0.5f - x + p.px(4), p.px(23)}, theme::lightSquare);
    for (std::size_t i = 0; i < captured.size(); ++i)
        p.piece(captured[i], chess::opposite(side), places[i], y, icon);
    const int lead = game_.materialBalance() * (side == chess::Color::White ? 1 : -1);
    if (lead > 0)
        p.text("+" + std::to_string(lead), captured.empty() ? x : cursor + icon * 0.8f, y - p.px(10), 14,
               theme::textMuted, true);
}

void GameScreen::drawMoves(Rectangle r) {
    Painter& p = app_.painter();
    p.panel(r, theme::panel);
    p.text(statusText(), r.x + p.px(18), r.y + p.px(12), 16,
           game_.isOver() || game_.board().inCheck() ? theme::accent : theme::textMuted);

    std::vector<MoveListView::Item> items;
    for (std::size_t i = 0; i < game_.record().size(); ++i)
        items.push_back({game_.record()[i].san, coach_ ? coach_->gradeOf(i) : std::nullopt});
    moveList_.draw(p, {r.x + p.px(8), r.y + p.px(38), r.width - p.px(16), r.height - p.px(44)}, items,
                   static_cast<int>(items.size()) - 1, dialog_ == Dialog::None);
}

// ---------------------------------------------------------------- dialogs

std::string GameScreen::resultReason() const {
    switch (game_.status()) {
        case GameStatus::Checkmate: return "By checkmate";
        case GameStatus::Timeout: return "On time";
        case GameStatus::TimeoutDraw: return "Time ran out, but a bare king cannot win";
        case GameStatus::Stalemate: return "By stalemate";
        case GameStatus::InsufficientMaterial: return "Too few pieces left to mate";
        case GameStatus::FiftyMoveRule: return "Fifty moves without a capture or pawn move";
        case GameStatus::ThreefoldRepetition: return "The same position occurred three times";
        case GameStatus::Ongoing: break;
    }
    return {};
}

void GameScreen::drawDialog(Rectangle board, bool acceptInput) {
    Painter& p = app_.painter();
    const bool result = dialog_ == Dialog::Result;
    std::string title, detail, primary, secondary;
    if (result) {
        title = "Draw";
        if (game_.isWon()) {
            const bool whiteWon = game_.winner() == chess::Color::White;
            if (!vsComputer()) title = whiteWon ? "White wins" : "Black wins";
            else if (game_.winner() == humanSide_) title = "You win";
            else title = coach_ ? "The coach wins" : "The computer wins";
        }
        detail = resultReason();
        if (coach_) {
            if (const auto a = coach_->accuracy())
                detail += ". Your accuracy: " + std::to_string(std::lround(*a)) + "%";
        }
        primary = "Play again";
        secondary = "View board";
    } else {
        const bool restarting = dialog_ == Dialog::ConfirmRestart;
        title = restarting ? "Restart the game?" : "Leave this game?";
        detail = "The current game will be lost.";
        primary = restarting ? "Restart" : "Leave";
        secondary = "Keep playing";
    }

    DrawRectangleRec(board, Color{15, 20, 25, 120});
    const float width = std::min(p.px(380), board.width - p.px(24));
    const float height = p.px(result ? 232.0f : 178.0f);
    const Rectangle r{std::floor(board.x + (board.width - width) / 2),
                      std::floor(board.y + (board.height - height) / 2), width, height};
    p.panel(r, theme::background);
    p.textCentered(title, {r.x, r.y + p.px(24), width, p.px(30)}, 28, theme::text, true);
    p.textCentered(detail, {r.x, r.y + p.px(66), width, p.px(20)}, 15, theme::textMuted);

    const float pad = p.px(20), gap = p.px(10), h = p.px(44);
    const float half = (width - 2 * pad - gap) / 2, y = r.y + height - h - pad;
    const bool review = result && button(p, {r.x + pad, y - h - gap, width - 2 * pad, h},
                                         "Review game", ButtonStyle::Primary);
    const ButtonStyle style = result ? ButtonStyle::Normal : ButtonStyle::Primary;
    const bool yes = button(p, {r.x + pad + half + gap, y, half, h}, primary, style);
    const bool no = button(p, {r.x + pad, y, half, h}, secondary) || IsKeyPressed(KEY_ESCAPE);
    const bool enter = IsKeyPressed(KEY_ENTER);

    if (!acceptInput) return;
    if (review || (result && enter)) {
        openReview();
    } else if (yes || enter) {
        if (dialog_ == Dialog::ConfirmMenu) app_.showMenu();
        else restart();
        dialog_ = Dialog::None;
    } else if (no) {
        dialog_ = Dialog::None;
    }
}

}  // namespace ui
