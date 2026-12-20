#pragma once

// The DMG screen, as the layers it is.
//
// Two layers: the walls - the backdrop with a brick wall down each edge of the screen
// (PreviewBackdrop) - and the content. The content is the up arrow; the "dmg mode" heading; the seven rows, each a Selector with the options
// row_options.h beside this file gives it: `enabled`, reading `off`, `all` or `custom` - with no right arrow at `all` while
// `custom` is not offered (dmgCustomOffered, state/settings.h) - then `tint`, `ghost`, `grid`,
// `shadow` and `texture`, each reading `on` or `off`, and `contrast`, reading its number 0 to 10,
// each with an arrow on each side the value can still step to; the blinking cursor before the row it
// is on; the seven pieces (PiecePreview); and the square sliding along the bottom of the preview
// (SlidingPiece). The part rows read every part on at ALL and the player's custom parts otherwise
// (dmgPartsSelected, state/settings.h); while the look is OFF they and the contrast row are drawn
// dimmed and with no arrows (dmgPartsLocked).
//
// The screen carries no look of its own: the frame carries the DMG look over the whole screen while it
// is up, as it does on every other screen (src/main.cpp), so the rows, the walls and the pieces all
// take it. Everything draws through the palette in use, paletteIndexOf(s). Laid out in pixels by
// layout.h beside this file.

#include "render/screens/dmg_screen/dmg_screen_state.h"
#include "render/tile_atlas.h"
#include "render/types.h"
#include "state/settings.h"

namespace kirpich::render {

// The screen for the state `ui`, the settings `s` and the cursor's blink.
[[nodiscard]] Layers DmgScreen(const kirpich::DmgScreenState& ui, const kirpich::Settings& s,
                               bool blinkOn, const TileAtlas& atlas);

}  // namespace kirpich::render
