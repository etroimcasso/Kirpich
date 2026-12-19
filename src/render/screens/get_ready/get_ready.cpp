#include "render/screens/get_ready/get_ready.h"

#include <kirpich/game_state.h>

#include "systems/game_state_dispatcher.h"

namespace kirpich::systems {

void getReadyFrame(GameContext& game) {
    GetReadyState& countdown = game.getReady;
    ++countdown.ticks;
    if (countdown.ticks < kGetReadyCountTicks) {
        return;
    }
    if (countdown.count > 1) {
        --countdown.count;
        countdown.ticks = 0;
        return;
    }
    countdown.reset();
    game.flow.gameState = GameState::INIT_2P_GAME_2;
}

void installGetReady(GameStateDispatcher& dispatcher) {
    dispatcher.setHandler(GameState::GET_READY, getReadyFrame);
}

}  // namespace kirpich::systems
