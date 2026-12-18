#pragma once

// Luigi's raised arm on the big winner of a victory screen, as pixels.
//
// With its arms up, the lower part of the big Luigi's arm is on the head's lower tile, beside the bottom of his
// face. A player's icon stands where the head is and the head's tiles are left out (winnerHeadObjects,
// render/two_player_names.h), which takes that part of the arm with them. So a picture of it alone is drawn
// where that tile was (WinnerRaisedArms): 8 x 8, the left arm, and mirrored for the right.
//
// It is made from that tile on the link-cable sheet extracted from the player's cartridge, so no picture of
// the cartridge's is in a source file. Only which of its pixels are the arm is:
//
//   - every pixel starts transparent;
//   - a pixel kLuigiRaisedArmMask marks takes the tile's pixel, its dark shade drawn in the light one, and is
//     left transparent where the tile holds its lightest shade, the one an object does not draw.
//
// src/assets/winner_pictures.h writes the picture beside the extracted sheets whenever it is missing, and
// uploadTileAtlas loads it from there.

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>

#include <retropp/image.h>  // LoadedImage

#include "render/sheet_tile.h"
#include "state/player_profile.h"  // kLightestShade, kTransparentPixel

namespace kirpich::render {

inline constexpr int kRaisedArmSide = kSheetTileSide;

// A picture of the arm: one pixel a byte, row by row from the top left, each a shade from 0, the darkest, to
// kLightestShade, or kTransparentPixel.
using RaisedArmPixels = std::array<std::uint8_t, std::size_t{kRaisedArmSide} * kRaisedArmSide>;

// Which of the tile's pixels are the arm, one string a row: '#' is the arm's, '.' is the face's.
using RaisedArmMask = std::array<std::string_view, kRaisedArmSide>;

inline constexpr RaisedArmMask kLuigiRaisedArmMask{{
    "#.......",
    "#.......",
    "#.......",
    "##......",
    "###.....",
    "####....",
    "########",
    "########",
}};

// The arm made from `tile`, the lower tile of the big Luigi's head with its arms up.
[[nodiscard]] constexpr RaisedArmPixels raisedArmFromTile(const SheetTile& tile) noexcept {
    RaisedArmPixels out{};
    for (std::size_t y = 0; y < static_cast<std::size_t>(kRaisedArmSide); ++y) {
        for (std::size_t x = 0; x < static_cast<std::size_t>(kRaisedArmSide); ++x) {
            const std::size_t  i     = y * static_cast<std::size_t>(kRaisedArmSide) + x;
            const std::uint8_t lent  = tile[i];
            std::uint8_t       pixel = kirpich::kTransparentPixel;
            if (kLuigiRaisedArmMask[y][x] == '#' && lent < kirpich::kLightestShade) {
                pixel = lent == 1 ? std::uint8_t{2} : lent;
            }
            out[i] = pixel;
        }
    }
    return out;
}

// The arm made from its tile on a decoded link-cable sheet: the fourth part of
// SpriteId::JUMPING_LARGE_LUIGI_2. Nothing when linkCableTile finds no tile there.
[[nodiscard]] std::optional<RaisedArmPixels> raisedArmFromSheet(const retropp::LoadedImage& sheet);

}  // namespace kirpich::render
