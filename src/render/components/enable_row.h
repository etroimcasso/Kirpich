#pragma once

// Where the enable row stands: the one row a carousel and a mode screen carry, turning their option on and off.
//
// The row is the shared selector (render/components/selector.h, systems/selector.h) labeled `enable`, reading `off`
// or `on`, laid out on the settings screen's first row line and its option columns, so it lines up with the row the
// player chose to open the screen. Its arrows say which way the value can still move: the left arrow while it is on,
// the right arrow while it is off.
//
// For the mouse the row holds the screen's whole width and its whole pitch, centered on its line - the line above
// it, its own and the one below - the band the settings screen gives each of its rows.

#include <array>
#include <cstddef>
#include <string_view>

#include "render/background.h"             // kVisibleCols
#include "render/components/cell_grid.h"  // optionPixels, kOptionHeadingY, kOptionCell
#include "render/components/selector.h"    // SelectorLayout
#include "systems/settings_screen.h"       // kSettingsFirstRow, kLabelCol, the option columns

namespace kirpich::render {

// The row's line on the cell grid, and the top of that line in viewport pixels.
inline constexpr std::size_t kEnableLine = systems::kSettingsFirstRow;
inline constexpr int         kEnableY    = optionPixels(kEnableLine);

// The row's label and its two options, in the order Left and Right step them: off, then on.
inline constexpr std::string_view                kEnableLabel = "enable";
inline constexpr std::array<std::string_view, 2> kEnableOptions{"off", "on"};
inline constexpr int                             kEnableOptionCount = static_cast<int>(kEnableOptions.size());

// The selector's place: the label from the label column, the option from the value column, the arrows on the
// columns every option row shares.
inline constexpr SelectorLayout kEnableRowLayout = optionRowLayout(kEnableLine);

// Where a flag stands among the options - `off` at 0, `on` at 1 - and the option that reads it.
[[nodiscard]] constexpr int enableIndex(bool enabled) noexcept {
    return enabled ? 1 : 0;
}
[[nodiscard]] constexpr std::string_view enableOption(bool enabled) noexcept {
    return kEnableOptions[static_cast<std::size_t>(enableIndex(enabled))];
}

// Whether the pixel (x, y) of the screen is on the row's band.
[[nodiscard]] constexpr bool enableRowAt(int x, int y) noexcept {
    return x >= 0 && x < optionPixels(kVisibleCols) && y >= optionPixels(kEnableLine - 1) &&
           y < optionPixels(kEnableLine + 2);
}

static_assert(optionPixels(kEnableLine - 1) >= kOptionHeadingY + kOptionCell,
              "the enable row's band reaches the heading");
static_assert(enableRowAt(0, kEnableY) && enableRowAt(optionPixels(kVisibleCols) - 1, kEnableY - 1) &&
                  !enableRowAt(0, optionPixels(kEnableLine + 2)) && !enableRowAt(optionPixels(kVisibleCols), kEnableY),
              "the mouse finds the enable row on its band and nowhere else");

}  // namespace kirpich::render
