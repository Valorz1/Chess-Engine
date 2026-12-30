// MenuScreen.h - choose opponent, side, level and clock.
#pragma once

#include <string>
#include <vector>

#include "../engine/Board.h"
#include "App.h"

namespace ui {

class MenuScreen final : public Screen {
public:
    MenuScreen(App& app, const GameConfig& config) : Screen(app), config_(config) {}
    void frame() override;

private:
    // A labelled row of buttons of which one is chosen. Returns the choice.
    int choice(const std::string& label, const std::vector<std::string>& options, int current,
               Rectangle row);
    void drawPreview(Rectangle area);

    GameConfig config_;
    chess::Board start_;
};

}  // namespace ui
