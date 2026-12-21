#include "render/screens/about/about.h"

#include <utility>

#include <kirpich/action.h>
#include <kirpich/game_state.h>

#include "data/sfx.h"       // SquareSfxId
#include "retropp/input.h"  // actionId
#include "systems/game_state_dispatcher.h"
#include "systems/input.h"  // PointerState
#include "systems/page_arrows.h"  // pageDownArrowAt

namespace kirpich::systems {

namespace {

bool pressed(const GameContext& game, Action action) {
    return game.joypad.pressed.test(retropp::actionId(action));
}

// Whether this frame asks to go back: Down, B, the right button, or a click on the down arrow.
bool goesBack(const GameContext& game) {
    const PointerState& mouse = game.joypad.pointer;
    return pressed(game, Action::MenuDown) || pressed(game, Action::Back) || (mouse.onScreen && mouse.rightClicked) ||
           (mouse.onScreen && mouse.clicked && pageDownArrowAt(mouse.cursor.x, mouse.cursor.y));
}

}  // namespace

void openAboutScreen(GameContext& game) {
    game.flow.gameState   = GameState::ABOUT_SCREEN;
    game.audioCues.square = SquareSfxId::CHANGE_SCREEN;
}

void aboutScreen(GameContext& game, const SettingsWiring& wiring) {
    if (goesBack(game)) {
        returnToSettings(game, wiring);
    }
}

void installAboutScreen(GameStateDispatcher& dispatcher, SettingsWiring wiring) {
    dispatcher.setHandler(GameState::ABOUT_SCREEN, [wiring = std::move(wiring)](GameContext& g) {
        aboutScreen(g, wiring);
    });
}

}  // namespace kirpich::systems
