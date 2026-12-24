#pragma once

// The link's two notices, over the plain backdrop: the dropped-link notice - a warning icon and the words
// CONNECTION DROPPED, or GAME ENDED BY HOST when a room's host closed the room - and the notice a player removed
// from a room sees - the same icon and the words YOU HAVE BEEN REMOVED BY THE HOST. Both draw their icon and words
// through the warning notice (WarningNotice, render/components/warning_notice.h).
//
// Each screen has one state to be in, so nothing here is gated; when either is up and where a press takes the
// player are systems/link_notice.h's.

#include <cstdint>

#include <kirpich/game_state.h>

#include "render/tile_atlas.h"
#include "render/types.h"

namespace kirpich::render {

// Whether the dropped-link notice is the screen that is up.
[[nodiscard]] bool linkNoticeShown(kirpich::GameState state) noexcept;

// The dropped-link notice's two layers: the backdrop, and a sprite layer holding the icon and the two lines -
// CONNECTION over DROPPED, or with `roomClosed` (LinkState::roomClosedByHost) GAME ENDED over BY HOST.
[[nodiscard]] Layers LinkNotice(const TileAtlas& atlas, std::uint8_t ramp, bool roomClosed = false);

// Whether the removed player's notice is the screen that is up.
[[nodiscard]] bool removedNoticeShown(kirpich::GameState state) noexcept;

// The removed player's notice's two layers: the backdrop, and a sprite layer holding the icon and the three
// lines.
[[nodiscard]] Layers RemovedNotice(const TileAtlas& atlas, std::uint8_t ramp);

}  // namespace kirpich::render
