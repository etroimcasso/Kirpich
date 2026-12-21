#pragma once

// A paged readout's frame (systems/page_screen.h): the page's heading, centered on the heading row, the
// page arrows - up while a page comes before this one, down while one follows it - and the back arrow
// while the mouse is over the picture.
//
// An instance's screen function draws the frame first and its page under it; the frame draws no cursor
// and no body. Places are from render/screens/page/layout.h.

#include <cstddef>
#include <cstdint>
#include <string_view>

#include "render/tile_atlas.h"
#include "render/types.h"

namespace kirpich::render {

// The frame of page `page` of `count`, headed `title`. The arrows are named `<keyStem>-up` and
// `<keyStem>-down`, so each instance names its own.
[[nodiscard]] Sprites PageFrame(std::string_view keyStem, std::string_view title, std::size_t page,
                                std::size_t count, bool mouseHere, const TileAtlas& atlas, std::uint8_t ramp);

}  // namespace kirpich::render
