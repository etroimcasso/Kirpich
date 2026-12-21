#pragma once

// A carousel, as the layers it is: the ghost, fixes, name-digits and stats screens.
//
// A backdrop of tiles, and over it the shown option's title, its enable row - `on` or `off`, with the
// arrow toward the value it can still take - the body of prose under it, the blinking cursor on the
// enable row, the page arrows - up while an option comes before the shown one, down while one follows
// it - and the back arrow while the mouse is over the picture. Every part is read from the parameters
// each frame: the option from ScreenUiState::carouselOption against the instance's wiring
// (systems::carouselWiringFor), its value from the flag the option binds. Every place is from
// render/screens/carousel/layout.h. An instance with no options shows its backdrop, its cursor and its
// back arrow.

#include <cstdint>

#include <kirpich/game_state.h>

#include "render/tile_atlas.h"
#include "render/types.h"
#include "state/screen_ui_state.h"
#include "systems/carousel_screen.h"  // CarouselWiring

namespace kirpich::render {

// Whether `state` draws through CarouselScreen: FIXES_SCREEN, GHOST_SCREEN, STATS_SCREEN and
// NAME_DIGITS_SCREEN.
[[nodiscard]] bool carouselScreenShown(kirpich::GameState state) noexcept;

// The instance installed with `wiring`, on the option ScreenUiState::carouselOption names. `blinkOn` is
// the cursor's blink phase.
[[nodiscard]] Layers CarouselScreen(const kirpich::ScreenUiState& ui, const systems::CarouselWiring& wiring,
                                    bool blinkOn, const TileAtlas& atlas, std::uint8_t ramp);

}  // namespace kirpich::render
