#include "systems/selector.h"

#include "data/sfx.h"  // SquareSfxId

namespace kirpich::systems {

bool stepSelector(GameContext& game, int& index, int count, int delta) {
    const int next = index + delta;
    if (next < 0 || next >= count) {
        return false;
    }
    index                 = next;
    game.audioCues.square = SquareSfxId::TINK;
    return true;
}

void cycleSelector(GameContext& game, int& index, int count) {
    if (count < 2) {
        return;
    }
    index                 = (index + 1) % count;
    game.audioCues.square = SquareSfxId::TINK;
}

}  // namespace kirpich::systems
