#pragma once

// A selector, as sprites: a label, and the option it reads, with an arrow on each side of the option while
// there is an option that way.
//
//     mode   < knockout >        series, knockout, endless: arrows both ways on the middle option
//
// It takes any number of options. A SelectorLook says how it is drawn: a locked selector is dimmed, label and
// option alike, with no arrows, because it takes no change; the option alone can be dimmed - an empty slot, which
// the selector still steps onto - or drawn in the selected ink, and it can be underlined. The label stands on the
// option's line unless the layout gives it a line of its own, and a selector with no label draws the option and
// its arrows alone. A layout can add an up arrow, drawn with the right arrow, and a down arrow, drawn with the
// left, for a selector a player also steps with Up and Down:
//
//     level  <5>        with an up arrow over the 5 and a down arrow under it
//
// A screen lays it out with a SelectorLayout and changes it through systems/selector.h: Left and Right step
// through the options, a click on an arrow steps that way, and a click anywhere else on its row cycles to the
// next.

#include <cstdint>
#include <optional>
#include <string_view>

#include "render/components/glyphs.h"  // GlyphUnderline
#include "render/tile_atlas.h"
#include "render/types.h"

namespace kirpich::render {

// Where an up or a down arrow stands: its top-left, in viewport pixels.
struct SelectorArrowSpot {
    int x = 0;
    int y = 0;

    friend constexpr bool operator==(const SelectorArrowSpot&, const SelectorArrowSpot&) = default;
};

// Where a selector stands, in viewport pixels: the label's left edge, the left arrow's, the option's and the
// right arrow's; the option's line `y`, which the left and right arrows share, and the label's line `labelY`,
// the option's unless given; the arrows' depth; and, when given, the up arrow's place and the down arrow's.
//
//     hide my 1p stats           labelY: the label on the line above
//            < on                y: the option and its arrows
struct SelectorLayout {
    int          labelX      = 0;
    int          leftArrowX  = 0;
    int          valueX      = 0;
    int          rightArrowX = 0;
    int          y           = 0;
    std::int32_t arrowZ      = 30;
    int          labelY      = y;

    // `<key>-up`, a step forward, drawn exactly when the right arrow is.
    std::optional<SelectorArrowSpot> upArrow{};

    // `<key>-down`, a step back, drawn exactly when the left arrow is.
    std::optional<SelectorArrowSpot> downArrow{};
};

// The ink the option is drawn in while the selector is not locked: the font's (Glyphs), dimmed (DimGlyphs) for an
// option that names nothing yet, or selected (SelectedGlyphs) for an option being edited.
enum class SelectorInk : std::uint8_t { INK, DIM, SELECTED };

// How a selector is drawn. Left as it is made, SelectorLook{}, the label and the option are in ink, nothing is
// underlined, and the arrows are named after the label.
struct SelectorLook {
    // The whole row dimmed and no arrows: it takes no change. `option` is not read.
    bool locked = false;

    // The option's ink.
    SelectorInk option = SelectorInk::INK;

    // An underline under the option, as Glyphs draws one.
    std::optional<GlyphUnderline> underline{};

    // The arrows' names, `<key>-left`, `<key>-right`, `<key>-up` and `<key>-down`; the label's when empty.
    std::string_view key{};
};

// The selector reading `label` and `option`, the option at `index` of `count`, drawn as `look` says: the left
// arrow, and the down arrow where the layout has one, while `index` is past the first; the right arrow, and the
// up arrow where the layout has one, while it is before the last. The label and the option are named by
// position, as Glyphs names them, so a row keeps its identity as it dims, brightens or is selected; an empty
// label draws nothing.
[[nodiscard]] Sprites Selector(const SelectorLayout& layout, std::string_view label, std::string_view option,
                               int index, int count, const SelectorLook& look, const TileAtlas& atlas,
                               std::uint8_t ramp);

// An arrow's width, in viewport pixels: one glyph.
inline constexpr int kSelectorArrowWidth = 8;

// Which way a left click at `x` on a selector's row changes it, for systems/selector.h's selectorClick: -1 on
// the left arrow's column, +1 on the right arrow's, and 0 - a cycle to the next option - anywhere else on the
// row, its label and its option included. An arrow's column answers its step whether or not the arrow is drawn,
// so a click where an end's arrow would stand is that end's stop and changes nothing. The screen has found the
// row the click is on; only the columns are read. On a selector whose label has a line of its own, the arrows
// are on the option's line, and a click on the label's line is the screen's to answer as a cycle.
[[nodiscard]] constexpr int selectorClickStep(const SelectorLayout& layout, int x) noexcept {
    if (x >= layout.leftArrowX && x < layout.leftArrowX + kSelectorArrowWidth) {
        return -1;
    }
    if (x >= layout.rightArrowX && x < layout.rightArrowX + kSelectorArrowWidth) {
        return +1;
    }
    return 0;
}

// Which way a left click at (x, y) on one of a selector's up and down arrows changes it: +1 on the up arrow's
// glyph square, -1 on the down arrow's, and 0 anywhere else or on a layout with neither. As with the columns, an
// arrow's square answers its step whether or not the arrow is drawn.
[[nodiscard]] constexpr int selectorArrowAt(const SelectorLayout& layout, int x, int y) noexcept {
    const auto on = [x, y](const std::optional<SelectorArrowSpot>& spot) {
        return spot && x >= spot->x && x < spot->x + kSelectorArrowWidth && y >= spot->y &&
               y < spot->y + kSelectorArrowWidth;
    };
    if (on(layout.upArrow)) {
        return +1;
    }
    if (on(layout.downArrow)) {
        return -1;
    }
    return 0;
}

}  // namespace kirpich::render
