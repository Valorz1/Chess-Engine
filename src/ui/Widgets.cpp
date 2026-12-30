#include "Widgets.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <sstream>
#include <vector>

namespace ui {

// ------------------------------------------------------------------ Fonts

namespace {
const char* const kFiles[] = {"Lato-Regular.ttf", "Lato-Bold.ttf", "DejaVuSans.ttf"};
constexpr int kPieceBorder = 2;  // transparent pixels around each piece texture

// The solid chess symbols in Unicode, by piece type.
int pieceCodepoint(chess::PieceType t) {
    static constexpr int codepoints[] = {0, 0x265F, 0x265E, 0x265D, 0x265C, 0x265B, 0x265A};
    return codepoints[chess::index(t)];
}
}  // namespace

bool Fonts::load(const std::string& assetFolder) {
    folder_ = assetFolder;
    return std::all_of(std::begin(kFiles), std::end(kFiles),
                       [&](const char* f) { return FileExists((folder_ + f).c_str()); });
}

void Fonts::unload() {
    for (auto& entry : text_) UnloadFont(entry.second);
    for (auto& entry : pieces_) UnloadTexture(entry.second);
    text_.clear();
    pieces_.clear();
}

void Fonts::trim() {
    if (text_.size() + pieces_.size() > 100) unload();
}

const Font& Fonts::text(int pixels, bool bold) {
    pixels = std::max(pixels, 6);
    const auto key = std::make_pair(static_cast<int>(bold), pixels);
    const auto it = text_.find(key);
    if (it != text_.end()) return it->second;

    std::vector<int> codepoints;
    for (int c = 32; c < 127; ++c) codepoints.push_back(c);
    codepoints.push_back(0x2026);  // ellipsis
    Font font = LoadFontEx((folder_ + kFiles[bold]).c_str(), pixels, codepoints.data(),
                           static_cast<int>(codepoints.size()));
    SetTextureFilter(font.texture, TEXTURE_FILTER_BILINEAR);
    return text_.emplace(key, font).first->second;
}

const Texture2D& Fonts::piece(chess::PieceType type, int pixels) {
    pixels = std::max(pixels, 6);
    const auto key = std::make_pair(chess::index(type), pixels);
    const auto it = pieces_.find(key);
    if (it != pieces_.end()) return it->second;

    // Each piece gets its own texture. raylib can pack several into one, but it
    // drops glyphs without an error when they are few and large.
    Texture2D texture{};
    int codepoint = pieceCodepoint(type);
    int size = 0;
    unsigned char* data = LoadFileData((folder_ + kFiles[2]).c_str(), &size);
    if (GlyphInfo* glyph = LoadFontData(data, size, pixels, &codepoint, 1, FONT_DEFAULT)) {
        Image image = GenImageColor(glyph->image.width, glyph->image.height, WHITE);
        ImageAlphaMask(&image, glyph->image);
        // An empty border keeps the edges clean when drawn between two pixels.
        ImageResizeCanvas(&image, image.width + 2 * kPieceBorder, image.height + 2 * kPieceBorder,
                          kPieceBorder, kPieceBorder, BLANK);
        texture = LoadTextureFromImage(image);
        SetTextureFilter(texture, TEXTURE_FILTER_BILINEAR);
        SetTextureWrap(texture, TEXTURE_WRAP_CLAMP);
        UnloadImage(image);
        UnloadFontData(glyph, 1);
    }
    UnloadFileData(data);
    return pieces_.emplace(key, texture).first->second;
}

// ---------------------------------------------------------------- Painter

const Font& Painter::font(float size, bool bold) {
    // raylib measures a font from the top of its tallest letter to the bottom of
    // its lowest, which makes a given size look smaller than people expect.
    return fonts_.text(static_cast<int>(std::lround(px(size) * 1.14f)), bold);
}

void Painter::text(const std::string& s, float x, float y, float size, Color c, bool bold) {
    const Font& f = font(size, bold);
    DrawTextEx(f, s.c_str(), {std::round(x), std::round(y)}, static_cast<float>(f.baseSize), 0, c);
}

float Painter::textWidth(const std::string& s, float size, bool bold) {
    const Font& f = font(size, bold);
    return MeasureTextEx(f, s.c_str(), static_cast<float>(f.baseSize), 0).x;
}

void Painter::textCentered(const std::string& s, Rectangle box, float size, Color c, bool bold) {
    const float height = static_cast<float>(font(size, bold).baseSize);
    text(s, box.x + (box.width - textWidth(s, size, bold)) / 2, box.y + (box.height - height) / 2,
         size, c, bold);
}

void Painter::piece(chess::PieceType type, chess::Color color, float cx, float cy, float square) {
    const Texture2D& shape = fonts_.piece(type, static_cast<int>(std::lround(square)));

    // Centre each piece sideways and stand them all on the same base line.
    const float x = std::round(cx - shape.width / 2.0f);
    const float y = std::round(cy + square * 0.37f - shape.height + kPieceBorder);

    const bool white = color == chess::Color::White;
    const Color fill = white ? Color{253, 251, 246, 255} : theme::ink;
    const Color outline = white ? theme::ink : theme::ivory;

    // An outline is the same shape drawn in a ring of small offsets behind it.
    const float r = std::max(1.0f, square * (white ? 0.022f : 0.014f));
    constexpr int kSteps = 12;
    for (int i = 0; i < kSteps; ++i) {
        const float a = 2 * PI * i / kSteps;
        DrawTextureV(shape, {x + r * std::cos(a), y + r * std::sin(a)}, outline);
    }
    DrawTextureV(shape, {x, y}, fill);
}

void Painter::panel(Rectangle r, Color c, float radius) {
    const float shorter = std::min(r.width, r.height);
    DrawRectangleRounded(r, std::min(1.0f, 2 * px(radius) / shorter), 8, c);
}

std::vector<std::string> Painter::wrap(const std::string& s, float width, float size, bool bold) {
    std::vector<std::string> lines;
    std::istringstream words(s);
    std::string word, line;
    while (words >> word) {
        const std::string longer = line.empty() ? word : line + " " + word;
        if (!line.empty() && textWidth(longer, size, bold) > width) {
            lines.push_back(line);
            line = word;
        } else {
            line = longer;
        }
    }
    if (!line.empty()) lines.push_back(line);
    return lines;
}

float Painter::paragraph(const std::string& s, float x, float y, float width, float size, Color c,
                         bool draw) {
    const float lineHeight = px(size * 1.34f);
    float height = 0;
    for (const std::string& line : wrap(s, width, size)) {
        if (draw) text(line, x, y + height, size, c);
        height += lineHeight;
    }
    return height;
}

Color gradeColor(chess::Grade grade) {
    using chess::Grade;
    switch (grade) {
        case Grade::Brilliant: return {42, 190, 164, 255};
        case Grade::Great: return {104, 150, 204, 255};
        case Grade::Tricky: return {146, 120, 240, 255};
        case Grade::Book: return {196, 154, 116, 255};
        case Grade::Best: return {112, 184, 92, 255};
        case Grade::Excellent: return {112, 184, 92, 255};
        case Grade::Good: return {142, 178, 124, 255};
        case Grade::Inaccuracy: return {240, 196, 62, 255};
        case Grade::Mistake: return {242, 152, 74, 255};
        case Grade::Miss: return {244, 122, 116, 255};
        case Grade::Blunder: break;
    }
    return {226, 66, 54, 255};
}

void Painter::badge(chess::Grade grade, float cx, float cy, float r) {
    using chess::Grade;
    DrawCircleV({cx, cy}, r, gradeColor(grade));
    const float stroke = std::max(1.5f, r * 0.24f);
    const auto line = [&](float x1, float y1, float x2, float y2) {
        const Vector2 a{cx + x1 * r, cy + y1 * r}, b{cx + x2 * r, cy + y2 * r};
        DrawLineEx(a, b, stroke, WHITE);
        DrawCircleV(a, stroke / 2, WHITE);
        DrawCircleV(b, stroke / 2, WHITE);
    };
    const char* sign = nullptr;
    switch (grade) {
        case Grade::Brilliant: sign = "!!"; break;
        case Grade::Great: sign = "!"; break;
        case Grade::Tricky: sign = "!?"; break;
        case Grade::Inaccuracy: sign = "?!"; break;
        case Grade::Mistake: sign = "?"; break;
        case Grade::Blunder: sign = "??"; break;
        case Grade::Best:
            for (int i = 0; i < 5; ++i) {  // a five-pointed star
                const auto point = [&](float turn, float radius) {
                    const float a = turn * 2 * PI / 5 - PI / 2;
                    return Vector2{cx + radius * r * std::cos(a), cy + radius * r * std::sin(a)};
                };
                const float n = static_cast<float>(i);
                DrawTriangle({cx, cy}, point(n + 0.5f, 0.27f), point(n, 0.66f), WHITE);
                DrawTriangle({cx, cy}, point(n, 0.66f), point(n - 0.5f, 0.27f), WHITE);
            }
            break;
        case Grade::Excellent:
        case Grade::Good:
            line(-0.42f, 0.04f, -0.10f, 0.36f);
            line(-0.10f, 0.36f, 0.44f, -0.30f);
            break;
        case Grade::Book:
            DrawRectangleRec({cx - 0.52f * r, cy - 0.36f * r, 0.46f * r, 0.72f * r}, WHITE);
            DrawRectangleRec({cx + 0.06f * r, cy - 0.36f * r, 0.46f * r, 0.72f * r}, WHITE);
            break;
        case Grade::Miss:
            line(-0.32f, -0.32f, 0.32f, 0.32f);
            line(-0.32f, 0.32f, 0.32f, -0.32f);
            break;
    }
    if (sign) {
        const float size = 1.35f * r / scale_;
        const float height = static_cast<float>(font(size, true).baseSize);
        text(sign, cx - textWidth(sign, size, true) / 2, cy - height / 2, size, WHITE, true);
    }
}

std::string scoreText(int whiteScore) {
    if (chess::Search::isMateScore(whiteScore)) {
        const int moves = (chess::Search::kMate - std::abs(whiteScore) + 1) / 2;
        if (moves == 0) return whiteScore > 0 ? "1-0" : "0-1";
        return (whiteScore > 0 ? "M" : "-M") + std::to_string(moves);
    }
    char buffer[16];
    std::snprintf(buffer, sizeof buffer, "%+.1f", whiteScore / 100.0);
    return std::string(buffer) == "-0.0" || std::string(buffer) == "+0.0" ? "0.0" : buffer;
}

// ----------------------------------------------------------------- button

bool button(Painter& p, Rectangle r, const std::string& label, ButtonStyle style, bool enabled,
            float textSize) {
    const bool hover = enabled && CheckCollisionPointRec(GetMousePosition(), r);
    Color fill = hover ? theme::panelHover : theme::panelRaised;
    Color ink = theme::text;
    if (style != ButtonStyle::Normal) {
        fill = hover ? theme::accentHover : theme::accent;
        ink = theme::onAccent;
    }
    if (!enabled) {
        fill = theme::panel;
        ink = Fade(theme::textMuted, 0.55f);
    }
    p.panel(r, fill, 6);
    p.textCentered(label, r, textSize, ink, style != ButtonStyle::Normal);
    return hover && IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
}

}  // namespace ui
