#pragma once

// The Display settings screen: its layers.
//
// A backdrop of tiles, and over it the "display" heading, the fullscreen, size, scaling and aspect
// rows - each the shared selector (render/components/selector.h) - with their values and arrows, the blinking cursor on the row it is on, and the down arrow at
// its foot, saying the DMG screen is below; the back arrow at the top left while the mouse is over the
// picture (systems/back_button.h). A locked row - the window size fullscreen, the scaling in
// a window, the aspect fullscreen at integer or in the two-player picture - is drawn dimmed, with no
// arrows. Every part is read
// from its parameters each frame: the values come from the settings, so a change made from outside
// the screen - the fullscreen shortcut - shows on it the frame it happens, and the arrows follow the
// values to the ends of their ranges.

#include "render/tile_atlas.h"
#include "render/types.h"
#include "state/display_settings_state.h"
#include "state/settings.h"

namespace kirpich::render {

// `twoPlayerPicture` is whether the two-player picture is up (systems::pictureFor).
[[nodiscard]] Layers DisplaySettingsScreen(const kirpich::DisplaySettingsState& ui,
                                           const kirpich::Settings& s, bool twoPlayerPicture,
                                           bool blinkOn, const TileAtlas& atlas);

}  // namespace kirpich::render
