#pragma once

// The statistics pages' lines, as sprites: a labeled figure, a labeled piece of text, and a number in a
// field of its own.
//
// A figure's label starts on kStatsLabelCol and its value ends on kStatsValueEndCol
// (render/screens/stats_pages/stats_pages.h), so the numbers line up down the page however wide each one
// is. Every place is a cell of the grid the settings screens share, at eight pixels a cell.
//
// A number is drawn by the printer's law (drawNumber, systems/readouts.h): in a field of `2 × digitPairs`
// cells, right-aligned, its leading zeros left blank, the digits above the field's width dropped, and zero
// drawn as `0`. So a figure's width has to be chosen for what it draws.

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>

#include "render/tile_atlas.h"
#include "render/types.h"

namespace kirpich::render {

// `value` as the printer draws it in a field of `2 × digitPairs` cells: the decimal of what fits, with no
// leading zeros, and `0` for zero. At most ten digits, which is every value a 32-bit count reaches.
[[nodiscard]] std::string statNumberText(std::uint32_t value, std::uint8_t digitPairs);

// `value` in a field of `2 × digitPairs` cells starting at column `col` of line `line`.
[[nodiscard]] Sprites StatNumber(std::uint32_t value, std::uint8_t digitPairs, std::size_t col,
                                 std::size_t line, const TileAtlas& atlas, std::uint8_t ramp);

// One labeled figure on line `line`: the label from kStatsLabelCol, the value's field ending on
// kStatsValueEndCol.
[[nodiscard]] Sprites StatLine(std::string_view label, std::uint32_t value, std::uint8_t digitPairs,
                               std::size_t line, const TileAtlas& atlas, std::uint8_t ramp);

// The same line with text instead of a number - a duration, a combination, or a name. The value ends on
// kStatsValueEndCol; one wider than the room left starts at the label's own column instead.
[[nodiscard]] Sprites StatTextLine(std::string_view label, std::string_view value, std::size_t line,
                                   const TileAtlas& atlas, std::uint8_t ramp);

}  // namespace kirpich::render
