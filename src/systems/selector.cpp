#include "systems/selector.h"

#include "data/sfx.h"  // SquareSfxId

namespace kirpich::systems {

bool changeSelector(GameContext& game, int& index, int count, SelectorInput input) {
    int next = 0;
    if (input.step != 0) {
        next = index + input.step;
        if (next < 0 || next >= count) {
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
