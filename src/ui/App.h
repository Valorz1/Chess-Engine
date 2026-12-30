// App.h - owns the window, the fonts and the screen currently shown.
#pragma once

#include <memory>

#include "../ai/Search.h"
#include "../engine/ChessClock.h"
#include "../engine/Game.h"
#include "Widgets.h"

namespace ui {

// What the player chose in the menu.
struct GameConfig {
    enum class Side { White, Black, Random };
    enum class Opponent { Computer, Coach, Person };
    Opponent opponent = Opponent::Computer;
    Side side = Side::White;
    chess::Difficulty difficulty = chess::Difficulty::Medium;
    bool adaptive = false;  // the coach adjusts its strength to the player
    chess::TimeControl time;
};

class App;

// One full-window view. The menu, the game and the review implement it.
class Screen {
public:
    explicit Screen(App& app) : app_(app) {}
    virtual ~Screen() = default;
    // Called once per frame: reacts to input and draws.
    virtual void frame() = 0;

protected:
    App& app_;
};

class App {
public:
    App();
    ~App();
    App(const App&) = delete;
    App& operator=(const App&) = delete;

    void run();

    Painter& painter() { return painter_; }
    void showMenu();
    void startGame(const GameConfig& config);
    // The analysis board; with an empty game, a free one.
    void showReview(const chess::Game& game, bool flipped);

private:
    Fonts fonts_;
    Painter painter_{fonts_};
    GameConfig config_;  // remembered, so the menu keeps the last choice
    std::unique_ptr<Screen> screen_;
    std::unique_ptr<Screen> next_;  // swapped in between frames
    bool assetsFound_ = false;
};

}  // namespace ui
