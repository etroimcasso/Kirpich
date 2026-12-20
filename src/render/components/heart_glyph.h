#pragma once

// The heart, as a sprite: the glyph the round's own panel draws for heart mode, placed by pixel like a
// character of text.
//
// It is tile $27 (CharTile::HEART), the first tile of the block the gameplay art carries over from the
// copyright-and-title art, so it resolves to the same art under either. It is drawn through the plain object
// palette of `ramp`, whose lightest shade is see-through, so over a screen's plain backdrop it reads exactly as the
// background tile does. It stands at the depth text stands at, beside the letters it goes with.
//
// The statistics pages draw it after a heart position's value and past a heart record's value.

#include <cstdint>

#include "render/tile_atlas.h"
#include "render/types.h"

namespace kirpich::render {

// The heart with its top-left corner at (x, y), named `heart-<x>-<y>` as a glyph is named by its place.
[[nodiscard]] Sprites HeartGlyph(int x, int y, const TileAtlas& atlas, std::uint8_t ramp);

}  // namespace kirpich::render
