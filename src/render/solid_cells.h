#pragma once

// Four flat 8x8 cells, one per shade, and a checkered one for a transparent pixel, drawn here and uploaded as a
// sheet of their own.
//
// The game's art has no solid-color tile. A grid whose every cell is one flat shade - the icon editor's
// canvas - is drawn from these: cell `i` of the first four is index `i` at every pixel, so through a four-entry
// palette it is that palette's entry `i`, filled. Index 0 is the darkest shade, as the tile sheets number theirs.
// Cell kTransparentCell, which is the number a transparent pixel of an icon holds (kTransparentPixel,
// state/player_profile.h), is a checkerboard in squares kCheckerSide a side, which is how the canvas shows a pixel
// nothing is drawn on. It is drawn through a palette of its own, grey and white whatever palette the canvas is
// shown in (kCheckerColors, TileAtlas::transparentChecker), so it never reads as one of the icon's shades.
// uploadTileAtlas uploads the sheet once (TileAtlas::solid), with no index see-through.

#include <array>
#include <cstddef>
#include <cstdint>

#include <retropp/palette.h>  // Rgba8

#include "state/player_profile.h"  // kTransparentPixel

namespace kirpich::render {

inline constexpr int kSolidCellSide    = 8;
inline constexpr int kSolidCellCount   = 5;
inline constexpr int kSolidSheetWidth  = kSolidCellCount * kSolidCellSide;
inline constexpr int kSolidSheetHeight = kSolidCellSide;

// The checkered cell, and the side of each of its squares.
inline constexpr std::uint8_t kTransparentCell = kirpich::kTransparentPixel;
inline constexpr int          kCheckerSide     = 4;

static_assert(kTransparentCell == kSolidCellCount - 1, "the checkered cell is the sheet's last");

// The checkered cell's two indices, grey at its top left corner and then white, and the palette they are drawn
// through.
inline constexpr std::uint8_t kCheckerFirstShade  = 0;
inline constexpr std::uint8_t kCheckerSecondShade = 1;

inline constexpr retropp::Rgba8                kCheckerGrey{.r = 192, .g = 192, .b = 192, .a = 255};
inline constexpr retropp::Rgba8                kCheckerWhite{.r = 255, .g = 255, .b = 255, .a = 255};
inline constexpr std::array<retropp::Rgba8, 2> kCheckerColors{kCheckerGrey, kCheckerWhite};

using SolidSheet = std::array<std::uint8_t, std::size_t{kSolidSheetWidth} * kSolidSheetHeight>;

// The sheet as one index plane, row by row: the cells side by side, cell `i` starting at column
// `i * kSolidCellSide`.
[[nodiscard]] constexpr SolidSheet solidCellSheet() noexcept {
    SolidSheet sheet{};
    for (std::size_t at = 0; at < sheet.size(); ++at) {
        const int x    = static_cast<int>(at % kSolidSheetWidth);
        const int y    = static_cast<int>(at / kSolidSheetWidth);
        const int cell = x / kSolidCellSide;
        if (cell == kTransparentCell) {
            const bool first = ((x % kSolidCellSide) / kCheckerSide + y / kCheckerSide) % 2 == 0;
            sheet[at]        = first ? kCheckerFirstShade : kCheckerSecondShade;
        } else {
            sheet[at] = static_cast<std::uint8_t>(cell);
        }
    }
    return sheet;
}

}  // namespace kirpich::render
