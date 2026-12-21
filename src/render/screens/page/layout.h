#pragma once

// Where a paged readout's frame puts things, in viewport pixels: the heading centered on the heading
// row every screen in the settings family uses (render/components/cell_grid.h), and the page arrows
// where every such screen stands them (render/components/page_arrows.h, found by
// systems/page_arrows.h). Shared by PageFrame and by an instance's screen function and tests.

#include <cstddef>
#include <cstdint>

#include "render/components/cell_grid.h"  // optionHeadingX, kOptionHeadingY, kOptionCell

namespace kirpich::render::page_screen {

// The distance from one character to the next.
inline constexpr int kPitch = kOptionCell;

// The content draws over the backdrop.
inline constexpr std::int32_t kContentZ = 10;

// Where a heading of `length` characters starts: centered on the heading row.
[[nodiscard]] constexpr int titleX(std::size_t length) noexcept { return optionHeadingX(length); }
inline constexpr int kTitleY = kOptionHeadingY;

}  // namespace kirpich::render::page_screen
