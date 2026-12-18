#pragma once

// The icon editor's canvas: the icon eight times its size, the pixel grid over it, and the cursor on it.

#include <retropp/draw_state.h>  // DrawLayer

#include "render/screens/icon_editor/icon_editor_state.h"
#include "render/tile_atlas.h"
#include "render/types.h"

namespace kirpich::render {

// The tile layer `icon-canvas`: one flat tile a pixel of the icon (TileAtlas::solid), through the canvas's own
// palette (TileAtlas::preview), so every shade shows, the lightest included. A transparent pixel is the sheet's
// checkered tile through a palette of its own (TileAtlas::transparentChecker), grey and white in every palette.
[[nodiscard]] retropp::DrawLayer Canvas(const kirpich::ProfileIcon& icon, const TileAtlas& atlas);

// The pixel grid, the tile layer `icon-grid`: a line a pixel thick down the right and along the bottom of every
// cell, so there is one between each pixel of the icon and the next. A cell's lines are in the canvas palette's far
// end from its own shade, as the cursor's inner ring is, at kGridAlpha, so they show on every shade and the
// drawing shows under them.
[[nodiscard]] retropp::DrawLayer PixelGrid(const kirpich::ProfileIcon& icon, const TileAtlas& atlas);

// The cursor: a pixel-thick ring around the edge of its cell in the shade it carries, and a second ring inside
// that in the canvas palette's far end - the lightest shade inside the two dark ones, the darkest inside the
// two light ones - so it shows on a cell already that shade. Carrying transparent, its outer ring is the
// checkered tile's grey and its inner ring the darkest. Eight regions named
// `icon-cursor-<outer|inner>-<t|b|l|r>`, drawn while the canvas has the focus and `blinkOn`, and nothing
// otherwise.
[[nodiscard]] Regions CanvasCursor(const kirpich::IconEditorState& ui, bool blinkOn, const TileAtlas& atlas);

}  // namespace kirpich::render
