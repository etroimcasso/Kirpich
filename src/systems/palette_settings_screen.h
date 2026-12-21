#pragma once

// The Palette settings screen's logic: what a press does to the palette the game draws in. It draws
// nothing and names no drawing type - the picture is a function of the settings and the player's
// custom palettes, built by the components under src/render/screens/palette_settings/.
//
// The screen opens from the settings screen's Palette row and holds one row, the palette selector.
// Left and Right step through the palettes: the built-in ramps first, then every custom slot a
// palette has been saved into, in slot order, stopping at the first ramp and the last present slot.
// Stepping onto a slot puts its palette into use; stepping back off the last built-in returns to the
// ramp the player left. A held Left or Right repeats on the game's own key repeat, so a player can run
// through the ramps without a press for each. Up opens the rotation screen
// (render/screens/palette_rotation/), Down opens
// the palette editor (render/screens/palette_editor/), and B goes back to the settings screen with its
// cursor still on the Palette row.
// While the DMG look draws its tint the selector is locked (paletteLocked, state/settings.h): the row
// reads `dmg`, Left and Right change nothing and cue nothing, and the palette the player chose is kept
// underneath for when the tint is not drawn.
// The mouse does the same from the picture: moving onto the palette row shows the cursor at once; a click on one
// of the row's arrows steps the palette that way and a click anywhere else on the row - the swatch under it
// included - moves to the next stop of the walk, from the last back to the first (the shared selector,
// systems/selector.h); a click on the up arrow opens the rotation screen and on the down arrow the palette editor;
// the back arrow at the top left, drawn while the mouse is over the picture, and the right button go back to the
// settings screen. While the palette is locked a click on the row changes nothing.
//
// The screen's own state is whether the mouse is over the picture (GameContext::paletteSettings): the row is the
// only one, and the palette is the player's setting.
//
// Input is the mouse, then the selector's two directions, read on the key repeat, then a dispatch table mapping an
// action to what it does, so what a button does is data a reader sees in one place.

#include <functional>

#include "render/palettes.h"  // ShadeRamp
#include "state/custom_palettes.h"
#include "state/settings.h"
#include "systems/game_context.h"
#include "systems/settings_screen.h"  // SettingsWiring

namespace kirpich::systems {

class GameStateDispatcher;

// Everything the screens that touch the custom palettes need from outside the game state.
//
// `palettes` is the live value - the host owns it, because it outlives a reset and is saved to disk.
// `apply` gives the atlas's custom set the working palette's colors, and `save` writes the document
// out; both fire whenever the working palette changes, in that order. Every seam defaults to inert,
// and with no `palettes` behind it the selector offers no custom slot at all.
struct CustomPaletteWiring {
    CustomPalettes*                               palettes = nullptr;
    std::function<void(const render::ShadeRamp&)> apply;
    std::function<void(const CustomPalettes&)>    save;
};

// Enter the screen with the cursor shown, the shared blink armed and the key repeat zeroed, so a
// direction still held from the screen before waits out the whole repeat, and whether the mouse is already over
// the picture (mouseHereOnOpening, systems/back_button.h). It writes no background map,
// saves no caller and empties no object buffer - the picture is the screen's components, and leaving returns
// to the settings screen it was opened from.
void openPaletteSettings(GameContext& game);

// One frame: blink the cursor, bring the mouse's presence up to date, and read the mouse; when no mouse button
// was the frame's, read MenuLeft and MenuRight on the key repeat - a press steps at
// once, a hold steps again 23 frames later and every 9 after that, Left read ahead of Right, and a held
// direction is the whole frame's input. MenuRight steps to the next palette and MenuLeft to the
// previous one: each is a press of the palette row's selector (changeSelector, systems/selector.h) over the
// places of the walk (paletteWalkPlace), so a step past either end is an end stop, and the stop it lands on is
// stored through changeSettings. Otherwise the input
// table: MenuUp opens the rotation screen and MenuDown the palette editor, each with the
// screen-change cue, and Back returns to the settings screen.
void paletteSettingsScreen(GameContext& game, const SettingsWiring& wiring,
                           const CustomPaletteWiring& palettes);

// Install the screen's one handler into the PALETTE_SETTINGS slot.
void installPaletteSettingsScreen(GameStateDispatcher& dispatcher, SettingsWiring wiring,
                                  CustomPaletteWiring palettes);

}  // namespace kirpich::systems
