#pragma once

// The Palette settings screen: its layers.
//
// A backdrop of tiles, and over it the "palette" heading, the palette row - the shared selector
// (render/components/selector.h), placed on the walk by paletteWalkPlace - with its value and arrows,
// the blinking cursor on that row, the swatch of the palette's four colors, the seven pieces drawn
// in it, the up and down page arrows, and the back arrow at the top left while the mouse is over the
// picture (systems/back_button.h). Everything is read from the settings and the player's custom palettes each frame and drawn
// through the palette in use, so the whole screen recolors as the palette steps. The value reads the
// ramp's number, or `C` and the two-digit slot the custom palette in use is saved in, or `C` alone
// while it is saved in none. While the DMG look holds the palette (paletteLocked, state/settings.h)
// the row reads `dmg`, dimmed and with no arrows, and the screen draws in the handheld's green.

#include "render/screens/palette_settings/palette_settings_state.h"
#include "render/tile_atlas.h"
#include "render/types.h"
#include "state/custom_palettes.h"
#include "state/settings.h"

namespace kirpich::render {

[[nodiscard]] Layers PaletteSettingsScreen(const kirpich::PaletteSettingsState& ui, const kirpich::Settings& s,
                                           const kirpich::CustomPalettes& palettes, bool blinkOn,
                                           const TileAtlas& atlas);

}  // namespace kirpich::render
