#include "systems/serial_link.h"

#include <cstdint>

#include <kirpich/game_state.h>
#include <kirpich/serial_code.h>
#include <kirpich/serial_role.h>
#include <kirpich/serial_state.h>

#include "state/link_state.h"
#include "state/multiplayer_state.h"
#include "systems/picture.h"  // settingsOverSpectating

namespace kirpich::systems {

namespace {

bool isMaster(const GameContext& game) { return game.multiplayer.role == SerialRole::MASTER; }

// Handshake (tetris.asm:71-98), the interrupt's phase while protocolState is HANDSHAKE.
//
// At the title screen the byte elects the role: the SLAVE code means the other side answered as a
// slave, so this side is the master; the MASTER code means the other side clocked as a master, so this
// side is the slave; anything else leaves the role as it was. The connect screens elect the same way:
// a copy on one is a copy at its title with the cable in, and the joiner's confirm screen is where the
// host's handshake reaches it. A room's lobby, end-of-match screen, Room Updates page, tie-breaker screen,
// choice screen and Room menu elect the same way, and so do another player's profile opened from the Room menu
// and a copy watching a room's match, with or without the settings screen open over it: a room's next match is
// clocked from them. A copy that is on its way to the title screen does nothing, and neither does a copy showing
// the dropped-link notice or the notice that the room's host has removed its player, each of which goes there on
// the player's press. A copy anywhere else - the player's own profile among them - goes to the title screen: a
// byte arriving while it is not there means the other side has gone back to its own, and this side follows it.
void elect(GameContext& game, std::uint8_t byte) {
    if (byte == static_cast<std::uint8_t>(SerialRole::SLAVE)) {
        game.multiplayer.role = SerialRole::MASTER;
    } else if (byte == static_cast<std::uint8_t>(SerialRole::MASTER)) {
        game.multiplayer.role = SerialRole::SLAVE;
    }
}

void handshake(GameContext& game, std::uint8_t byte) {
    if (settingsOverSpectating(game)) {
        elect(game, byte);
        return;
    }
    switch (game.flow.gameState) {
        case GameState::TITLE_SCREEN:
        case GameState::CONNECT_MENU:
        case GameState::CONNECT_DIRECT:
        case GameState::CONNECT_SEARCH:
        case GameState::HOST_SETUP:
        case GameState::HOST_ROOM_SETUP:
        case GameState::HOST_WAITING:
        case GameState::GAME_RULES:
        case GameState::HOST_APPROVAL:
        case GameState::JOIN_WAITING:
        case GameState::JOIN_CONFIRM:
        case GameState::ROOM_LOBBY:
        case GameState::ROOM_RESULT:
        case GameState::ROOM_UPDATES:
        case GameState::ROOM_TIE_BREAK:
        case GameState::ROOM_CHOICE:
        case GameState::SPECTATING:
        case GameState::ROOM_MENU:
            elect(game, byte);
            return;
        case GameState::PROFILE:
            // Another player's profile is opened from the Room menu, and a room's next match is clocked from it as
            // from the menu.
            if (game.profileScreen.viewingSeat) {
                elect(game, byte);
            } else {
                game.flow.gameState = GameState::INIT_TITLE_SCREEN;
            }
            return;
        case GameState::INIT_TITLE_SCREEN:
        case GameState::LINK_DROPPED:
        case GameState::REMOVED_BY_HOST:
            return;
        default:
            game.flow.gameState = GameState::INIT_TITLE_SCREEN;
            return;
    }
}

// _Serial (tetris.asm:45-66): dispatch on the protocol phase, then mark the transfer completed.
//
// RECEIVE latches the byte. EXCHANGE latches it and, on the slave, stages the transmit byte for the next
// transfer and marks the transmit byte consumed. ACKNOWLEDGE latches it and, on the slave, stages the
// transmit byte. The master's EXCHANGE and ACKNOWLEDGE only latch: its next byte goes out from its own
// send. The original's delay in ACKNOWLEDGE paced the cable between transfers; the tick does that here.
void serialInterrupt(GameContext& game, std::uint8_t byte) {
    MultiplayerState& multiplayer = game.multiplayer;
    LinkState&        link        = game.link;

    switch (multiplayer.protocolState) {
        case SerialState::HANDSHAKE:
            handshake(game, byte);
            break;
        case SerialState::RECEIVE:
            multiplayer.rx = byte;
            break;
        case SerialState::EXCHANGE:
            multiplayer.rx = byte;
            if (!isMaster(game)) {
                link.staged    = multiplayer.tx;
                multiplayer.tx = kSerialConsumed;
            }
            break;
        case SerialState::ACKNOWLEDGE:
            multiplayer.rx = byte;
            if (!isMaster(game)) {
                link.staged = multiplayer.tx;
            }
            break;
    }

    multiplayer.transferCompleted = 1;
    link.handshakeWait            = 0;
}

}  // namespace

void onClockArrived(GameContext& game, std::uint8_t byte, bool thisCopyDialed) {
    LinkState& link = game.link;

    // Both copies pressed Start on two players and each clocked the MASTER code. The cable has no
    // answer to this - both read MASTER, both become the slave and wait on each other - so the copy
    // that was dialed gives way and the copy that dialed stands as master.
    if (link.handshakeWait > 0) {
        if (thisCopyDialed) {
            return;
        }
        link.outgoing.push_back({LinkByteKind::SHIFT, static_cast<std::uint8_t>(SerialRole::SLAVE)});
        game.multiplayer.role              = SerialRole::SLAVE;
        game.multiplayer.transferCompleted = 1;
        link.handshakeWait                 = 0;
        return;
    }

    // The register's byte answers the clock before the interrupt runs, so what the master reads is what
    // was staged before this transfer - the interrupt below stages the byte for the next one.
    link.outgoing.push_back({LinkByteKind::SHIFT, link.staged});

    // With the serial interrupt disabled the register still shifts, and nothing reads what arrived.
    if (!link.serialEnabled) {
        return;
    }
    serialInterrupt(game, byte);
}

void onShiftArrived(GameContext& game, std::uint8_t byte) { serialInterrupt(game, byte); }

void clockOut(GameContext& game, std::uint8_t byte) {
    game.link.staged = byte;
    game.link.outgoing.push_back({LinkByteKind::CLOCK, byte});
}

void startHandshake(GameContext& game) {
    LinkState& link = game.link;
    if (!link.linked) {
        // Nobody on the cable: the transfer completes having read nothing either side would elect a
        // role from.
        link.staged                        = static_cast<std::uint8_t>(SerialRole::MASTER);
        game.multiplayer.transferCompleted = 1;
        return;
    }
    clockOut(game, static_cast<std::uint8_t>(SerialRole::MASTER));
    link.handshakeWait = kHandshakeWaitTicks;
}

bool linkBarrier(GameContext& game, std::uint8_t slaveCode, std::uint8_t masterCode) {
    MultiplayerState& multiplayer = game.multiplayer;
    if (multiplayer.transferCompleted == 0) {
        return false;
    }
    multiplayer.transferCompleted = 0;

    if (isMaster(game)) {
        if (multiplayer.rx == slaveCode) {
            multiplayer.tx          = masterCode;
            multiplayer.sendPending = masterCode;
            return true;
        }
        multiplayer.tx          = kSerialBarrierRetry;
        multiplayer.sendPending = kSerialBarrierRetry;
        return false;
    }

    if (multiplayer.rx == masterCode) {
        return true;
    }
    multiplayer.tx = slaveCode;
    return false;
}

void linkBeat(GameContext& game) {
    MultiplayerState& multiplayer = game.multiplayer;
    LinkState&        link        = game.link;

    // The end of the frame turns the serial interrupt back on whenever the two-player flag is set
    // (tetris.asm:406-410). On the title screen that flag is the cursor, so moving it to two players
    // has a copy listening again even after the one-player config screen turned it off.
    if (multiplayer.isMultiplayer) {
        link.serialEnabled = true;
    }

    if (multiplayer.sendPending != 0 && isMaster(game)) {
        multiplayer.sendPending = 0;
        clockOut(game, multiplayer.tx);
    }

    if (link.handshakeWait > 0) {
        --link.handshakeWait;
        if (link.handshakeWait == 0) {
            multiplayer.transferCompleted = 1;
        }
    }
}

}  // namespace kirpich::systems
