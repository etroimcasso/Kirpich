#pragma once

// Where a carousel puts things, in viewport pixels, and where the mouse finds them.
//
// Every position is derived from the cell grid the settings screens share (systems/settings_screen.h,
// through render/components/cell_grid.h): the option's title centered on the heading row, the enable
// row on the settings screen's first row line (render/components/enable_row.h), the body centered one
// line to a row from kCarouselBodyFirstRow, the cursor on the cursor column of the enable row, and the
// page arrows where every screen in the family stands them (render/components/page_arrows.h, found by
// systems/page_arrows.h). Shared by the screen function, by the handler, and by the tests that read the
// screen back.

#include <cstddef>
#include <cstdint>

#include "render/components/enable_row.h"   // kEnableLine, kEnableY, enableRowAt
#include "render/components/cell_grid.h"   // optionPixels, optionHeadingX, kOptionHeadingY, kOptionCursorX
#include "render/components/page_arrows.h"  // kPageUpArrowY, kPageDownArrowY, kPageArrowCell
#include "systems/carousel_screen.h"        // kCarouselBodyFirstRow, kCarouselBodyRows

namespace kirpich::render::carousel {

// The distance from one character to the next, and the cursor's place: on the enable row's line.
inline constexpr int kPitch   = kOptionCell;
inline constexpr int kCursorX = kOptionCursorX;
inline constexpr int kCursorY = kEnableY;

// The content draws over the backdrop.
inline constexpr std::int32_t kContentZ = 10;

// Where a title of `length` characters starts: centered on the heading row.
[[nodiscard]] constexpr int titleX(std::size_t length) noexcept { return optionHeadingX(length); }
inline constexpr int kTitleY = kOptionHeadingY;

// The body's first line on the cell grid, and how many lines it holds: row 15 is its last.
inline constexpr std::size_t kBodyFirstLine = systems::kCarouselBodyFirstRow;
inline constexpr std::size_t kBodyRows      = systems::kCarouselBodyRows;

static_assert(kPageUpArrowY + kPageArrowCell <= kTitleY, "the up arrow runs into the title");
static_assert(!enableRowAt(0, optionPixels(kBodyFirstLine)), "the enable row's band reaches the body");
static_assert(optionPixels(kBodyFirstLine + kBodyRows) <= kPageDownArrowY, "the body runs into the down arrow");

}  // namespace kirpich::render::carousel
