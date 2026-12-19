#pragma once

// The countdown before a two-player round, as the layers it is: the backdrop (Backdrop) and the words - `get
// ready` over the count's digit while it shows 3, 2 or 1, and `go!` alone once it reaches 0. Laid out by
// layout.h beside this file; everything draws through the palette `ramp`.

#include <cstdint>

#include <kirpich/game_state.h>

#include "render/screens/get_ready/get_ready_state.h"
#include "render/tile_atlas.h"
#include "render/types.h"

namespace kirpich::render {

// Whether the countdown is the screen up: on GET_READY, and on INIT_2P_GAME, which follows it and shows its
// `go!` until that state's handler draws the round.
[[nodiscard]] bool getReadyShown(kirpich::GameState state) noexcept;

[[nodiscard]] Layers GetReadyScreen(const kirpich::GetReadyState& state, const TileAtlas& atlas, std::uint8_t ramp);

}  // namespace kirpich::render
