// ReviewScreen.h - the analysis board. Reviews a finished game move by move, and
// lets the player try out other moves from any position.
#pragma once

#include <atomic>
#include <optional>
#include <string>
#include <vector>

#include "../ai/BackgroundTask.h"
#include "../ai/GameReview.h"
#include "../engine/Game.h"
#include "App.h"
#include "BoardView.h"
#include "MoveListView.h"

namespace ui {

class ReviewScreen final : public Screen {
public:
    // With an empty game this is a free analysis board.
    ReviewScreen(App& app, const chess::Game& game, bool flipped);
    void frame() override;

private:
    enum class Tab { Summary, Moves };

    bool hasGame() const { return !moves_.empty(); }
    bool exploring() const { return !branch_.empty(); }
    const chess::Board& current() const;

    // Navigation
    void handleKeys();
    void goTo(int position);  // 0 is the starting position
    void forward();
    void back();
    void tryMove(const chess::Move& move);
    void positionChanged();

    void updateAnalysis();
    int whiteScore() const;
    std::optional<chess::Move> bestMoveHere() const;

    // Drawing
    void drawSide(Rectangle r);
    void drawGraph(Rectangle r);
    void drawAccuracy(Rectangle r);
    void drawGradeTable(Rectangle r);
    float drawComment(Rectangle r, bool paint);
    void drawMoves(Rectangle r);
    void drawButtons(Rectangle r);

    struct BranchMove {
        chess::Move move;
        std::string san;
        chess::Board board;  // after the move
    };

    // The game
    std::vector<chess::Board> positions_;
    std::vector<chess::Move> moves_;
    std::vector<std::string> sans_;
    int index_ = 0;  // which position is shown
    std::vector<BranchMove> branch_;  // the player's own line from there
    chess::MoveList legal_;

    // Analysis
    std::atomic<float> progress_{0};
    std::optional<chess::GameReport> report_;
    chess::BackgroundTask<chess::GameReport> reporting_;
    chess::Coach engine_;
    std::optional<chess::SearchResult> live_;  // for the position on the board
    std::string liveLine_;
    int livePass_ = 0;
    chess::BackgroundTask<chess::SearchResult> thinking_;

    BoardView view_;
    EvalBar evalBar_;
    MoveListView moveList_;
    Tab tab_ = Tab::Summary;
    int lastScore_ = 0;
};

}  // namespace ui
