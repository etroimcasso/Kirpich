#pragma once

// The end of a two-player round and of the match: both copies meeting after the round, the victory or
// defeat screen each one shows, and the rematch.
//
// The flow, on each copy:
//
//   TWO_PLAYER_END_JINGLE  the round has ended on this side; once its timer runs out, both sides meet
//                          at a barrier, and the round's outcome is recorded
//   INIT_2P_VICTORY        this side won: the victory screen, its tally raised
//   INIT_2P_DEFEAT         this side lost: the defeat screen, the other side's tally raised
//   TWO_PLAYER_VICTORY     the victory screen's animation, until the master leaves it
//   TWO_PLAYER_DEFEAT      the defeat screen's animation, until the master leaves it
//   INIT_2P_GAME_3         both sides meet at a barrier again; the match goes on with the next round,
//                          or, when a side's tally has won it, the end-of-match screen
//                          (ROOM_RESULT, render/screens/room/room_screens.h) follows
//
// A drawn round - both sides ended in the same exchange - raises no tally, and its screen hides the
// crying loser. A match is first to the host's wins (GameRules::wins, read from GameFlowState::twoPlayerRules)
// and is won at winningTally (systems/two_player_round.h). At four wins it is the cartridge's: the screen
// promotes a tally of four to five, a stamp a win, four stamps at five. To fewer wins a stamp a win; past four
// the row holds the face in its first box and the tally's digits after it (ResultTallies,
// render/two_player_names.h). The screen of a match that has been won runs for a fixed count of beats and then
// leaves by itself. Below it, the master's Start leaves (only the master's screen shows PUSH START), and the
// slave leaves when it reads the master's start code.
//
// The screens are the cartridge's own: the first background map drawn from the two banner strips, each
// side's name and wins, and the characters as scene sprites. A side's name is its player's username where
// there is one and MARIO or LUIGI in the banner's letters where there is none. The art has no font, so for a
// username the handler leaves the name's cells blank and the frame draws it over them (ResultNames,
// render/two_player_names.h), and the same for the stamps of a player with an icon of their own
// (ResultIcons). systems/two_player_names.h has the places. Each handler names its tetris.asm anchor;
// the exact protocol is in docs/contracts/serial-multiplayer-state.md, and the guide is
// docs/engine/two-player.md.

#include <cstddef>

#include "state/player_profile.h"  // PlayerProfile
#include "systems/game_context.h"

namespace kirpich::systems {

class GameStateDispatcher;

// The victory screen's big winner is the scene's first sprite slot (SpriteRendererState::slots); which of its
// poses it is in is that slot's sprite.
inline constexpr std::size_t kBigWinnerSlot = 0;

// GameState_1B (tetris.asm:1962-2004) — the round has ended on this side. Once timer1 runs out: the
// protocol goes to ACKNOWLEDGE, a round both sides ended in the same exchange is marked as not counting
// (this side topped out and read the other's top-out, or finished its lines and read the other's), and
// both sides meet at the round-end barrier. Through it, the round's outcome is recorded and the copy
// goes to the victory screen if this side won and the defeat screen otherwise, with timer1 at 40 and
// the screen's beat count at 29.
void twoPlayerRoundEnd(GameContext& game);

// GameState_1D (tetris.asm:2007-2047) — once timer1 runs out: unless the round does not count, this
// side's tally goes up; the screen is drawn; the winner's three sprites are loaded (Mario's on the
// master, Luigi's on the slave), the crying loser hidden for a round that does not count; and the round
// music plays - or the match music, when this side's tally is five.
//
// `profile` is this player's, read for their username and whether they have an icon of their own; null, this
// side is MARIO or LUIGI with the face. The other side's comes from the profile the link holds. A side with
// an icon of its own has no stamps written. One with a username has its plate's five cells blank, on two rows
// under a raised top edge for a name longer than five characters, and at a tally of five the line across the screen is ` WINS!` after as many blank cells as the name
// has characters, the whole of it underlined.
void initTwoPlayerVictory(GameContext& game, const PlayerProfile* profile = nullptr);

// GameState_1E (tetris.asm:2163-2203) — the same for a loss: the other side's tally, the loser's two
// sprites, the small winner hidden for a round that does not count, and the match music when the other
// side's tally is five. The names and the stamps are written the same way.
void initTwoPlayerDefeat(GameContext& game, const PlayerProfile* profile = nullptr);

// GameState_20 (tetris.asm:2049-2160) — the victory screen. The master leaves on Start, or, at a tally
// of five, when the beat count reaches zero; it sends the start code as it goes. The slave leaves when
// it reads the start code. Otherwise the screen animates: every 25 frames a beat - the big winner
// jumps, PUSH START shows on the jump's high half, and the beat count goes down - and the small loser
// cries every 15 frames, or, at a tally of five, sinks into the ground in a cloud of smoke. Leaving
// goes to INIT_2P_GAME_3 and sets the transfer flag to that state's byte, as the original does.
void twoPlayerVictoryScreen(GameContext& game);

// GameState_21 (tetris.asm:2205-2318) — the defeat screen, the same way round: the small winner jumps,
// and the big loser cries, or at the other side's tally of five sinks out of sight and leaves a cloud
// of smoke.
void twoPlayerDefeatScreen(GameContext& game);

// GameState_1F (tetris.asm:2635-2659) — once timer1 runs out: the objects cleared, the round's
// not-counting mark cleared, and both sides meet at the rematch barrier. Through it, the sound driver is
// reinitialized. Below the match's winning tally the copy goes to the height screen's init, and the next
// round of the match starts from there at once (subsequentRound). At it the match is recorded as won or
// lost, and the copy goes to the end-of-match screen (ROOM_RESULT, enterRoomResult in
// render/screens/room/room_screens.h) as the match's winner or loser - in a room telling the host how it
// ended, and in a Host Game waiting there for the master's Start, which takes both copies to the height
// screen for the next match.
void twoPlayerRematch(GameContext& game);

// ── Installer ───────────────────────────────────────────────────────────────────────────────────────

// Install the six handlers above into their dispatch slots ($1B, $1D, $1E, $20, $21, $1F). The two inits
// read `profile` each time they run, so it must outlive the dispatcher's use of them.
void installTwoPlayerVictoryHandlers(GameStateDispatcher& dispatcher,
                                     const PlayerProfile* profile = nullptr);

}  // namespace kirpich::systems
