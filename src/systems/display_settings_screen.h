#pragma once

// The Display settings screen's logic: which of its four rows the cursor is on, and what a press does
// to that and to the player's settings. It draws nothing and names no drawing type - the picture is a
// function of this state and of the settings, built by the components under
// src/render/screens/display_settings/.
//
// The screen opens from the settings screen's Display row and holds four settings: fullscreen, the
// window size, the fullscreen scaling and the fullscreen aspect. Up and Down walk the four rows,
// stopping at the top; Down from the last row opens the DMG screen below this one
// (render/screens/dmg_screen/) with the screen-change cue. Left and Right change the value on the row
// the cursor is on; B goes back to the settings screen with its cursor still on the Display row.
//
// The mouse does the same from the picture. Moving onto a row puts the cursor there; a click on one of a row's
// arrows steps it that way and a click anywhere else on the row cycles it to its next option, wrapping (the shared
// selector, systems/selector.h); a click on the down arrow opens the DMG screen; the back arrow at the top left,
// drawn while the mouse is over the picture, and the right button go back to the settings screen.
//
// Every row stays in the walk. Three rows lock, drawn dimmed and holding their value: the window size
// fullscreen, where there is no window; the scaling in a window, which is sized to its picture; and
// the aspect fullscreen at integer, where every pixel is square. In a window the aspect is open
// whatever the dimmed scaling reads. Fullscreen never locks.
//
// Input is a dispatch table mapping an action to what it does, so what a button does is data a reader
// sees in one place.

#include "state/display_settings_state.h"
#include "systems/game_context.h"
#include "systems/settings_screen.h"  // SettingsWiring

namespace kirpich::systems {

class GameStateDispatcher;

// Enter the screen: the cursor on `row`, shown, with the shared blink armed, and whether the mouse is already over
// the picture (mouseHereOnOpening, systems/back_button.h). The settings screen opens
// it on the first row; the DMG screen returns to it on the last. It writes no background map, saves
// no caller and empties no object buffer - the picture is the screen's components, and the screen it
// was opened from draws itself again when the player comes back.
void openDisplaySettings(GameContext& game, DisplaySettingsRow row = DisplaySettingsRow::FULLSCREEN);

// One frame: blink the cursor, bring the mouse's presence up to date, read the mouse, and, when no mouse button
// was the frame's, run the input table. MenuUp and MenuDown move between the rows,
// with a menu-move cue on a move and nothing on the top's end stop; MenuDown on the last row opens the
// DMG screen with the screen-change cue. MenuRight turns fullscreen on, steps the
// size up, sets the scaling to integer or sets the aspect to wide; MenuLeft does the opposite, through
// changeSettings - so a press that lands on the value already held is an end stop. A press on a
// locked row (windowScaleLocked, scalingLocked, aspectLocked, state/settings.h) changes nothing and
// cues nothing. Back returns to the settings screen.
void displaySettingsScreen(GameContext& game, const SettingsWiring& wiring);

// Install the screen's one handler into the DISPLAY_SETTINGS slot.
void installDisplaySettingsScreen(GameStateDispatcher& dispatcher, SettingsWiring wiring);

}  // namespace kirpich::systems
