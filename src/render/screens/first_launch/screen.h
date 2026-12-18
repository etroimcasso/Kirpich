#pragma once

// The first-launch screen's picture: the statement and the question, centered (NoticeLines), and the three
// choices under them with the cursor before the one it is on while `blinkOn`, over the plain backdrop. Laid
// out by layout.h beside this file; when it is up and what a press does are first_launch.h's.

#include <cstdint>

#include <kirpich/game_state.h>

#include "render/screens/first_launch/first_launch_state.h"
#include "render/tile_atlas.h"
#include "render/types.h"

namespace kirpich::render {

// Whether the first-launch screen is the screen that is up.
[[nodiscard]] bool firstLaunchShown(kirpich::GameState state) noexcept;

// The screen's two layers: the backdrop, and a sprite layer holding the words, the choices and the cursor.
[[nodiscard]] Layers FirstLaunchScreen(const kirpich::FirstLaunchState& ui, bool blinkOn,
                                       const TileAtlas& atlas, std::uint8_t ramp);

}  // namespace kirpich::render
