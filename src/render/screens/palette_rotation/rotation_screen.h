#pragma once

// The rotation screen's logic: what a press does to the rotation a round's palette follows. It draws
// nothing and names no drawing type - the picture is a function of the screen's state, the settings
// and the player's rotations, built by PaletteRotationScreen (screen.h beside this file).
//
// The screen opens from the Palette screen's Up and returns to it with Down on its last row or with
// B. Its rows, top to bottom:
//
//   edit rotation   A or Start opens the rotation editor (render/screens/rotation_editor/), which
//                   edits the working rotation level by level and returns here with B.
//   rotation        the shared selector (systems/selector.h) over the rotation walk
//                   (systems/rotation_walk.h): `off`, the three presets, then every slot a rotation has
//                   been saved into. Left and Right step Settings::paletteRotation along it. Stepping onto
//                   a slot copies it into the working rotation, writes the rotations out through the
//                   wiring's `save`, and sets the mode to CUSTOM.
//
// A press that would change nothing is an end stop: it cues nothing.
//
// The mouse does the same from the menu: moving onto a row puts the cursor there; a click on the editor item
// opens the rotation editor; a click on one of the selector's arrows steps the rotation that way and a click
// anywhere else on its row moves to the next stop of the walk, from the last back to the first; a click on the
// down arrow leaves; the back arrow at the top left, drawn while the mouse is over the picture, and the right
// button leave as B does. While the held preview is up the mouse does nothing, as the buttons but Select do
// nothing.
//
// Holding Select shows the held preview for exactly as long as the button is down: the palette
// editor's preview through one level's palette, with that level's number below it. While it is up,
// Up and Right step the level forward and Down and Left step it back, 0-9, and nothing else does
// anything - no press moves the cursor, steps the rotation or leaves. On release the menu is where it
// was, and the level keeps its value for the next hold until the screen is left.
//
// Input is the mouse, then one dispatch table per mode - the menu and the held preview - so what a button
// does is data a reader sees in one place. The screen's own state is GameContext::rotationScreen.

#include <functional>

#include "render/screens/palette_rotation/rotation_screen_state.h"
#include "state/custom_rotations.h"
#include "state/settings.h"
#include "systems/game_context.h"
#include "systems/settings_screen.h"  // SettingsWiring

namespace kirpich::systems {

class GameStateDispatcher;

// What the rotation screen and the rotation editor need from outside the game state.
//
// `rotations` is the live value - the host owns it, because it outlives a reset and is saved to disk.
// `save` writes the document out; it fires when stepping onto a slot copies it into the working
// rotation, and on every change the editor makes. Both default to inert. With no `rotations` behind
// the wiring the selector offers the presets alone and the editor item opens nothing.
struct RotationWiring {
    CustomRotations*                            rotations = nullptr;
    std::function<void(const CustomRotations&)> save;
};

// Enter the screen: its state reset - the held preview down, its level 0 - with the cursor on `row`,
// the cursor shown and the shared blink armed, and whether the mouse is already over the picture
// (mouseHereOnOpening, systems/back_button.h). The Palette screen opens it on the selector; the
// rotation editor returns to it on the editor item. It writes no background map and no object buffer.
void openRotationScreen(GameContext& game, RotationScreenRow row = RotationScreenRow::SELECTOR);

// One frame: blink the cursor, record whether Select is held as RotationScreenState::previewing, and bring the
// mouse's presence up to date. While Select is held the held preview's table runs and nothing else; otherwise the
// mouse, and, when no mouse button was the frame's, the menu's table.
void rotationScreen(GameContext& game, const SettingsWiring& settings,
                    const RotationWiring& rotations);

// Install the screen's one handler into the PALETTE_ROTATION slot.
void installRotationScreen(GameStateDispatcher& dispatcher, SettingsWiring settings,
                           RotationWiring rotations);

}  // namespace kirpich::systems
