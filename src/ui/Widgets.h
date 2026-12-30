// Widgets.h - colours, fonts, piece drawing and buttons shared by all screens.
//
// Note: inside namespace ui, `Color` is raylib's RGBA colour. The side to play
// is always written `chess::Color`.
#pragma once

#include <map>
#include <string>
#include <vector>

#include "../ai/Coach.h"
#include "../engine/Types.h"
#include "raylib.h"

namespace ui {

namespace theme {
constexpr Color background{29, 37, 44, 255};
constexpr Color panel{39, 49, 58, 255};
constexpr Color panelRaised{52, 65, 76, 255};
constexpr Color panelHover{66, 81, 94, 255};
constexpr Color text{236, 240, 243, 255};
constexpr Color textMuted{160, 174, 185, 255};
constexpr Color textSoft{204, 213, 220, 255};
constexpr Color accent{232, 170, 66, 255};
constexpr Color accentHover{243, 188, 95, 255};
constexpr Color onAccent{36, 27, 10, 255};
constexpr Color lightSquare{232, 235, 236, 255};
constexpr Color darkSquare{118, 150, 171, 255};
constexpr Color lastMove{232, 190, 80, 120};
constexpr Color selected{232, 170, 66, 190};
constexpr Color check{214, 62, 50, 190};
constexpr Color target{24, 34, 42, 85};
constexpr Color hint{92, 190, 170, 200};
constexpr Color arrow{72, 168, 110, 215};
constexpr Color danger{222, 84, 70, 255};
constexpr Color ivory{240, 240, 236, 255};
constexpr Color ink{38, 42, 47, 255};
}  // namespace theme

// Loads text and pieces at the exact pixel size they are drawn at, which
// keeps them sharp at every window size.
class Fonts {
public:
    ~Fonts() { unload(); }
    bool load(const std::string& assetFolder);  // false if a file is missing
    void unload();
    // Resizing the window asks for many sizes in a row; this drops the old ones.
    // Call between frames only, because a frame may still be using them.
    void trim();

    const Font& text(int pixels, bool bold);
    // The white silhouette of a piece, to be tinted when drawn.
    const Texture2D& piece(chess::PieceType type, int pixels);

private:
    std::string folder_;
    // Keyed by (bold, size) and (piece type, size).
    std::map<std::pair<int, int>, Font> text_;
    std::map<std::pair<int, int>, Texture2D> pieces_;
};

// Drawing helpers that all screens use. All sizes are given in design units and
// multiplied by the display scale (150 % on many laptops).
class Painter {
public:
    explicit Painter(Fonts& fonts) : fonts_(fonts) {}

    void setScale(float s) { scale_ = s; }
    float px(float v) const { return v * scale_; }

    void text(const std::string& s, float x, float y, float size, Color c, bool bold = false);
    void textCentered(const std::string& s, Rectangle box, float size, Color c, bool bold = false);
    float textWidth(const std::string& s, float size, bool bold = false);

    // Draws a piece centred in a square with the given side length (in pixels).
    void piece(chess::PieceType type, chess::Color color, float cx, float cy, float square);

    void panel(Rectangle r, Color c, float radius = 8);

    // Splits text into lines no wider than `width` pixels.
    std::vector<std::string> wrap(const std::string& s, float width, float size, bool bold = false);
    // Draws wrapped text and returns its height. With draw = false, only measures.
    float paragraph(const std::string& s, float x, float y, float width, float size, Color c,
                    bool draw = true);

    // The round sign for a move grade: "??" on red for a blunder, and so on.
    void badge(chess::Grade grade, float cx, float cy, float radius);

private:
    const Font& font(float size, bool bold);

    Fonts& fonts_;
    float scale_ = 1.0f;
};

Color gradeColor(chess::Grade grade);

// An evaluation as text, seen from White: "+1.3", "-M4" or a final "1-0".
std::string scoreText(int whiteScore);

enum class ButtonStyle { Normal, Primary, Selected };

// Draws a button and returns true in the frame in which it is clicked.
bool button(Painter& p, Rectangle r, const std::string& label, ButtonStyle style = ButtonStyle::Normal,
            bool enabled = true, float textSize = 16);

}  // namespace ui
