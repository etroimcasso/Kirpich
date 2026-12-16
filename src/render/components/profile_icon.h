#pragma once

// A player's icon at its own size, 16 x 16, in the colors of whoever is looking at it.
//
// It is one sprite over the icon's uploaded sheet (render/icon_sheet.h), through the ramp's four shades,
// opaque: the lightest shade is a color of the icon, not a hole in it. Any screen that shows a player can
// use it.

#include <cstdint>
#include <string_view>

#include "render/icon_sheet.h"
#include "render/tile_atlas.h"
#include "render/types.h"

namespace kirpich::render {

// The icon with its top-left corner at `x`, `y`, as the one sprite `key`; nothing while `sheet` holds no
// upload.
[[nodiscard]] Sprites ProfileIcon(std::string_view key, int x, int y, const IconSheet& sheet,
                                  const TileAtlas& atlas, std::uint8_t ramp);

}  // namespace kirpich::render
