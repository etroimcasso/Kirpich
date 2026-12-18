#pragma once

// The icon editor's sidebar: the icons down the column beside the canvas, with the pencil's tip, what
// the dropper holds and the bucket's paint in the shade being drawn with and the palette's dots in the canvas's colors, and under the palette's the
// name of the palette the canvas is shown under.

#include <cstdint>

#include "render/screens/icon_editor/icon_editor_state.h"
#include "render/tile_atlas.h"
#include "render/types.h"

namespace kirpich::render {

// The icons, the line that sets the tools apart from the options under them, and the palette's name as the Palette screen writes it (paletteChoiceText,
// systems/palette_walk.h). The tool in use is in ink and the other two are dim; the
// palette is in ink, and the grid's is while the grid is drawn. While the DMG look holds the palette its icon is dim
// and `dmg` stands in its name's place, in ink: the handheld's green is the one palette it is ever drawn in, and
// its light shade barely shows there.
[[nodiscard]] Sprites Sidebar(const kirpich::IconEditorState& ui, const TileAtlas& atlas, std::uint8_t ramp);

// The palette icon's four dots in the colors the canvas is shown in (TileAtlas::previewShades), darkest to
// lightest, named `icon-dot-0` to `icon-dot-3`. They follow the canvas's palette as it is stepped.
[[nodiscard]] Regions PaletteDots(const TileAtlas& atlas);

// The pencil's tip, what the dropper holds and the paint the bucket pours, in the shade the cursor carries as the canvas shows it,
// whichever tool is in use: rectangles named `icon-paint-0` to `icon-paint-9`. While the cursor carries transparent
// they are the canvas's grey and white instead, a pixel each and alternating, named `icon-paint-<n>-<x>-<y>`.
[[nodiscard]] Regions ToolPaint(const kirpich::IconEditorState& ui, const TileAtlas& atlas);

// The brackets around the item the sidebar's cursor is on (SelectionCorners), named `icon-marker`, in the
// ramp's darkest shade: drawn while the sidebar has the focus and `blinkOn`, and nothing otherwise.
[[nodiscard]] Regions SidebarMarker(const kirpich::IconEditorState& ui, bool blinkOn,
                                    const TileAtlas& atlas, std::uint8_t ramp);

}  // namespace kirpich::render
