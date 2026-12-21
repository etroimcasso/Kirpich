#pragma once

// The forward arrow at the bottom right of a screen, which the mouse clicks to go on: the back arrow mirrored,
// growing and shrinking in place so the player sees it.
//
// Where it is, what a click on it is and how it grows and shrinks are shared (systems/forward_button.h).

#include <cstdint>

#include "render/tile_atlas.h"
#include "render/types.h"

namespace kirpich::render {

// The arrow as one sprite, `forward-button`, at (kForwardButtonX, kForwardButtonY): the back arrow's glyph
// flipped, in ink, scaled about its middle by forwardButtonScale(tick) for the simulation tick `tick`. Nothing
// while `mouseHere` is false, since nothing else can press it.
[[nodiscard]] Sprites ForwardButton(bool mouseHere, std::uint32_t tick, const TileAtlas& atlas,
                                    std::uint8_t ramp);

}  // namespace kirpich::render
