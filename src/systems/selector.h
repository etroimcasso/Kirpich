#pragma once

// A selector's logic: one of a list of options, held as its index, which the pad steps and the mouse steps or
// cycles. The picture is render/components/selector.h; this is the whole of its input, and every option row in
// the game changes through it.
//
// Left and Right step through the options in their order, with an end stop at each end that does nothing and
// says nothing. A step can be of more than one option - the rotation editor's Up and Down move ten - and goes
// as far as there are options that way: it stops at the end, and is an end stop only when it cannot move at
// all. A left click on one of the selector's arrows steps that way, as Left or Right does - and does nothing
// where an end's arrow would stand; a click on an up or a down arrow steps as far as the screen's Up and Down
// do. A left click anywhere else on its row - the label, the option - cycles to the next option, from the last
// back to the first, so a click on the words of a selector of two gives it its other option. Each change cues
// TINK.
//
// The screen holds the index - or a value it maps to one - finds which row a press or a click is for, and hands
// changeSelector what happened; it writes back the option the selector lands on when it answers true:
//
//     int index = ui.rules.ghost ? 1 : 0;
//     if (changeSelector(game, index, 2, selectorPress(+1))) ui.rules.ghost = index == 1;            // Right
//     if (changeSelector(game, index, 2, selectorClick(layout, mouse.cursor.x))) ...                 // a click
//
// The screen also decides when a press fires - on the press alone, or again while it is held on the key
// repeat - and hands changeSelector each one as it fires.

#include "render/components/selector.h"  // SelectorLayout, selectorClickStep
#include "systems/game_context.h"

namespace kirpich::systems {

// What happened to a selector this frame: a step of that many options, back while negative and on while
// positive, or a cycle (0).
struct SelectorInput {
    int step = 0;

    friend constexpr bool operator==(const SelectorInput&, const SelectorInput&) = default;
};

// A press on the selector's row that steps it `step` options: -1 for Left and +1 for Right, or as many as the
// screen's press moves. A press is never a cycle; pass a step other than 0.
[[nodiscard]] constexpr SelectorInput selectorPress(int step) noexcept {
    return {.step = step};
}

// A left click at `x` on the row of the selector laid out at `layout`: a step on either arrow's column, a cycle
// anywhere else (render::selectorClickStep).
[[nodiscard]] constexpr SelectorInput selectorClick(const render::SelectorLayout& layout, int x) noexcept {
    return {.step = render::selectorClickStep(layout, x)};
}

// A left click at (x, y) on a selector whose layout has an up and a down arrow: `verticalStep` options on the up
// arrow's square, as many back on the down arrow's (render::selectorArrowAt), and otherwise what a click at `x`
// is on its row (the overload above).
[[nodiscard]] constexpr SelectorInput selectorClick(const render::SelectorLayout& layout, int x, int y,
                                                    int verticalStep) noexcept {
    if (const int way = render::selectorArrowAt(layout, x, y); way != 0) {
        return {.step = way * verticalStep};
    }
    return selectorClick(layout, x);
}

// Change `index`, one of `count` options, by `input`. A step moves `index` as far as it goes toward the end it
// points to, stopping on the first or the last option, and changes nothing when `index` already stands there; a
// cycle moves to the next option, from the last to the first, and does nothing with fewer than two. Answers
// whether `index` changed; a change cues TINK.
bool changeSelector(GameContext& game, int& index, int count, SelectorInput input);

}  // namespace kirpich::systems
