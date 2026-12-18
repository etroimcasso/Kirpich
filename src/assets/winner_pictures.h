#pragma once

#include <cstdint>
#include <span>
#include <vector>

// The pictures the game makes for the big winner of a victory screen, beside the extracted graphics:
// assets/gfx/default/mario-shoulders.png, assets/gfx/default/luigi-shoulders.png,
// assets/gfx/default/luigi-shoulders-arms-up.png, assets/gfx/default/mario-raised-hand.png and
// assets/gfx/default/luigi-raised-arm.png.
//
// They are made from the extracted sheets (render/shoulders_pixels.h, render/raised_hand_pixels.h,
// render/raised_arm_pixels.h), so they are written by the game rather than read out of the ROM: whenever one
// is missing - on a first start, once the extraction has run, and on an installation from before the picture -
// it is made again. Nothing waits on them. A picture that cannot be made or written is logged and left missing,
// the game starts, and the big winner goes without it (uploadTileAtlas, WinnerShoulders, WinnerRaisedHands,
// WinnerRaisedArms).

namespace kirpich::assets {

// The palette the pictures are saved in: the four shades as greys, darkest first, and a fifth entry,
// kTransparentPixel, with no alpha. The engine reads a sample back as the index it is.
inline constexpr std::uint8_t kWinnerPicturePaletteGreys[] = {0, 32, 124, 156};

// `pixels`, `width` across and `height` down, as the PNG the game saves: one pixel a byte, row by row from the
// top left, each a shade or kTransparentPixel.
[[nodiscard]] std::vector<std::uint8_t> winnerPicturePng(std::span<const std::uint8_t> pixels, int width,
                                                         int height);

// Make and write whichever of the pictures is missing under the current retropp::assetRoot(). Never throws; a
// failure is logged as a warning.
void ensureWinnerPicturesPresent();

}  // namespace kirpich::assets
