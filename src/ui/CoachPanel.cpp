#include "CoachPanel.h"

#include <algorithm>

namespace ui {

using chess::Grade;

CoachPanel::CoachPanel(Painter& painter, chess::Color player) : p_(painter), player_(player) {
    rewind(0);
    coachNote_ = {"Coach", "I'll comment on every move and warn you about mistakes. Ask for a hint "
                           "whenever you're stuck.", std::nullopt};
}

void CoachPanel::rewind(std::size_t ply) {
    review_.cancel();
    study_.cancel();
    moves_.resize(ply);
    known_.reset();
    studiedPly_ = -1;
    scoreAfterPlayer_.reset();
    asking_ = false;
    clearHint();
    playerNote_ = {};
    coachNote_ = {"Your move", ply == 0 ? "A fresh start. Good luck!" : "Have another look at the position.",
                  std::nullopt};
}

void CoachPanel::playerMoved(const chess::Board& before, const chess::Move& move, const std::string& san) {
    study_.cancel();  // it shares its search with the review
    clearHint();
    moves_.push_back({});
    playerNote_ = {san, "Let me look at that\xE2\x80\xA6", std::nullopt};
    coachNote_ = {};

    // If the player's chances jumped, the coach's last move was a mistake.
    const bool opportunity =
        known_ && scoreAfterPlayer_ &&
        chess::Coach::winChance(known_->score) - chess::Coach::winChance(*scoreAfterPlayer_) >= 0.10;
    const chess::Voice voice{chess::opposite(player_)};
    review_.start([this, before, move, known = known_, opportunity, voice](const std::atomic<bool>& stop) {
        return coach_.review(before, move, known, opportunity, voice, stop);
    });
    known_.reset();
}

void CoachPanel::coachMoved(const chess::Board& before, const chess::Move& move, const std::string& san) {
    moves_.push_back({});
    coachNote_ = {"I played " + san, coach_.explainOwnMove(before, move), std::nullopt};
}

void CoachPanel::apply(const chess::Review& review, bool gameOver) {
    latest_ = review;
    moves_.back() = {review.grade, review.winLoss};
    scoreAfterPlayer_ = review.score;
    whiteScore_ = player_ == chess::Color::White ? review.score : -review.score;

    playerNote_.grade = review.grade;
    playerNote_.title += ": " + std::string(chess::gradeName(review.grade));
    playerNote_.text = review.comment;
    asking_ = review.grade >= Grade::Mistake && !gameOver;
    // While asking, keep the better move secret so that the player can find it.
    if (!asking_ && !review.correction.empty()) playerNote_.text += " " + review.correction;
}

void CoachPanel::update(const chess::Game& game) {
    playerToMove_ = !game.isOver() && game.board().sideToMove() == player_;
    if (const auto review = review_.poll()) apply(*review, game.isOver());

    // Think along during the player's turn, for hints and the evaluation bar.
    const int ply = static_cast<int>(game.record().size());
    if (playerToMove_ && !review_.running() && studiedPly_ != ply) {
        studiedPly_ = ply;
        known_.reset();
        studied_ = game.board();
        study_.start([this, board = studied_](const std::atomic<bool>& stop) {
            return coach_.study(board, stop);
        });
    }
    if (const auto result = study_.poll()) {
        known_ = *result;
        whiteScore_ = player_ == chess::Color::White ? result->score : -result->score;
        if (hintWanted_) {
            hintWanted_ = false;
            hintStep_ = 1;
        }
    }
}

std::optional<Grade> CoachPanel::gradeOf(std::size_t ply) const {
    return ply < moves_.size() ? moves_[ply].grade : std::nullopt;
}

int CoachPanel::hintSquare() const {
    return known_ && hintStep_ >= 2 ? known_->move.from : chess::kNoSquare;
}

chess::Move CoachPanel::hintArrow() const {
    return known_ && hintStep_ >= 3 ? known_->move : chess::Move{};
}

std::optional<double> CoachPanel::accuracy() const {
    double sum = 0;
    int count = 0;
    for (const Judged& m : moves_) {
        if (!m.grade) continue;
        sum += chess::Coach::accuracy(m.winLoss);
        ++count;
    }
    if (count == 0) return std::nullopt;
    return sum / count;
}

chess::Difficulty CoachPanel::suggestedLevel() const {
    double loss = 0;
    int count = 0;
    for (auto it = moves_.rbegin(); it != moves_.rend() && count < 6; ++it) {
        if (!it->grade) continue;
        loss += it->winLoss;
        ++count;
    }
    if (count < 3) return chess::Difficulty::Medium;
    const double average = loss / count;
    return average > 0.08 ? chess::Difficulty::Easy
           : average > 0.025 ? chess::Difficulty::Medium : chess::Difficulty::Hard;
}

CoachPanel::Action CoachPanel::draw(Rectangle r, bool active) {
    action_ = Action::None;
    p_.panel(r, theme::panel);
    BeginScissorMode(static_cast<int>(r.x), static_cast<int>(r.y), static_cast<int>(r.width),
                     static_cast<int>(r.height));
    layOut(r, true, active);
    EndScissorMode();
    return action_;
}

// Draws the panel, or only measures it, and returns the height it needs.
float CoachPanel::layOut(Rectangle r, bool paint, bool active) {
    const float pad = p_.px(16);
    const float width = r.width - 2 * pad;
    const float x = r.x + pad;
    float y = r.y + p_.px(12);

    const auto note = [&](const Note& n) {
        if (n.title.empty()) return;
        float indent = 0;
        if (n.grade) {
            indent = p_.px(27);
            if (paint) p_.badge(*n.grade, x + p_.px(10), y + p_.px(10), p_.px(10));
        }
        if (paint) p_.text(n.title, x + indent, y, 16, n.grade ? gradeColor(*n.grade) : theme::text, true);
        y += p_.px(23);
        y += p_.paragraph(n.text, x, y, width, 15.5f, theme::textSoft, paint) + p_.px(9);
    };

    note(playerNote_);
    if (hintStep_ > 0 && known_) {
        // The hint takes the place of the coach's remark about its own move.
        const chess::Hint hint = chess::Coach::hint(studied_, *known_);
        std::string text = hint.idea;
        if (hintStep_ == 2) text += " " + hint.piece;
        if (hintStep_ == 3) text = hint.move;
        note({"Hint", text, std::nullopt});
    } else {
        note(coachNote_);
    }

    y += p_.px(2);
    const float buttonHeight = p_.px(34);
    if (paint && asking_) {
        const float half = (width - p_.px(8)) / 2;
        if (button(p_, {x, y, half, buttonHeight}, "Take it back", ButtonStyle::Primary, active, 15))
            action_ = Action::TakeBack;
        if (button(p_, {x + half + p_.px(8), y, half, buttonHeight}, "Play on", ButtonStyle::Normal, active, 15)) {
            asking_ = false;
            if (!latest_.correction.empty()) playerNote_.text += " " + latest_.correction;
        }
    } else if (paint) {
        static const char* const labels[] = {"Hint", "Which piece?", "Show the move", "Show the move"};
        const std::string label = hintWanted_ ? "Looking\xE2\x80\xA6" : labels[hintStep_];
        const bool enabled = active && playerToMove_ && !hintWanted_ && hintStep_ < 3;
        if (button(p_, {x, y, width, buttonHeight}, label, ButtonStyle::Normal, enabled, 15)) {
            if (known_) ++hintStep_;
            else hintWanted_ = true;
        }
    }
    return y + buttonHeight + p_.px(12) - r.y;
}

}  // namespace ui
