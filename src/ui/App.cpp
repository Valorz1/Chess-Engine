#include "App.h"

#include <algorithm>
#include <string>

#include "GameScreen.h"
#include "MenuScreen.h"
#include "ReviewScreen.h"

namespace ui {

App::App() {
    SetTraceLogLevel(LOG_WARNING);
    SetConfigFlags(FLAG_WINDOW_RESIZABLE | FLAG_MSAA_4X_HINT | FLAG_VSYNC_HINT);
    InitWindow(1120, 720, "Chess");
    SetTargetFPS(60);
    SetExitKey(KEY_NULL);  // escape should not quit in the middle of a game

    // windows and linux count in real pixels, so on a display set to 150 % the
    // window must be made 1.5 times larger. macos does this by itself.
#ifndef __APPLE__
    const int monitor = GetCurrentMonitor();
    const float maxWidth = GetMonitorWidth(monitor) * 0.95f;
    const float maxHeight = GetMonitorHeight(monitor) * 0.88f;
    float scale = std::max(1.0f, GetWindowScaleDPI().x);
    if (maxWidth > 0 && maxHeight > 0) {
        scale = std::max(0.8f, std::min({scale, maxWidth / 1120, maxHeight / 720}));
    }
    painter_.setScale(scale);
    const int width = static_cast<int>(1120 * scale), height = static_cast<int>(720 * scale);
    if (width != GetScreenWidth() || height != GetScreenHeight()) {
        SetWindowSize(width, height);
        SetWindowPosition((GetMonitorWidth(monitor) - width) / 2,
                          (GetMonitorHeight(monitor) - height) / 2);
    }
    SetWindowMinSize(static_cast<int>(900 * scale), static_cast<int>(640 * scale));
#else
    SetWindowMinSize(900, 640);
#endif

    assetsFound_ = fonts_.load(std::string(GetApplicationDirectory()) + "assets/");
    showMenu();
}

App::~App() {
    // fonts live on the graphics card, so release them before the window goes.
    screen_.reset();
    next_.reset();
    fonts_.unload();
    CloseWindow();
}

void App::showMenu() { next_ = std::make_unique<MenuScreen>(*this, config_); }

void App::startGame(const GameConfig& config) {
    config_ = config;
    next_ = std::make_unique<GameScreen>(*this, config_);
}

void App::showReview(const chess::Game& game, bool flipped) {
    next_ = std::make_unique<ReviewScreen>(*this, game, flipped);
}

void App::run() {
    while (!WindowShouldClose()) {
        if (next_) screen_ = std::move(next_);
        fonts_.trim();
        BeginDrawing();
        ClearBackground(theme::background);
        const int tile = static_cast<int>(painter_.px(32));
        for (int y = 0; y * tile < GetScreenHeight(); ++y)
            for (int x = y % 2; x * tile < GetScreenWidth(); x += 2)
                DrawRectangle(x * tile, y * tile, tile, tile, theme::backgroundTile);
        if (assetsFound_) {
            screen_->frame();
        } else {
            DrawText("The \"assets\" folder is missing.", 40, 40, 30, theme::text);
            DrawText("Keep it in the same folder as the chess program.", 40, 85, 20,
                     theme::textMuted);
        }
        EndDrawing();
    }
}

}  // namespace ui
