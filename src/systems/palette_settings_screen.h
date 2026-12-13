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
// The screen keeps no state of its own: the row is the only one, and the palette is the player's
// setting.
//
// Input is the selector's two directions, read on the key repeat, then a dispatch table mapping an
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
// direction still held from the screen before waits out the whole repeat. It writes no background map,
// saves no caller and empties no object buffer - the picture is the screen's components, and the
// settings screen it was opened from repaints itself when the player comes back.
void openPaletteSettings(GameContext& game);

// Whether the selector can move one step in `delta`'s direction (negative is left) from the palette
// the settings name, over the built-in ramps and the present slots of `palettes` (none when it is
// null). The screen's step and its arrows both ask this, so an arrow stands exactly where a press
// would move.
[[nodiscard]] bool paletteCanStep(const Settings& settings, const CustomPalettes* palettes,
                                  int delta) noexcept;

// One frame: blink the cursor, then read MenuLeft and MenuRight on the key repeat - a press steps at
// once, a hold steps again 23 frames later and every 9 after that, Left read ahead of Right, and a held
// direction is the whole frame's input. MenuRight steps to the next palette and MenuLeft to the
// previous one, through changeSettings - so a step past either end is an end stop. Otherwise the input
// table: MenuUp opens the rotation screen and MenuDown the palette editor, each with the
// screen-change cue, and Back returns to the settings screen.
void paletteSettingsScreen(GameContext& game, const SettingsWiring& wiring,
                           const CustomPaletteWiring& palettes);

// Install the screen's one handler into the PALETTE_SETTINGS slot.
void installPaletteSettingsScreen(GameStateDispatcher& dispatcher, SettingsWiring wiring,
                                  CustomPaletteWiring palettes);

}  // namespace kirpich::systems
