#pragma once

// The mode screen, as the layers it is: the new-modes screen.
//
// A backdrop of tiles, and over it the mode's title, its enable row - `on` or `off`, with the arrow
// toward the value it can still take - the body of prose under it, whatever the mode's preview draws
// over the body, the blinking cursor on the enable row, and the back arrow while the mouse is over the
// picture. Every part is read from the parameters each frame: the words and the flag from the installed
// wiring (systems::modeScreenWiring). Every place is from render/screens/mode_screen/layout.h.

#include <cstdint>

#include <kirpich/game_state.h>

#include "render/tile_atlas.h"
#include "render/types.h"
#include "state/screen_ui_state.h"
#include "systems/mode_screen.h"  // ModeScreenWiring

namespace kirpich::render {

// Whether `state` draws through ModeScreen: MODE_SCREEN.
[[nodiscard]] bool modeScreenShown(kirpich::GameState state) noexcept;

// The screen installed with `wiring`. `blinkOn` is the cursor's blink phase.
[[nodiscard]] Layers ModeScreen(const kirpich::ScreenUiState& ui, const systems::ModeScreenWiring& wiring,
                                bool blinkOn, const TileAtlas& atlas, std::uint8_t ramp);

}  // namespace kirpich::render
