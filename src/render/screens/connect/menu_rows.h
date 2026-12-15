#pragma once

// The connection menu's rows, as sprites: the `connect` heading with `direct` and `search` under it,
// the `host` heading with `game` and `room` under it, and the cursor before the row it is on while
// `blinkOn`. `room` is drawn dimmed: it is present and cannot be chosen yet. Laid out by layout.h
// beside this file.

#include <cstdint>

#include "render/screens/connect/connect_state.h"
#include "render/tile_atlas.h"
#include "render/types.h"

namespace kirpich::render {

// The menu with the cursor on `row`. The glyphs are named by position, as Glyphs names them.
[[nodiscard]] Sprites MenuRows(kirpich::ConnectMenuRow row, bool blinkOn, const TileAtlas& atlas,
                               std::uint8_t ramp);

}  // namespace kirpich::render
