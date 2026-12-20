#pragma once

// The opponent's field: what this copy sends of its own, and what it keeps of the other's.
//
// Beside the two-player protocol, each copy sends the other a picture of its field once a tick while
// its round is on screen: the field as its displayed map holds it, and the falling piece as its object
// buffer holds it (FieldFrame, state/link_state.h). The map rather than the board, so the other side
// sees the wipe, the line-clear flash and the game-over curtain as this side does. The protocol never
// reads it: a round plays the same whether or not a field arrives.
//
// The link carries it as LinkMessage::FIELD (systems/link_transport.h), and render/opponent_field.h
// draws what is kept.

#include "state/link_state.h"
#include "systems/game_context.h"

namespace kirpich::systems {

// Whether this copy's field crosses the link this tick: while its round is the screen that is up
// (twoPlayerRoundOnScreen, systems/picture.h). Under the settings screen the map holds that screen, so
// nothing crosses and the other side keeps the last field it was sent.
[[nodiscard]] bool fieldCrossesThisTick(const GameContext& game) noexcept;

// This copy's field as it goes out: the displayed map's field window, and the falling piece's four
// entries of the object buffer - place, tile and the horizontal flip, the one attribute a piece's
// parts carry.
[[nodiscard]] FieldFrame fieldFrame(const GameContext& game);

// The other copy's field has arrived: it replaces the one LinkState::opponent holds.
void onFieldArrived(GameContext& game, const FieldFrame& frame);

// Forget the opponent's field once this copy's round is over, so the next round opens on an empty one
// rather than on the last one's final board. Keeps it while the round is up, and under the settings
// screen or the Room menu over a pause, where it comes back when they close. The transport calls it every tick before
// it applies what arrived.
void forgetOldOpponentField(GameContext& game);

}  // namespace kirpich::systems
