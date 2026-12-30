#include "MenuScreen.h"

#include <algorithm>
#include <cmath>

namespace ui {

void MenuScreen::frame() {
    Painter& p = app_.painter();
    const float width = static_cast<float>(GetScreenWidth());
    const float height = static_cast<float>(GetScreenHeight());

    const float margin = p.px(48);
    const float formWidth = p.px(340);
    const float formHeight = p.px(560);
    const float x = margin;
    float y = std::max(p.px(20), (height - formHeight) / 2);

    p.text("Chess", x + 2 * p.pixel(), y + 2 * p.pixel(), 54, theme::outline, true);
    p.text("Chess", x, y, 54, theme::accent, true);
    const chess::PieceType heroes[] = {chess::PieceType::Knight, chess::PieceType::King, chess::PieceType::Queen};
    for (int i = 0; i < 3; ++i)
        p.piece(heroes[i], i == 1 ? chess::Color::White : chess::Color::Black,
                x + formWidth - p.px(130) + i * p.px(48), y + p.px(34), p.px(76));
    y += p.px(84);

    const float rowStep = p.px(82);
    const auto row = [&] { return Rectangle{x, y, formWidth, p.px(42)}; };

    config_.opponent = static_cast<GameConfig::Opponent>(choice(
        "Opponent", {"Computer", "Coach", "Two players"}, static_cast<int>(config_.opponent), row()));
    y += rowStep;

    const bool coach = config_.opponent == GameConfig::Opponent::Coach;
    if (config_.opponent != GameConfig::Opponent::Person) {
        config_.side = static_cast<GameConfig::Side>(choice(
            "You play", {"White", "Black", "Random"}, static_cast<int>(config_.side), row()));
        y += rowStep;
        std::vector<std::string> levels{"Easy", "Medium", "Hard"};
        if (coach) levels.push_back("Adaptive");
        const int level = choice("Level", levels,
                                 coach && config_.adaptive ? 3 : static_cast<int>(config_.difficulty), row());
        if (coach) config_.adaptive = level == 3;
        if (level < 3) config_.difficulty = static_cast<chess::Difficulty>(level);
        y += rowStep;
    }

    const std::vector<chess::TimeControl> times{{0, 0}, {180, 2}, {300, 0}, {600, 0}, {900, 10}};
    int time = 0;
    for (int i = 0; i < static_cast<int>(times.size()); ++i) {
        if (times[i].baseSeconds == config_.time.baseSeconds) time = i;
    }
    time = choice("Clock (minutes + seconds per move)", {"Off", "3+2", "5+0", "10+0", "15+10"}, time, row());
    config_.time = times[time];
    y += rowStep;

    if (config_.opponent == GameConfig::Opponent::Person) {
        p.paragraph("Two people take turns on this computer.", x, y, formWidth, 15, theme::textMuted);
        y += 2 * rowStep;
    }

    const Rectangle start{x, y, formWidth, p.px(50)};
    if (button(p, start, "Start game", ButtonStyle::Primary) || IsKeyPressed(KEY_ENTER)) {
        app_.startGame(config_);
    }
    y += p.px(60);
    if (button(p, {x, y, formWidth, p.px(42)}, "Analysis board")) app_.showReview(chess::Game(), false);

    const float left = x + formWidth + margin;
    drawPreview({left, margin, width - left - margin, height - 2 * margin});
}

int MenuScreen::choice(const std::string& label, const std::vector<std::string>& options,
                       int current, Rectangle row) {
    Painter& p = app_.painter();
    p.text(label, row.x, row.y - p.px(2), 15, theme::textMuted);
    row.y += p.px(22);
    const float gap = p.px(6);
    const float count = static_cast<float>(options.size());
    const float width = (row.width - gap * (count - 1)) / count;
    for (int i = 0; i < static_cast<int>(options.size()); ++i) {
        const Rectangle r{row.x + i * (width + gap), row.y, width, row.height};
        if (button(p, r, options[i], i == current ? ButtonStyle::Selected : ButtonStyle::Normal))
            current = i;
    }
    return current;
}

// The starting position, seen from the side the player is about to take.
void MenuScreen::drawPreview(Rectangle area) {
    const float square = std::floor(std::min(area.width, area.height) / 8);
    if (square < 20) return;
    const float x = std::floor(area.x + (area.width - 8 * square) / 2);
    const float y = std::floor(area.y + (area.height - 8 * square) / 2);
    const bool fromBlack = config_.opponent != GameConfig::Opponent::Person &&
                           config_.side == GameConfig::Side::Black;
    app_.painter().boardFrame({x, y, 8 * square, 8 * square});
    for (int sq = 0; sq < 64; ++sq) {
        const int col = fromBlack ? 7 - chess::fileOf(sq) : chess::fileOf(sq);
        const int row = fromBlack ? chess::rankOf(sq) : 7 - chess::rankOf(sq);
        const Rectangle r{x + col * square, y + row * square, square, square};
        app_.painter().boardSquare(r, (col + row) % 2);
        const chess::Cell& c = start_.at(sq);
        if (!c.empty())
            app_.painter().piece(c.type, c.color, r.x + square / 2, r.y + square / 2, square);
    }
}

}  // namespace ui
