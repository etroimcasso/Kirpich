#include "systems/selector.h"

#include <algorithm>

#include "data/sfx.h"  // SquareSfxId

namespace kirpich::systems {

bool changeSelector(GameContext& game, int& index, int count, SelectorInput input) {
    int next = 0;
    if (input.step > 0) {
        next = std::min(index + input.step, count - 1);
        if (next <= index) {
            return false;
        }
    } else if (input.step < 0) {
        next = std::max(index + input.step, 0);
        if (next >= index) {
            return false;
        }
    } else {
        if (count < 2) {
            return false;
        }
        next = (index + 1) % count;
    }
    index                 = next;
    game.audioCues.square = SquareSfxId::TINK;
    return true;
}

}  // namespace kirpich::systems
