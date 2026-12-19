#pragma once

// A selector's logic: one of a list of options, held as its index, which the pad steps and the mouse cycles.
//
// Left and Right step through the options in their order, with an end stop at each end that does nothing and
// says nothing. A left click on the selector's row cycles to the next option, from the last back to the first,
// so a click on a selector of two gives it its other option. Each change cues TINK. The screen holds the index
// - or a value it maps to one - and reads its row's presses and clicks; the picture is
// render/components/selector.h.

#include "systems/game_context.h"

namespace kirpich::systems {

// Step `index`, one of `count` options, by `delta` (-1 or +1). Beyond either end it stays. Answers whether it
// moved.
bool stepSelector(GameContext& game, int& index, int count, int delta);

// The next of `count` options after `index`, the first after the last. Does nothing with fewer than two.
void cycleSelector(GameContext& game, int& index, int count);

}  // namespace kirpich::systems
