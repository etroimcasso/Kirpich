#pragma once

// Where the statistics pages put things for the mouse, in viewport pixels.
//
// A page's picker rows stand one under the other from kStatsPickerFirstRow
// (render/screens/stats_pages/stats_pages.h), each its own line of the cell grid the settings screens share.
// The heading and the page arrows are the paged readout's frame (render/screens/page/layout.h).

#include <cstddef>
#include <optional>

#include "render/background.h"                       // kVisibleCols
#include "render/components/cell_grid.h"            // optionPixels, kOptionCell
#include "render/components/page_arrows.h"           // kPageUpArrowY, kPageArrowCell
#include "render/screens/stats_pages/stats_pages.h"  // kStatsPickerFirstRow, kStatsPickerStride, kStatsPickerMaxRows

namespace kirpich::render::stats_pages {

inline constexpr int kScreenWidth = optionPixels(kVisibleCols);

// The top of picker row `row`'s line.
[[nodiscard]] constexpr int pickerRowY(std::size_t row) noexcept {
    return optionPixels(systems::kStatsPickerFirstRow + systems::kStatsPickerStride * row);
}

// The picker row under the point (x, y): each row its own line, the screen's whole width. Whether a branch
// has that many rows is the caller's to check (systems::statsPickerRowCount).
[[nodiscard]] constexpr std::optional<std::size_t> pickerRowAt(int x, int y) noexcept {
    if (x < 0 || x >= kScreenWidth) {
        return std::nullopt;
    }
    for (std::size_t row = 0; row < systems::kStatsPickerMaxRows; ++row) {
        if (y >= pickerRowY(row) && y < pickerRowY(row) + kOptionCell) {
            return row;
        }
    }
    return std::nullopt;
}

static_assert(pickerRowAt(0, pickerRowY(0)) == 0 && pickerRowAt(kScreenWidth - 1, pickerRowY(1)) == 1 &&
                  !pickerRowAt(0, pickerRowY(0) - 1) &&
                  !pickerRowAt(0, pickerRowY(systems::kStatsPickerMaxRows - 1) + kOptionCell) &&
                  !pickerRowAt(kScreenWidth, pickerRowY(0)),
              "the mouse finds each picker row on its own line and nowhere else");
static_assert(pickerRowY(0) >= kPageUpArrowY + kPageArrowCell + kOptionCell,
              "the picker's first row reaches the heading");

}  // namespace kirpich::render::stats_pages
