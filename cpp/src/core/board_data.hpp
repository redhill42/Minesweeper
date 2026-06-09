#pragma once

#include "cell.hpp"
#include <vector>
#include <utility>
#include <QColor>

namespace minesweeper {

class BoardData {
public:
    virtual ~BoardData() = default;

    // Returns the display grid as character codes:
    // '0'-'8' = revealed digit, ' ' = blank, 'x' = hidden mine,
    // 'X' = boomed mine, 'm' = flag, 'w' = wrong flag.
    virtual std::vector<std::vector<int>> getField() const = 0;

    // Color overlay: translucent rectangles painted over cells.
    // Each entry is (color, list_of_cells).
    virtual std::vector<std::pair<QColor, std::vector<Cell>>> getColorMap() const = 0;
};

} // namespace minesweeper
