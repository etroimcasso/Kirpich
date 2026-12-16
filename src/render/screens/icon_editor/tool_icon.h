#pragma once

// One of the icon editor's sidebar icons, 16 x 16: the pencil, the eyedropper, the fill, the palette or
// the pixel grid.
//
// It is four sprites, the quarters of one picture in the extras sheet (render/glyph_extras.h), through the
// font's object palettes, so it inks and dims as text does.

#include <cstdint>

#include "render/screens/icon_editor/icon_editor_state.h"  // SidebarItem
#include "render/tile_atlas.h"
#include "render/types.h"

namespace kirpich::render {

// The icon of `item` with its top-left corner at `x`, `y`, in ink, or in the ramp's light shade while `ink` is
// false. Its sprites are named `icon-tool-<item>-<quarter>`, both counted from 0, the quarters left to right
// and then down, so an icon that dims keeps its identity.
[[nodiscard]] Sprites ToolIcon(kirpich::SidebarItem item, bool ink, int x, int y, const TileAtlas& atlas,
                               std::uint8_t ramp);

}  // namespace kirpich::render
