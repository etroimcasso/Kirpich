#pragma once

// The icon editor's canvas: the icon eight times its size, and the cursor on it.

#include <retropp/draw_state.h>  // DrawLayer

#include "render/screens/icon_editor/icon_editor_state.h"
#include "render/tile_atlas.h"
#include "render/types.h"

namespace kirpich::render {

// The tile layer `icon-canvas`: one flat tile a pixel of the icon (TileAtlas::solid), through the canvas's own
// palette (TileAtlas::preview), so every shade shows, the lightest included.
[[nodiscard]] retropp::DrawLayer Canvas(const kirpich::ProfileIcon& icon, const TileAtlas& atlas);

// The cursor: a pixel-thick ring around the edge of its cell in the shade it carries, and a second ring inside
// that in the canvas palette's far end - the lightest shade inside the two dark ones, the darkest inside the
// two light ones - so it shows on a cell already that shade. Eight regions named
// `icon-cursor-<outer|inner>-<t|b|l|r>`, drawn while the canvas has the focus and `blinkOn`, and nothing
// otherwise.
[[nodiscard]] Regions CanvasCursor(const kirpich::IconEditorState& ui, bool blinkOn, const TileAtlas& atlas);

}  // namespace kirpich::render
