#pragma once

// The dropped-link notice: a warning icon and the words CONNECTION DROPPED, over the plain backdrop.
//
// The screen has one state to be in, so nothing here is gated; when it is up and where a press takes
// the player are systems/link_notice.h's.

#include <cstdint>

#include <kirpich/game_state.h>

#include "render/tile_atlas.h"
#include "render/types.h"

namespace kirpich::render {

// Whether the notice is the screen that is up.
[[nodiscard]] bool linkNoticeShown(kirpich::GameState state) noexcept;

// The notice's two layers: the backdrop, and a sprite layer holding the icon and the two words.
[[nodiscard]] Layers LinkNotice(const TileAtlas& atlas, std::uint8_t ramp);

}  // namespace kirpich::render
