#pragma once

// The countdown before every two-player round (GET_READY): `get ready` over 3, 2 and 1, then `go!`, half a second
// each, and then the round begins. Both copies count it, in a Host Game and in a room alike,
// from the tick each leaves the height screen - or, for a rematch, the tick each starts the next round - so the
// two players are ready before their pieces fall. Single player never enters it.
//
// Nothing crosses the link while it runs: the start code's transfer has completed before it begins, and the
// round's own rules and bulk transfer bring the two copies back into step after it, as they do without it. No
// press acts on it - the reset chord still resets, as on every screen - and the round's pause cannot be taken.
// The music the music screen started plays on.
//
// When `go!` has stood its second, the countdown does what the round start did before it: the master lays its
// starting garbage, then a first round goes to INIT_2P_GAME and a rematch runs the round init in the same tick
// (systems/two_player_setup.h). `go!` stays on the screen until the round init has drawn the round. It draws
// nothing itself: its picture is GetReadyScreen (screen.h beside this file).

#include "systems/game_context.h"
#include "systems/two_player_setup.h"  // TwoPlayerWiring

namespace kirpich::systems {

class GameStateDispatcher;

// How long each number stands, and `go!` after them: half a second of ticks.
inline constexpr std::uint16_t kGetReadyCountTicks = 30;
inline constexpr std::uint16_t kGoTicks            = 30;

// One tick of the countdown.
void getReadyFrame(GameContext& game, const TwoPlayerWiring& wiring);

// Install the countdown into GET_READY.
void installGetReady(GameStateDispatcher& dispatcher, TwoPlayerWiring wiring);

}  // namespace kirpich::systems
