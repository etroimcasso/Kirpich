#pragma once

// Where the mode screen puts things, in viewport pixels, and where the mouse finds them.
//
// The carousel's places without its page arrows (render/screens/carousel/layout.h says how each is
// derived from the cell grid the settings screens share), and a body that runs two rows further, to
// row 17. Shared by the screen function, by the handler, and by the tests that read the screen back.

#include <cstddef>
#include <cstdint>

#include "render/background.h"             // kVisibleRows
#include "render/components/enable_row.h"  // kEnableY, enableRowAt
#include "render/components/cell_grid.h"  // optionPixels, optionHeadingX, kOptionHeadingY, kOptionCursorX
#include "systems/mode_screen.h"           // kModeScreenBodyFirstRow, kModeScreenBodyRows

namespace kirpich::render::mode_screen {

// The distance from one character to the next, and the cursor's place: on the enable row's line.
inline constexpr int kPitch   = kOptionCell;
inline constexpr int kCursorX = kOptionCursorX;
inline constexpr int kCursorY = kEnableY;

// The content draws over the backdrop.
inline constexpr std::int32_t kContentZ = 10;

// Where a title of `length` characters starts: centered on the heading row.
[[nodiscard]] constexpr int titleX(std::size_t length) noexcept { return optionHeadingX(length); }
inline constexpr int kTitleY = kOptionHeadingY;

// The body's first line on the cell grid, and how many lines it holds: row 17, the screen's last, is
// its last.
inline constexpr std::size_t kBodyFirstLine = systems::kModeScreenBodyFirstRow;
inline constexpr std::size_t kBodyRows      = systems::kModeScreenBodyRows;

static_assert(!enableRowAt(0, optionPixels(kBodyFirstLine)), "the enable row's band reaches the body");
static_assert(kBodyFirstLine + kBodyRows == kVisibleRows, "the body runs to the screen's last row");

}  // namespace kirpich::render::mode_screen
