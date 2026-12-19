#pragma once

// The countdown before every two-player round (GET_READY): `get ready` over 3, 2 and 1, half a second each,
// drawn inside both fields over the round's screen. Both copies count it, in a Host Game and in a
// room alike, from the tick each lays the round (initTwoPlayerRound, systems/two_player_setup.h), so the two
// players see the round they are about to play before their pieces fall. Single player never enters it.
//
// The round's screen is up while it counts: each copy's field crosses the link as it does in play, and the
// other player's field is drawn beside this one's (systems::twoPlayerRoundOnScreen). The bulk transfer
// follows it - when 1 has stood its half second the countdown goes to INIT_2P_GAME_2, where the master sends
// its starting garbage and its piece list - so a copy that finishes counting first waits there for the other,
// as it waits at any sync. The master's rules go out on the tick the round is laid, before the count.
//
// No press acts on it - the reset chord still resets, as on every screen - and the round's pause cannot be
// taken. The music the music screen started plays on. It draws nothing itself: its picture is FieldCountdown
// (screen.h beside this file), placed in both fields by the host program.

#include <cstdint>

#include "systems/game_context.h"

namespace kirpich::systems {

class GameStateDispatcher;

// How long each number stands: half a second of ticks.
inline constexpr std::uint16_t kGetReadyCountTicks = 30;

// One tick of the countdown. When 1 has stood kGetReadyCountTicks, the countdown resets and the copy goes to
// INIT_2P_GAME_2.
void getReadyFrame(GameContext& game);

// Install the countdown into GET_READY.
void installGetReady(GameStateDispatcher& dispatcher);

}  // namespace kirpich::systems
