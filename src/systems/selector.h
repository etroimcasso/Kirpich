#pragma once

// A selector's logic: one of a list of options, held as its index, which the pad steps and the mouse steps or
// cycles. The picture is render/components/selector.h; this is the whole of its input, and every option row in
// the game changes through it.
//
// Left and Right step through the options in their order, with an end stop at each end that does nothing and
// says nothing. A left click on one of the selector's arrows steps that way, as Left or Right does - and does
// nothing where an end's arrow would stand. A left click anywhere else on its row - the label, the option -
// cycles to the next option, from the last back to the first, so a click on the words of a selector of two
// gives it its other option. Each change cues TINK.
//
// The screen holds the index - or a value it maps to one - finds which row a press or a click is for, and hands
// changeSelector what happened; it writes back the option the selector lands on when it answers true:
//
//     int index = ui.rules.ghost ? 1 : 0;
//     if (changeSelector(game, index, 2, selectorPress(+1))) ui.rules.ghost = index == 1;            // Right
//     if (changeSelector(game, index, 2, selectorClick(layout, mouse.cursor.x))) ...                 // a click

#include "render/components/selector.h"  // SelectorLayout, selectorClickStep
#include "systems/game_context.h"

namespace kirpich::systems {

// What happened to a selector this frame: a step of -1 or +1, or a cycle (0).
struct SelectorInput {
    int step = 0;

    friend constexpr bool operator==(const SelectorInput&, const SelectorInput&) = default;
};

// Left (-1) or Right (+1) pressed on the selector's row.
[[nodiscard]] constexpr SelectorInput selectorPress(int direction) noexcept {
    return {.step = direction < 0 ? -1 : +1};
}

// A left click at `x` on the row of the selector laid out at `layout`: a step on either arrow's column, a cycle
// anywhere else (render::selectorClickStep).
[[nodiscard]] constexpr SelectorInput selectorClick(const render::SelectorLayout& layout, int x) noexcept {
    return {.step = render::selectorClickStep(layout, x)};
}

// Change `index`, one of `count` options, by `input`: a step stays put beyond either end, a cycle does nothing
// with fewer than two options. Answers whether `index` changed; a change cues TINK.
bool changeSelector(GameContext& game, int& index, int count, SelectorInput input);

}  // namespace kirpich::systems
