#pragma once

// A selector row, as sprites: a label, and a value that Left and Right step, with an arrow on each side of the
// value pointing the way it can step.
//
//     contrast   < 4 >        the left arrow while the value can step left, the right while it can step right
//
// A locked row is drawn dimmed, label and value alike, with no arrows, because it takes no change. A screen
// lays the row out with a SelectorRowLayout and steps the value itself; a left click on one of the arrows steps
// it the arrow's way (selectorArrowAt), the same as Left or Right on the row.

#include <cstdint>
#include <string_view>

#include "render/tile_atlas.h"
#include "render/types.h"

namespace kirpich::render {

// Where a selector row stands, in viewport pixels: the label's left edge, the left arrow's, the value's and the
// right arrow's, all on the line at `y`; and the arrows' depth.
struct SelectorRowLayout {
    int          labelX      = 0;
    int          leftArrowX  = 0;
    int          valueX      = 0;
    int          rightArrowX = 0;
    int          y           = 0;
    std::int32_t arrowZ      = 30;
};

// The row reading `label` and `value`, an arrow drawn on each side the value can step (`left`, `right`), dimmed
// and arrowless when `locked`. The glyphs are named by position, as Glyphs names them; the arrows are
// `<label>-left` and `<label>-right`.
[[nodiscard]] Sprites SelectorRow(const SelectorRowLayout& layout, std::string_view label, std::string_view value,
                                  bool left, bool right, bool locked, const TileAtlas& atlas, std::uint8_t ramp);

// Which way the arrow under the point (x, y) steps the row's value: -1 on the left arrow, +1 on the right, 0 off
// both. Each arrow is one glyph, 8 pixels, on the row's line; `margin` pixels above and below the line count as
// on it, as a screen's row reaches past its glyphs for the mouse. Whether that arrow is drawn - whether the value
// can step that way - is the screen's to read.
[[nodiscard]] constexpr int selectorArrowAt(const SelectorRowLayout& layout, int x, int y, int margin = 0) noexcept {
    constexpr int kArrowSide = 8;
    if (y < layout.y - margin || y >= layout.y + kArrowSide + margin) {
        return 0;
    }
    if (x >= layout.leftArrowX && x < layout.leftArrowX + kArrowSide) {
        return -1;
    }
    if (x >= layout.rightArrowX && x < layout.rightArrowX + kArrowSide) {
        return +1;
    }
    return 0;
}

}  // namespace kirpich::render
