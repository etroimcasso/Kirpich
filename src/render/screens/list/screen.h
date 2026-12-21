#pragma once

// A list, as the layers it is: the statistics screen.
//
// A backdrop of tiles, and over it the instance's heading, the words of each row in the window, the
// blinking cursor beside the selected row, the end indicators - up while there is list above the window,
// down while there is list below it - and the back arrow while the mouse is over the picture. Every part
// is read from the parameters each frame: the heading, the count and each visible row's words are asked
// of the instance's wiring (systems::listWiringFor), and the window and the selection are ScreenUiState's.
// An empty list shows its heading and no cursor. Every place is from render/screens/list/layout.h.

#include <cstdint>

#include <kirpich/game_state.h>

#include "render/tile_atlas.h"
#include "render/types.h"
#include "state/screen_ui_state.h"
#include "systems/game_context.h"
#include "systems/list_screen.h"  // ListWiring

namespace kirpich::render {

// Whether `state` draws through ListScreen: STATS_MENU.
[[nodiscard]] bool listScreenShown(kirpich::GameState state) noexcept;

// The instance installed with `wiring`. `game` is handed to the wiring's rowText, for a row that carries a
// figure; `blinkOn` is the cursor's blink phase.
[[nodiscard]] Layers ListScreen(const kirpich::ScreenUiState& ui, const systems::GameContext& game,
                                const systems::ListWiring& wiring, bool blinkOn, const TileAtlas& atlas,
                                std::uint8_t ramp);

}  // namespace kirpich::render
