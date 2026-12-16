#pragma once

// The icon editor's sidebar: the four icons down the column beside the canvas, the palette's dots in the colors
// the canvas is shown in, and under the palette's the
// name of the palette the canvas is shown under.

#include <cstdint>

#include "render/screens/icon_editor/icon_editor_state.h"
#include "render/tile_atlas.h"
#include "render/types.h"

namespace kirpich::render {

// The icons and the palette's name as the Palette screen writes it (paletteChoiceText,
// systems/palette_walk.h). The tool in use is in ink and the other two are dim; the palette is always in ink.
[[nodiscard]] Sprites Sidebar(const kirpich::IconEditorState& ui, const TileAtlas& atlas, std::uint8_t ramp);

// The palette icon's four dots in the colors the canvas is shown in (TileAtlas::previewShades), darkest to
// lightest, named `icon-dot-0` to `icon-dot-3`. They follow the canvas's palette as it is stepped.
[[nodiscard]] Regions PaletteDots(const TileAtlas& atlas);

// The brackets around the item the sidebar's cursor is on (SelectionCorners), named `icon-marker`, in the
// ramp's darkest shade: drawn while the sidebar has the focus and `blinkOn`, and nothing otherwise.
[[nodiscard]] Regions SidebarMarker(const kirpich::IconEditorState& ui, bool blinkOn,
                                    const TileAtlas& atlas, std::uint8_t ramp);

}  // namespace kirpich::render
