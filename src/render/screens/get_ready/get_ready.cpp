#include "render/screens/get_ready/get_ready.h"

#include <kirpich/game_state.h>

#include "systems/game_state_dispatcher.h"

namespace kirpich::systems {

void getReadyFrame(GameContext& game, const TwoPlayerWiring& wiring) {
    GetReadyState& countdown = game.getReady;
    ++countdown.ticks;
    if (countdown.count > 0) {
        if (countdown.ticks >= kGetReadyCountTicks) {
            --countdown.count;
            countdown.ticks = 0;
        }
        return;
    }
    if (countdown.ticks >= kGoTicks) {
        beginRoundAfterCountdown(game, wiring);
    }
}

void installGetReady(GameStateDispatcher& dispatcher, TwoPlayerWiring wiring) {
    dispatcher.setHandler(GameState::GET_READY, [wiring](GameContext& g) { getReadyFrame(g, wiring); });
}

}  // namespace kirpich::systems
