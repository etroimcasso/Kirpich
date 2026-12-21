#pragma once

// The cell grid the settings screens share, in viewport pixels.
//
// The settings screen, every screen it opens and the statistics screens lay their parts out on a grid of
// eight-pixel cells (systems/settings_screen.h): a row's label from column 3, an option's value from
// kOptionValueCol, a row's arrows at kOptionLeftArrowCol and kOptionRightArrowCol, the heading on
// kScreenTitleRow and the cursor on column 1. This header converts that grid to the viewport pixels a sprite
// is placed in, and gives the band in which the mouse finds a row (optionRowAt). A row that reads one of a
// list of options is the shared selector (render/components/selector.h), laid out on these columns by
// optionRowLayout or wideOptionRowLayout.

#include <cstddef>

#include "render/background.h"           // kVisibleCols
#include "render/components/selector.h"  // SelectorLayout
#include "systems/settings_screen.h"     // the grid

namespace kirpich::render {

// A cell's side, in viewport pixels, and so the distance from one character to the next.
inline constexpr int kOptionCell = 8;

// A run of cells, in viewport pixels.
[[nodiscard]] constexpr int optionPixels(std::size_t cells) noexcept {
    return static_cast<int>(cells) * kOptionCell;
}

// Where a heading of `length` characters starts: centered across the screen, rounding toward the
// left as the settings screen centers its own heading. A heading as wide as the screen starts at 0.
[[nodiscard]] constexpr int optionHeadingX(std::size_t length) noexcept {
    return length >= kVisibleCols ? 0 : optionPixels((kVisibleCols - length) / 2);
}

// The heading's row and the cursor's column, as every screen in the family places them.
inline constexpr int kOptionHeadingY = optionPixels(systems::kScreenTitleRow);
inline constexpr int kOptionCursorX  = optionPixels(systems::kCursorCol);

// A selector on grid line `line`: the label from column 3, the option from kOptionValueCol, the arrows on
// kOptionLeftArrowCol and kOptionRightArrowCol, at depth 0.
[[nodiscard]] constexpr SelectorLayout optionRowLayout(std::size_t line) noexcept {
    return {.labelX      = optionPixels(systems::kLabelCol),
            .leftArrowX  = optionPixels(systems::kOptionLeftArrowCol),
            .valueX      = optionPixels(systems::kOptionValueCol),
            .rightArrowX = optionPixels(systems::kOptionRightArrowCol),
            .y           = optionPixels(line),
            .arrowZ      = 0};
}

// Whether the pixel (x, y) is in the mouse's band for a row on grid line `line`: the screen's whole width and the
// row's whole pitch, centered on its line - the line above it, its own and the one below. Rows three lines apart, as
// a settings page lays them, so touch one another, and the mouse never falls between two of them.
[[nodiscard]] constexpr bool optionRowAt(std::size_t line, int x, int y) noexcept {
    return x >= 0 && x < optionPixels(kVisibleCols) && y >= optionPixels(line - 1) && y < optionPixels(line + 2);
}

// The same for a row whose option is too long for kOptionValueCol: the option from kWideOptionValueCol and
// the left arrow on kWideOptionLeftArrowCol; the label and the right arrow stay where they are.
[[nodiscard]] constexpr SelectorLayout wideOptionRowLayout(std::size_t line) noexcept {
    SelectorLayout layout = optionRowLayout(line);
    layout.leftArrowX     = optionPixels(systems::kWideOptionLeftArrowCol);
    layout.valueX         = optionPixels(systems::kWideOptionValueCol);
    return layout;
}

}  // namespace kirpich::render
