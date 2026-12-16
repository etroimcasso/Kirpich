#pragma once

// The icon editor's controls page: the heading `controls`, a row for each button with what it does, and what closes
// the page, blinking under them.

#include <cstdint>

#include <retropp/input.h>  // ControllerType

#include "render/screens/icon_editor/icon_editor_state.h"
#include "render/tile_atlas.h"
#include "render/types.h"

namespace kirpich::render {

// The page as it stands for `help`: `a continue` the first time, and `b back` from the menu, drawn while `blinkOn`.
// The shoulders are named as they are printed on a controller of `padFamily`.
[[nodiscard]] Sprites HelpPage(kirpich::IconHelp help, retropp::ControllerType padFamily, bool blinkOn,
                               const TileAtlas& atlas, std::uint8_t ramp);

}  // namespace kirpich::render
