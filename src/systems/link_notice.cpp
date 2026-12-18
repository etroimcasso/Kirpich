#include "systems/link_notice.h"

#include <array>
#include <span>

#include <kirpich/action.h>
#include <kirpich/game_state.h>
#include <kirpich/serial_role.h>

#include "retropp/input.h"  // actionId
#include "state/link_state.h"
#include "state/multiplayer_state.h"
#include "systems/game_state_dispatcher.h"
#include "systems/settings_screen.h"  // closeSettings
#include "systems/two_player_round.h"  // winningTally

namespace kirpich::systems {

namespace {

bool pressed(const GameContext& game, Action action) {
    return game.joypad.pressed.test(retropp::actionId(action));
}

// The places a copy can be without being part of a two-player conversation: no role elected, or the
// title and copyright screens, where a role elected by a finished handshake is not yet in use.
bool outsideTwoPlayerPlay(const GameContext& game) {
    // A copy waiting in a room is in the room's conversation whether or not a role has been elected.
    if (game.room.inRoom) {
        return false;
    }
    if (game.multiplayer.role != SerialRole::MASTER && game.multiplayer.role != SerialRole::SLAVE) {
        return true;
    }
    switch (game.flow.gameState) {
        case GameState::INIT_TITLE_SCREEN:
        case GameState::TITLE_SCREEN:
        case GameState::INIT_COPYRIGHT:
        case GameState::COPYRIGHT_SCREEN:
        case GameState::COPYRIGHT_SCREEN_SKIPPABLE:
            return true;
        default:
            return false;
    }
}

// The protocol back to boot. Whether a peer is connected, whether the serial interrupt is enabled and who
// is on the other end are about the cable, not the conversation, and are kept.
void resetProtocol(GameContext& game) {
    game.multiplayer.reset();

    LinkState&  link          = game.link;
    const bool  linked        = link.linked;
    const bool  serialEnabled = link.serialEnabled;
    const auto  profile       = link.opponentProfile;
    const bool  iconPending   = link.opponentIconPending;
    link.reset();
    link.linked              = linked;
    link.serialEnabled       = serialEnabled;
    link.opponentProfile     = profile;
    link.opponentIconPending = iconPending;
}

void toTitle(GameContext& game) { game.flow.gameState = GameState::INIT_TITLE_SCREEN; }

// What a button does on the notice, as data: the two presses that dismiss the achievements notice
// dismiss this one too.
using Effect = void (*)(GameContext&);

struct Bind {
    Action action;
    Effect effect;
};

constexpr std::array kNoticeBinds{
    Bind{Action::Confirm, toTitle},
    Bind{Action::Start, toTitle},
};

void dispatch(GameContext& game, std::span<const Bind> binds) {
    for (const Bind& bind : binds) {
        if (pressed(game, bind.action)) {
            bind.effect(game);
            return;
        }
    }
}

}  // namespace

void peerLeft(GameContext& game, const LinkNoticeWiring& wiring) {
    if (game.flow.gameState == GameState::LINK_DROPPED) {
        return;
    }
    recordLinkDropped(game);

    if (outsideTwoPlayerPlay(game)) {
        // On the title screen the two-player flag is the cursor, so it stays where the player left it.
        const bool cursor = game.multiplayer.isMultiplayer;
        resetProtocol(game);
        game.multiplayer.isMultiplayer = cursor;
        return;
    }

    // Both do nothing when no round or no match is open, which is the case on the setup screens.
    endRound(game, wiring.now ? wiring.now() : 0);
    recordMatchAbandoned(game);

    if (game.screens.settingsOpen && game.screens.settingsReturn == GameState::TWO_PLAYER_GAME) {
        closeSettings(game);
    }

    resetProtocol(game);
    game.room.reset();
    game.flow.paused              = false;
    game.audioCues.resetRequested = true;  // the round's music stops under the notice
    game.flow.gameState           = GameState::LINK_DROPPED;
}

void opponentLeftRoom(GameContext& game, const LinkNoticeWiring& wiring) {
    endRound(game, wiring.now ? wiring.now() : 0);
    recordMatchAbandoned(game);

    if (game.screens.settingsOpen && game.screens.settingsReturn == GameState::TWO_PLAYER_GAME) {
        closeSettings(game);
    }

    resetProtocol(game);
    game.multiplayer.ourWins      = winningTally(game.flow.twoPlayerRules);
    game.flow.paused              = false;
    game.audioCues.resetRequested = true;
    game.flow.gameState           = GameState::ROOM_RESULT;
}

void linkNotice(GameContext& game) { dispatch(game, kNoticeBinds); }

void installLinkNotice(GameStateDispatcher& dispatcher) {
    dispatcher.setHandler(GameState::LINK_DROPPED, linkNotice);
}

}  // namespace kirpich::systems
