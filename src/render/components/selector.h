#pragma once

// A selector, as sprites: a label, and the option it reads, with an arrow on each side of the option while
// there is an option that way.
//
//     mode   < knockout >        series, knockout, endless: arrows both ways on the middle option
//
// It takes any number of options. A locked selector is drawn dimmed, label and option alike, with no arrows,
// because it takes no change. An option that names nothing yet - an empty slot - can be drawn dimmed on its own,
// the label and the arrows as they are, because the selector still steps. A screen lays it out with a SelectorLayout and changes it through
// systems/selector.h: Left and Right step through the options, a click on an arrow steps that way, and a click
// anywhere else on its row cycles to the next.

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
// `index` is past the first, the right while it is before the last, and neither, dimmed, when `locked`. With
// `optionDimmed` the option alone is drawn dimmed. The glyphs are named by position, as Glyphs names them; the
// arrows are `<label>-left` and `<label>-right`.
[[nodiscard]] Sprites Selector(const SelectorLayout& layout, std::string_view label, std::string_view option,
                               int index, int count, bool locked, const TileAtlas& atlas, std::uint8_t ramp,
                               bool optionDimmed = false);

// An arrow's width, in viewport pixels: one glyph.
inline constexpr int kSelectorArrowWidth = 8;

// Which way a left click at `x` on a selector's row changes it, for systems/selector.h's selectorClick: -1 on
// the left arrow's column, +1 on the right arrow's, and 0 - a cycle to the next option - anywhere else on the
// row, its label and its option included. An arrow's column answers its step whether or not the arrow is drawn,
// so a click where an end's arrow would stand is that end's stop and changes nothing. The screen has found the
// row the click is on; only the columns are read.
[[nodiscard]] constexpr int selectorClickStep(const SelectorLayout& layout, int x) noexcept {
    if (x >= layout.leftArrowX && x < layout.leftArrowX + kSelectorArrowWidth) {
        return -1;
    }
    if (x >= layout.rightArrowX && x < layout.rightArrowX + kSelectorArrowWidth) {
        return +1;
    }
    return 0;
}

}  // namespace kirpich::render
