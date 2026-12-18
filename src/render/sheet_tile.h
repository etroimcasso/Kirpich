#pragma once

// One tile read off the link-cable sheet extracted from the player's cartridge. The pictures made from the big
// winner's own tiles start from one (render/raised_hand_pixels.h, render/raised_arm_pixels.h).

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>

#include <retropp/image.h>  // LoadedImage

namespace kirpich::render {

// One tile of a sheet: 8 x 8, one pixel a byte, row by row from the top left, each a shade from 0, the darkest,
// to kLightestShade, which an object does not draw.
inline constexpr int kSheetTileSide = 8;
using SheetTile = std::array<std::uint8_t, std::size_t{kSheetTileSide} * kSheetTileSide>;

// The tile the game names `index` while the link-cable art is loaded, out of a decoded link-cable sheet. An
// index past the lightest shade reads as the lightest. Nothing when the image is not indexed or holds fewer
// indices than pixels, when it is narrower than a tile or too short for this one, or when the tile is not on
// the link-cable sheet.
[[nodiscard]] std::optional<SheetTile> linkCableTile(const retropp::LoadedImage& sheet, std::uint8_t index);

// The link-cable sheet extracted from the player's cartridge, decoded, or nothing when the file is missing or
// will not decode, which is logged as a warning. Reads and decodes the file on every call.
[[nodiscard]] std::optional<retropp::LoadedImage> linkCableSheet();

}  // namespace kirpich::render
