#pragma once

// The warning icon: a 16x16 picture of an upward arrow's outline with an exclamation mark inside it,
// as four sprites - the four quarters of the picture in the extras sheet (render/glyph_extras.h). It
// inks through the font's object palette in the ramp's darkest shade, as text does. The warning notice
// (warning_notice.h) draws it beside its words.

#include <cstdint>

#include "render/tile_atlas.h"
#include "render/types.h"

namespace kirpich::render {

// The depth of the icon's sprites in their layer: beneath the words' (Glyphs draws at 20), though a notice's
// words never overlap it.
inline constexpr int kWarningIconSpriteZ = 10;

// The icon with its top-left corner at `x`, `y`. Its sprites are keyed link-warn-tl, link-warn-tr,
// link-warn-bl and link-warn-br.
[[nodiscard]] Sprites WarningIcon(int x, int y, const TileAtlas& atlas, std::uint8_t ramp);

}  // namespace kirpich::render
