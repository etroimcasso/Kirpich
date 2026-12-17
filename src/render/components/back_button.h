#pragma once

// The back arrow at the top left of a screen, which the mouse clicks to go back.
//
// When it is there and what a click on it is are shared too (systems/back_button.h), and so is its place: the
// same spot on every screen that has one.

#include <cstdint>

#include "render/tile_atlas.h"
#include "render/types.h"

namespace kirpich::render {

// The arrow as one sprite, `back-button`, at (kBackButtonX, kBackButtonY) in ink; nothing while `mouseHere` is
// false, since nothing else can press it.
[[nodiscard]] Sprites BackButton(bool mouseHere, const TileAtlas& atlas, std::uint8_t ramp);

}  // namespace kirpich::render
