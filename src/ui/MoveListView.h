// MoveListView.h - the scrolling list of moves in two columns.
#pragma once

#include <optional>
#include <string>
#include <vector>

#include "Widgets.h"

namespace ui {

class MoveListView {
public:
    struct Item {
        std::string san;
        std::optional<chess::Grade> grade;
    };

    // Highlights item `current` (-1 for none) and keeps it in view when it
    // changes. Returns the index of an item that was clicked, or -1.
    int draw(Painter& p, Rectangle r, const std::vector<Item>& items, int current, bool active);

private:
    float scroll_ = 0;  // in rows from the top
    int lastCurrent_ = -2;
    std::size_t lastSize_ = 0;
};

}  // namespace ui
