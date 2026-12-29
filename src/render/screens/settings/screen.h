#pragma once

// The settings screen, as the layers it is.
//
// A backdrop of tiles, and over it the page's heading, the page's rows, the blinking cursor on the row it is on, the
// page arrows - up on every page, to the page before or, above the first, the About page, and down while one
// follows it - and the back arrow while the mouse
// is over the picture. A row is the shared selector (render/components/selector.h) with no option: its label, and a
// right arrow when it opens a screen; a locked row (systems::settingsRowLocked) is its label dimmed, with no arrow. Under the display row stands the DMG note while the
// DMG look is on, and under the palette row the rotation note while a round's palette follows its level, or the DMG
// tint note while the look's tint holds the palette. Every part is read from the parameters each frame, and every
// place from render/screens/settings/layout.h.

#include <cstdint>

#include <kirpich/game_state.h>

#include "render/tile_atlas.h"
#include "render/types.h"
#include "state/screen_ui_state.h"
#include "state/settings.h"

namespace kirpich::render {

// Whether `state` draws through SettingsScreen: SETTINGS.
[[nodiscard]] bool settingsScreenShown(kirpich::GameState state) noexcept;

// The settings screen on the page holding ScreenUiState::settingsRow. `overTwoPlayerRound` is whether it is over a
// paused two-player round (systems::settingsOverTwoPlayerRound), where the ghost row is locked; `controlsLocked` is
// whether the Controls row is (systems::controlsRowLocked); `blinkOn` is the cursor's blink phase.
[[nodiscard]] Layers SettingsScreen(const kirpich::ScreenUiState& ui, const kirpich::Settings& s,
                                    bool overTwoPlayerRound, bool controlsLocked, bool blinkOn,
                                    const TileAtlas& atlas, std::uint8_t ramp);

}  // namespace kirpich::render
