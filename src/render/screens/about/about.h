#pragma once

// The About page's logic: how it opens and how it is left. It draws nothing and names no drawing type - the
// picture is AboutScreen (screen.h beside this file).
//
// The page stands above the settings screen's first page. Up on that page's first row opens it, as a click on
// the up arrow over the page's heading does. Down, B, the right button or a click on its down arrow returns to
// the settings screen with the cursor on the row it was opened from. Nothing else on the page takes a press, and
// it has no back arrow: its way back is its down arrow, as the DMG screen's is its up arrow.

#include "systems/game_context.h"
#include "systems/settings_screen.h"  // SettingsWiring

namespace kirpich::systems {

class GameStateDispatcher;

// Enter the page, with the screen-change cue.
void openAboutScreen(GameContext& game);

// ABOUT_SCREEN - one frame: go back when the frame asks to.
void aboutScreen(GameContext& game, const SettingsWiring& wiring);

// Install the page's one handler into the ABOUT_SCREEN slot.
void installAboutScreen(GameStateDispatcher& dispatcher, SettingsWiring wiring);

}  // namespace kirpich::systems
