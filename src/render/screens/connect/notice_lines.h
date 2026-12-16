#pragma once

// A notice's lines, as sprites: words centered on the screen, a line under another. The approval screen
// and the joiner's waiting and confirm screens are each one of these under a heading.
//
// A passage is what reads as one thing - a sentence, an address, a port - and starts a line of its own,
// so an address never runs into the word before it. Each wraps on word boundaries to at most `width`
// characters, and a word longer than that is cut into pieces of it (wrapText,
// render/components/glyphs.h).

#include <cstdint>
#include <span>
#include <string_view>

#include "render/tile_atlas.h"
#include "render/types.h"

namespace kirpich::render {

// The lines of `passages` in order, the first at `y` and each `step` below the last. `dots` periods
// follow the last line, which is centered by its words alone, so the words stay put while the dots grow;
// 0 draws none.
[[nodiscard]] Sprites NoticeLines(std::span<const std::string_view> passages, int y, int step, int width,
                                  int dots, const TileAtlas& atlas, std::uint8_t ramp);

// How many lines NoticeLines lays `passages` out on.
[[nodiscard]] int noticeLineCount(std::span<const std::string_view> passages, int width);

}  // namespace kirpich::render
