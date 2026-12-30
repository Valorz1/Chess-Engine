#include "MoveListView.h"

#include <algorithm>
#include <cmath>

namespace ui {

int MoveListView::draw(Painter& p, Rectangle r, const std::vector<Item>& items, int current,
                       bool active) {
    const float rowHeight = p.px(26);
    const float rows = static_cast<float>((items.size() + 1) / 2);
    const float visible = std::max(1.0f, std::floor(r.height / rowHeight));
    const float maxScroll = std::max(0.0f, rows - visible);
    const Vector2 mouse = GetMousePosition();
    const bool inside = CheckCollisionPointRec(mouse, r);

    if (inside && active) scroll_ -= GetMouseWheelMove() * 2;
    if (current != lastCurrent_ || items.size() != lastSize_) {
        const float row = std::floor(static_cast<float>(std::max(current, 0)) / 2);
        scroll_ = std::clamp(scroll_, row - visible + 1, row);
    }
    lastCurrent_ = current;
    lastSize_ = items.size();
    scroll_ = std::clamp(std::round(scroll_), 0.0f, maxScroll);

    int clicked = -1;
    BeginScissorMode(static_cast<int>(r.x), static_cast<int>(r.y), static_cast<int>(r.width),
                     static_cast<int>(r.height));
    const float columnWidth = (r.width - p.px(56)) / 2;
    for (int i = 0; i < static_cast<int>(items.size()); ++i) {
        const float y = r.y + (static_cast<float>(i / 2) - scroll_) * rowHeight;
        if (y < r.y - 1 || y + rowHeight > r.y + r.height + 1) continue;
        if (i % 2 == 0)
            p.text(std::to_string(i / 2 + 1) + ".", r.x + p.px(10), y + p.px(4), 15, theme::textMuted);

        const float x = r.x + p.px(52) + (i % 2) * columnWidth;
        const bool isCurrent = i == current;
        const float width = p.textWidth(items[i].san, 16, isCurrent);
        const Rectangle box{x - p.px(8), y, width + p.px(16), rowHeight};
        const bool hover = active && inside && CheckCollisionPointRec(mouse, box);
        if (isCurrent || hover) p.block(box, isCurrent ? theme::panelHover : theme::panelRaised);
        if (hover && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) clicked = i;
        p.text(items[i].san, x, y + p.px(4), 16, theme::text, isCurrent);
        if (items[i].grade)
            p.block({x + width + p.px(13), y + rowHeight / 2 - p.px(4), p.px(8), p.px(8)}, gradeColor(*items[i].grade));
    }
    EndScissorMode();

    if (maxScroll > 0) {
        const float thumb = std::max(p.px(24), r.height * visible / rows);
        p.block({r.x + r.width - p.px(3), r.y + (r.height - thumb) * scroll_ / maxScroll, p.px(4), thumb},
                theme::panelHover);
    }
    return clicked;
}

}  // namespace ui
