#pragma once

// A passage of prose, one line to a row, each line centered: the words under a carousel's or a mode screen's enable
// row that say what the option does.
//
// The lines are written already wrapped. Each stands on its own row of the cell grid the settings screens share,
// centered as a heading is (optionHeadingX, render/components/cell_grid.h). An empty line is a row left blank, which
// is how paragraphs are separated. A line wider than the screen's twenty cells is cut at twenty, and lines past the
// last row the caller allows are not drawn.

#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

#include "render/tile_atlas.h"
#include "render/types.h"

namespace kirpich::render {

// `lines`, the first on row `firstLine` of the cell grid and each after it one row lower, at most `rows` of them.
[[nodiscard]] Sprites BodyLines(std::span<const std::string_view> lines, std::size_t firstLine, std::size_t rows,
                                const TileAtlas& atlas, std::uint8_t ramp);

}  // namespace kirpich::render
