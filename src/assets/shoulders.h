#pragma once

#include <cstdint>
#include <vector>

#include "render/shoulders_pixels.h"

// The two shoulders pictures beside the extracted graphics: assets/gfx/default/mario-shoulders.png and
// assets/gfx/default/luigi-shoulders.png.
//
// They are made from the extracted gameplay sheet (render/shoulders_pixels.h), so they are written by the game
// rather than read out of the ROM: whenever one is missing - on a first start, once the extraction has run, and
// on an installation from before the shoulders - it is made again. Nothing waits on them. A picture that
// cannot be made or written is logged and left missing, the game starts, and the big winner wears no
// shoulders (uploadTileAtlas, WinnerShoulders).

namespace kirpich::assets {

// The palette the pictures are saved in: the four shades as greys, darkest first, and a fifth entry,
// kTransparentPixel, with no alpha. The engine reads a sample back as the index it is.
inline constexpr std::uint8_t kShouldersPaletteGreys[] = {0, 32, 124, 156};

// `pixels` as the PNG the game saves.
[[nodiscard]] std::vector<std::uint8_t> shouldersPng(const render::ShouldersPixels& pixels);

// Make and write whichever of the two pictures is missing under the current retropp::assetRoot(). Never
// throws; a failure is logged as a warning.
void ensureShouldersPresent();

}  // namespace kirpich::assets
