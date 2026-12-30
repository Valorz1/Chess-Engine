// GameScreen.h - a game in progress: board, clocks, side panel and dialogs.
#pragma once

#include <memory>
#include <string>

#include "../ai/AiPlayer.h"
#include "../engine/ChessClock.h"
#include "../engine/Game.h"
#include "App.h"
#include "BoardView.h"
#include "CoachPanel.h"
#include "MoveListView.h"

namespace ui {

class GameScreen final : public Screen {
public:
    GameScreen(App& app, const GameConfig& config);
    void frame() override;

private:
    enum class Dialog { None, Result, ConfirmRestart, ConfirmMenu };

    void handleKeys();
    void updateClock();
    void updateComputer();

    bool vsComputer() const { return config_.opponent != GameConfig::Opponent::Person; }
    bool humanToMove() const;
    void play(const chess::Move& move);

    bool canUndo() const;
    void undo();
    void restart();
    void requestRestart();
    void requestMenu();
    void openReview();

    void drawSidePanel(Rectangle r);
    void drawPlayer(chess::Color side, Rectangle r);
    void drawMoves(Rectangle r);
    void drawDialog(Rectangle board, bool acceptInput);
    std::string statusText() const;
    std::string resultReason() const;

    GameConfig config_;
    chess::Color humanSide_ = chess::Color::White;
    chess::Game game_;
    chess::ChessClock clock_;
    chess::AiPlayer computer_;
    double computerStartTime_ = 0;
    std::unique_ptr<CoachPanel> coach_;  // only when playing the coach

    BoardView view_;
    EvalBar evalBar_;
    MoveListView moveList_;
    Dialog dialog_ = Dialog::None;
};

}  // namespace ui
