#pragma once

// A selector, as sprites: a label, and the option it reads, with an arrow on each side of the option while
// there is an option that way.
//
//     mode   < knockout >        series, knockout, endless: arrows both ways on the middle option
//
// It takes any number of options. A locked selector is drawn dimmed, label and option alike, with no arrows,
// because it takes no change. A screen lays it out with a SelectorLayout and changes it through
// systems/selector.h: Left and Right step through the options, and a click on its row cycles to the next.

#include <cstdint>
#include <string_view>

#include "render/tile_atlas.h"
#include "render/types.h"

namespace kirpich::render {

// Where a selector stands, in viewport pixels: the label's left edge, the left arrow's, the option's and the
// right arrow's, all on the line at `y`; and the arrows' depth.
struct SelectorLayout {
    int          labelX      = 0;
    int          leftArrowX  = 0;
    int          valueX      = 0;
    int          rightArrowX = 0;
    int          y           = 0;
    std::int32_t arrowZ      = 30;
};

// The selector reading `label` and `option`, the option at `index` of `count`: the left arrow while
// `index` is past the first, the right while it is before the last, and neither, dimmed, when `locked`. The
// glyphs are named by position, as Glyphs names them; the arrows are `<label>-left` and `<label>-right`.
[[nodiscard]] Sprites Selector(const SelectorLayout& layout, std::string_view label, std::string_view option,
                               int index, int count, bool locked, const TileAtlas& atlas, std::uint8_t ramp);

}  // namespace kirpich::render
