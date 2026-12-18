#pragma once

// The first-launch screen's logic: the question a new player is asked before the copyright screen, and the
// preset their answer applies to their settings. It draws nothing and names no drawing type - the picture
// is a function of the screen's state, built by FirstLaunchScreen (screen.h beside this file).
//
// A launch is a first launch when the player's store holds neither the settings document nor the
// statistics document (isFirstLaunch). The statistics are written at the end of every run, so a player who
// has run the game before has them even if they never changed a setting. The host opens the screen after
// the boot and before the first frame (openFirstLaunch); every other launch goes straight to the copyright
// screen.
//
//   FIRST_LAUNCH  The statement, the question, and the three choices: purist, original and enhanced
//                 (state/settings_preset.h). The cursor opens on original. Up and Down move it, stopping at
//                 either end. A or Start applies the choice's preset to the settings, puts them into effect,
//                 saves them, and goes on to the copyright screen. The mouse puts the cursor on the choice
//                 it moves onto, and its left button chooses that choice, as A does. B and the right button
//                 do nothing: there is no screen behind this one to go back to.
//
// A run that ends on this screen saves nothing here and leaves the settings at their defaults, which are
// the original preset's values. The screen's own state is GameContext::firstLaunch.

#include <retropp/save_store.h>

#include "systems/game_context.h"
#include "systems/settings_screen.h"  // SettingsWiring

namespace kirpich::systems {

class GameStateDispatcher;

// Whether `store` holds neither the settings document nor the statistics document.
[[nodiscard]] bool isFirstLaunch(const retropp::SaveStore& store);

// Open the first-launch screen: the cursor on original, shown, and the shared blink armed. It cues nothing.
void openFirstLaunch(GameContext& game);

// One frame of FIRST_LAUNCH: blink the cursor, then read the mouse and then the frame's presses, as the
// comment at the top of this file says. `wiring.settings`, `wiring.apply` and `wiring.save` are the ones it
// uses; with no `settings` a choice changes nothing and still goes on to the copyright screen.
void firstLaunchScreen(GameContext& game, const SettingsWiring& wiring);

// Install firstLaunchScreen into the FIRST_LAUNCH slot. `wiring.settings` must outlive the dispatcher.
void installFirstLaunch(GameStateDispatcher& dispatcher, SettingsWiring wiring);

}  // namespace kirpich::systems
