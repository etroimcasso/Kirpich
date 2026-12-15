#pragma once

// A connect screen's status line, as sprites: what the screen is doing in the words layout.h gives
// each status (statusWords), centered across the screen on line `y`. IDLE draws nothing.

#include <cstdint>

#include "render/screens/connect/connect_state.h"
#include "render/tile_atlas.h"
#include "render/types.h"

namespace kirpich::render {

[[nodiscard]] Sprites StatusLine(kirpich::ConnectStatus status, int y, const TileAtlas& atlas,
                                 std::uint8_t ramp);

}  // namespace kirpich::render
