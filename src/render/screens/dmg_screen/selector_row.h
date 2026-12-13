#pragma once

// One of the DMG screen's rows, as sprites: its label at kLabelX and its value at kValueX, on the
// row's line (rowY, layout.h beside this file), with the left arrow at kLeftArrowX while the value
// can step left and the right arrow at kRightArrowX while it can step right. A locked row is drawn
// dimmed, label and value alike, and with no arrows, because it takes no change.

#include <cstdint>
#include <string_view>

#include "render/screens/dmg_screen/dmg_screen_state.h"
#include "render/tile_atlas.h"
#include "render/types.h"

namespace kirpich::render {

// The row `row`, reading `label` and `value`. The glyphs are named by position, as Glyphs names them;
// the arrows are `<label>-left` and `<label>-right`.
[[nodiscard]] Sprites SelectorRow(kirpich::DmgScreenRow row, std::string_view label,
                                  std::string_view value, bool left, bool right, bool locked,
                                  const TileAtlas& atlas, std::uint8_t ramp);

}  // namespace kirpich::render
