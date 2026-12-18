#pragma once

// Mario's raised hand on the big winner of a victory screen, as pixels.
//
// With its arms up, the big Mario's hand is drawn by two objects: the tile beside its head, and the head's lower
// tile, which carries the hand's inner edge. A player's icon stands where the head is and the head's tiles are
// left out (winnerHeadObjects, render/two_player_names.h), which takes that edge with them. So a picture of
// the whole hand is drawn in place of the hand's own object (WinnerRaisedHands): 16 x 8, the left hand, and
// mirrored for the right.
//
// It is made from the hand's tile on the link-cable sheet extracted from the player's cartridge, so no picture
// of the cartridge's is in a source file. Only the pixels drawn over it are:
//
//   - every pixel starts transparent;
//   - the left eight columns take the tile's pixels that are not its lightest shade, the one an object does not
//     draw;
//   - then every pixel kMarioRaisedHandArt names takes that value, a transparent one included.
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

inline constexpr int         kRaisedHandWidth  = 16;
inline constexpr int         kRaisedHandHeight = 8;
inline constexpr std::size_t kRaisedHandPixels = std::size_t{kRaisedHandWidth} * kRaisedHandHeight;

// A picture of the hand: one pixel a byte, row by row from the top left, each a shade from 0, the darkest, to
// kLightestShade, or kTransparentPixel.
using RaisedHandPixels = std::array<std::uint8_t, kRaisedHandPixels>;

// The pixels drawn over the tile's, one string a row: '.' keeps the pixel, a digit is that value - a shade, or 4
// for kTransparentPixel.
using RaisedHandArt = std::array<std::string_view, kRaisedHandHeight>;
static_assert(kirpich::kTransparentPixel == 4, "the art spells a transparent pixel as the digit 4");

inline constexpr RaisedHandArt kMarioRaisedHandArt{{
    "................",
    "................",
    "......000.......",
    ".....03330......",
    "......3330......",
    "....403303......",
    "....4033330.....",
    ".....403330.....",
}};

// The hand made from `tile`, the tile beside the head of the big Mario with its arms up.
[[nodiscard]] constexpr RaisedHandPixels raisedHandFromTile(const SheetTile& tile) noexcept {
    RaisedHandPixels out{};
    for (int y = 0; y < kRaisedHandHeight; ++y) {
        for (int x = 0; x < kRaisedHandWidth; ++x) {
            std::uint8_t pixel = kirpich::kTransparentPixel;
            if (x < kSheetTileSide) {
                const std::uint8_t lent = tile[static_cast<std::size_t>(y * kSheetTileSide + x)];
                if (lent < kirpich::kLightestShade) {
                    pixel = lent;
                }
            }
            const char drawn = kMarioRaisedHandArt[static_cast<std::size_t>(y)][static_cast<std::size_t>(x)];
            if (drawn != '.') {
                pixel = static_cast<std::uint8_t>(drawn - '0');
            }
            out[static_cast<std::size_t>(y * kRaisedHandWidth + x)] = pixel;
        }
    }
    return out;
}

// The hand made from its tile on a decoded link-cable sheet: the third part of
// SpriteId::JUMPING_LARGE_MARIO_2. Nothing when linkCableTile finds no tile there.
[[nodiscard]] std::optional<RaisedHandPixels> raisedHandFromSheet(const retropp::LoadedImage& sheet);

}  // namespace kirpich::render
