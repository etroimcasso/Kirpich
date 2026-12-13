#pragma once

// The DMG screen, as the layers it is.
//
// Two layers: the walls - the backdrop with a brick wall down each edge of the screen
// (PreviewBackdrop) - and the content. The content is the up arrow; the "dmg mode" heading; the five
// rows (SelectorRow): `enabled`, reading `off`, `all` or `custom` - with no right arrow at `all` while
// `custom` is not offered (dmgCustomOffered, state/settings.h) - then `tint`, `ghost` and `grid`, each
// reading `on` or `off`, and `contrast`, reading its number 0 to 10, each with an arrow on each side
// the value can still step to; the blinking
// cursor before the row it is on; the seven pieces (PiecePreview); and the square sliding along the
// bottom of the preview (SlidingPiece). The part rows read every part on at ALL and the player's
// custom parts otherwise (dmgPartsSelected, state/settings.h); while the look is OFF they and the
// contrast row are drawn dimmed and with no arrows (dmgPartsLocked).
//
// The preview is the walls' interior below the rows. While the look is ALL or CUSTOM, the content
// layer carries it in one region over that rectangle, at Below scope (PreviewLook), so the walls, the
// pieces and the sliding piece under it take the look together and the rows above it are read plain.
// While it is OFF there is no region, and the preview is the plain picture. The frame carries no look
// of its own while this screen is up (src/main.cpp), so the preview is the one place it is drawn.
// Everything draws through the palette in use, paletteIndexOf(s). Laid out in pixels by layout.h
// beside this file.

#include <retropp/draw_state.h>  // PostProcessStageId

#include <kirpich/game_state.h>

#include "render/screens/dmg_screen/dmg_screen_state.h"
#include "render/tile_atlas.h"
#include "render/types.h"
#include "state/settings.h"

namespace kirpich::render {

// Whether the DMG screen is the frame: the state it is shown in. The host asks this to hand it the
// frame, and to leave the frame's own look off while it is up (src/main.cpp).
[[nodiscard]] constexpr bool dmgScreenShown(kirpich::GameState state) noexcept {
    return state == kirpich::GameState::DMG_SCREEN;
}

// The screen for the state `ui`, the settings `s` and the cursor's blink, with `stage` the DMG
// look's registered stage (registerDmgModeStage, src/render/dmg_mode.h).
[[nodiscard]] Layers DmgScreen(const kirpich::DmgScreenState& ui, const kirpich::Settings& s,
                               bool blinkOn, const TileAtlas& atlas,
                               retropp::PostProcessStageId stage);

}  // namespace kirpich::render
