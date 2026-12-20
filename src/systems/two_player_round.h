#pragma once

// The two-player round: one frame of play on each copy, and the in-round exchange that carries each
// side's stack height, its attacks and the end of the round to the other.
//
// A frame of two-player play is a one-player frame with two differences: there is no score to award
// and no demo to step, and after the piece has moved the frame measures the stack, decides whether the
// round has ended, reads what the other side sent, and raises any garbage it sent. The round ends for a
// side when it clears its thirty lines (it sends $77 and has won) or tops out (it sends $AA and has
// lost); reading the other side's $77 or $AA ends it the other way. A round both sides end in the same
// exchange counts for nobody.
//
// The status byte each side sends every exchange is one byte read by value: its stack height 0-18, an
// attack of kAttackFlag | rows, or $77 or $AA at the end. An attack is composed when this side's clear
// has rows to send, goes out on the next exchange, stages on the other side, and rises into its field
// when the next piece spawns.
//
// Either copy can pause the round, and only the one that paused can let it go (The pause, below).
//
// Each handler and helper names its tetris.asm anchor; the exact protocol is in
// docs/contracts/serial-multiplayer-state.md, and the guide is docs/engine/two-player.md.

#include <cstddef>
#include <cstdint>
#include <span>

#include "data/misc.h"  // OamObject
#include "state/game_rules.h"
#include "state/multiplayer_state.h"
#include "systems/game_context.h"
#include "systems/stats.h"             // NowNanos
#include "systems/two_player_setup.h"  // TwoPlayerWiring, MusicQuery

namespace kirpich::systems {

class GameStateDispatcher;

// The height gauge beside the field, which shows the other side's stack: eighteen objects from entry
// 12, one per field row, raised from the bottom at y = kGaugeTopY and kGaugeStep apart, and parked off
// screen at kGaugeParkedY when not raised (tetris.asm:1638-1650, :1803-1824). The round's preparation
// builds them and every exchange moves them; their x, tile and priority never change.
inline constexpr std::size_t  kGaugeFirstObject = 12;
inline constexpr std::size_t  kGaugeObjects     = 18;
inline constexpr std::uint8_t kGaugeParkedY     = 0xF0;
inline constexpr std::uint8_t kGaugeTopY        = 0x98;
inline constexpr std::uint8_t kGaugeStep        = 8;
inline constexpr std::uint8_t kGaugeX           = 0x10;
inline constexpr std::uint8_t kGaugeTile        = 0xB6;

// A stack this many rows high plays the danger music (tetris.asm:1750).
inline constexpr std::uint8_t kDangerHeight = 12;

// The tally that has won a match played to `rules`: GameRules::wins, except at four, where the match is
// the cartridge's - first to four round wins, shown as five: the victory screen promotes a tally of four
// to five, and a tally of five has won the match.
[[nodiscard]] constexpr std::uint8_t winningTally(const GameRules& rules) noexcept {
    return rules.wins == kDefaultWins ? kDefaultWins + 1 : rules.wins;
}

// Whether either side's tally has won the match played to `rules`.
[[nodiscard]] constexpr bool matchWon(const MultiplayerState& multiplayer, const GameRules& rules) noexcept {
    return multiplayer.ourWins == winningTally(rules) || multiplayer.theirWins == winningTally(rules);
}

// Call_725 (tetris.asm:1064-1071): copy stored objects into the object buffer from entry `first` on.
void copyObjects(GameContext& game, std::size_t first, std::span<const OamObject> objects);

// ── State handler ───────────────────────────────────────────────────────────────────────────────────

// GameState_1A (tetris.asm:1670-1725) — one frame of two-player play:
//
//   1. object 39 is written as a heart at y = 0, off screen - the original writes it every frame and
//      nothing shows it;
//   2. HandleStartSelect - the soft-reset chord abandons the frame, and Start pauses;
//   3. a paused frame ends here;
//   4. the piece moves, drops, the rows are scanned, the piece locks and the cleared rows close up -
//      the one-player frame's steps without its score award and its demo hooks;
//   5. the stack is measured (measureStackHeight);
//   6. the end tests: this side's thirty lines done sends $77, sets WE_WON and goes to the round-end
//      jingle; a top-out this frame sends $AA and sets WE_LOST (the game-over curtain is already on
//      its way). Either one closes the round's recording and clears the garbage pipeline, and the
//      master asks for a send;
//   7. what the other side sent is read (readRoundStatus), and received garbage is applied or staged
//      (applyReceivedGarbage).
void twoPlayerGame(GameContext& game, const TwoPlayerWiring& wiring);

// ── The frame's helpers ─────────────────────────────────────────────────────────────────────────────

// Call_B9B (tetris.asm:1727-1766): this side's stack height - 18 less the first field row from the top
// with anything in it, 0 for an empty field - into outgoingStatus, and the danger-music law. At
// kDangerHeight or higher the danger music is cued unless it is already playing or the game-over
// buzzer is about to sound; below it, danger music that is playing gives way to the chosen music.
// `currentMusic` answers the song the driver is playing; unset, it answers no song.
void measureStackHeight(GameContext& game, const MusicQuery& currentMusic);

// Call_BF0 (tetris.asm:1783-1888): read the byte the last completed transfer brought, if one did, and
// answer it. By value:
//
//   $AA      the other side topped out: this side has won and goes to the round-end jingle with the
//            gauge full - or, having topped out itself, the round is drawn;
//   $77      the other side finished its lines: this side has lost and starts its own curtain - or,
//            having finished too, the round is drawn;
//   0        the gauge empties;
//   1-18     the gauge shows that height; 19 and up leave it alone;
//   $80|rows an attack. Under five rows it is staged in garbageRowsReceived, and this exchange sends
//            no attack of this side's own - that waits for the next one. Five or more is ignored.
//
// Then the send: a pending attack of this side's own becomes the status byte, the received byte is
// marked consumed, the status byte is staged, and the master asks for a send. `nowNanos` closes the
// round's recording when the $AA ends it here.
void readRoundStatus(GameContext& game, std::uint64_t nowNanos);

// ── The pause ───────────────────────────────────────────────────────────────────────────────────────
//
// The port's own law, in place of the original's, where only the master pauses and tells the slave so by
// sending one byte every frame. Either copy can pause the round, and only the one that paused can let it
// go. Each copy says when it starts holding the pause and when it stops, in a message of its own beside
// the protocol (LinkMessage::PAUSE), and the round is paused while either of them holds it.
//
// A paused round runs none of its frame, so the status exchange stands where it was: a byte that has
// arrived waits to be read, an attack in it included, and goes on from there when the round resumes.

// The other copy has started or stopped holding the round paused. The next beat puts it into effect.
void onPauseArrived(GameContext& game, bool held);

// Keep the pause in step with the two copies, once a tick between the link's arrivals and the dispatch.
// In a two-player round, or under the settings screen or the Room menu over one, and nowhere else:
//
//   - both copies pausing at once leaves the master holding the pause: the slave lets go of its own and
//     says so;
//   - a pause that has ended takes the settings screen down, and any screen it opened, or the Room menu,
//     and another player's profile opened from it, so the dispatch that follows finds the round
//     (closeSettings, systems/settings_screen.h; closeRoomMenuOverRound, render/screens/room/room_screens.h).
//     Only the other copy can end a pause while one of those is up;
//   - the pause or the end of one is put into effect (applyTwoPlayerPause, systems/gameplay.h).
//
// A pause that arrives before this copy's round has started waits for it, and one that arrives after
// this copy's round has ended is not shown: the other copy reads how the round ended when it resumes.
void twoPlayerPauseBeat(GameContext& game, const NowNanos& now = {});

// Call_C8C (tetris.asm:1890-1960): received garbage. A staged attack (garbageRowsPending) waits until
// the next spawn marks it with bit 7; then the field moves up by that many rows - the rows that leave
// the top are gone - the attack row fills the bottom rows, and the field wipe redraws it. With nothing
// staged, an attack just read (garbageRowsReceived) is staged.
void applyReceivedGarbage(GameContext& game);

// ── Installer ───────────────────────────────────────────────────────────────────────────────────────

// Install twoPlayerGame into its dispatch slot ($1A).
void installTwoPlayerRoundHandler(GameStateDispatcher& dispatcher, TwoPlayerWiring wiring);

}  // namespace kirpich::systems
