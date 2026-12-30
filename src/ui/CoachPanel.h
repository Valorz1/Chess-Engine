// CoachPanel.h - the coach during a game: watches the moves, comments on them,
// and gives hints.
#pragma once

#include <optional>
#include <string>
#include <vector>

#include "../ai/BackgroundTask.h"
#include "../ai/Coach.h"
#include "../engine/Game.h"
#include "Widgets.h"

namespace ui {

class CoachPanel {
public:
    enum class Action { None, TakeBack };

    CoachPanel(Painter& painter, chess::Color player);

    // Call when a move has been made. `before` is the position it was made in.
    void playerMoved(const chess::Board& before, const chess::Move& move, const std::string& san);
    void coachMoved(const chess::Board& before, const chess::Move& move, const std::string& san);
    // Call when moves were taken back, so that `ply` moves are left.
    void rewind(std::size_t ply);
    // Call once per frame: collects finished analysis and starts new analysis.
    void update(const chess::Game& game);

    // The coach is judging a move, or waits for the answer to "take it back?".
    bool holdsGame() const { return review_.running() || asking_; }

    float height(float width) { return layOut({0, 0, width, 0}, false, false); }
    Action draw(Rectangle r, bool active);

    std::optional<chess::Grade> gradeOf(std::size_t ply) const;
    int whiteScore() const { return whiteScore_; }
    int hintSquare() const;
    chess::Move hintArrow() const;

    // The player's accuracy so far, 0..100, if any move has been judged.
    std::optional<double> accuracy() const;
    // A level that suits how the player has been doing.
    chess::Difficulty suggestedLevel() const;

private:
    struct Note {
        std::string title, text;
        std::optional<chess::Grade> grade;
    };
    struct Judged {
        std::optional<chess::Grade> grade;
        double winLoss = 0;
    };

    void apply(const chess::Review& review, bool gameOver);
    void clearHint() { hintStep_ = 0; hintWanted_ = false; }
    float layOut(Rectangle r, bool paint, bool active);

    Painter& p_;
    chess::Color player_;
    chess::Coach coach_;
    chess::BackgroundTask<chess::SearchResult> study_;  // the player's position
    chess::BackgroundTask<chess::Review> review_;       // the player's last move

    std::vector<Judged> moves_;  // one per half-move of the game
    std::optional<chess::SearchResult> known_;  // finished study of the current position
    int studiedPly_ = -1;
    chess::Board studied_;
    std::optional<int> scoreAfterPlayer_;  // to notice when the coach goes wrong
    int whiteScore_ = 0;
    chess::Review latest_;

    Note playerNote_, coachNote_;
    bool asking_ = false;
    bool playerToMove_ = false;
    int hintStep_ = 0;  // 1: idea, 2: which piece, 3: the move
    bool hintWanted_ = false;
    Action action_ = Action::None;
};

}  // namespace ui
