#pragma once

// Four flat 8x8 cells, one per shade, drawn here and uploaded as a sheet of their own.
//
// The game's art has no solid-color tile. A grid whose every cell is one flat shade - the icon editor's
// canvas - is drawn from these: cell `i` is index `i` at every pixel, so through a four-entry palette it is
// that palette's entry `i`, filled. Index 0 is the darkest shade, as the tile sheets number theirs.
// uploadTileAtlas uploads the sheet once (TileAtlas::solid), with no index see-through.

#include <array>
#include <cstddef>
#include <cstdint>

namespace kirpich::render {

inline constexpr int kSolidCellSide    = 8;
inline constexpr int kSolidCellCount   = 4;
inline constexpr int kSolidSheetWidth  = kSolidCellCount * kSolidCellSide;
inline constexpr int kSolidSheetHeight = kSolidCellSide;

using SolidSheet = std::array<std::uint8_t, std::size_t{kSolidSheetWidth} * kSolidSheetHeight>;

// The sheet as one index plane, row by row: the cells side by side, cell `i` starting at column
// `i * kSolidCellSide`.
[[nodiscard]] constexpr SolidSheet solidCellSheet() noexcept {
    SolidSheet sheet{};
    for (std::size_t at = 0; at < sheet.size(); ++at) {
        sheet[at] = static_cast<std::uint8_t>(at % kSolidSheetWidth / kSolidCellSide);
    }
    return sheet;
}

}  // namespace kirpich::render
