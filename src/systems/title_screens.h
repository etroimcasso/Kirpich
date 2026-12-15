#pragma once

// The copyright and title screens: the states a player sees from power-on until they pick a mode. Each
// screen is one game state — the frame dispatcher runs its handler once per frame — so these are free
// functions on GameContext, the same shape as the menu, piece, line-clear, and scoring systems; they
// own no state of their own.
//
// The flow: the copyright chain (initCopyrightScreen -> copyrightHold -> copyrightSkippable) shows the
// timed copyright notices, which any button press or the timer skips; it hands off to the title screen
// (initTitleScreen -> titleScreen). The title screen runs an attract countdown that launches a demo when
// it expires, and a one/two-player cursor; pressing Start in one-player enters the config screen
// (initConfigScreen in systems/menu_screens.h). The exact per-screen effects, the field clears, the
// board paint, the input laws, and the transitions — with source line anchors — are in
// docs/contracts/title-screens.md.
//
// What these do NOT do: draw anything. Loading tiles and tilemaps, turning the LCD on, and compiling the
// sprite slots into the display are the renderer's job; the handlers mutate the board, the sprite-object
// slots, the object buffer, the audio cue mailbox, and the game-flow selections, timers, and state. The
// demo launch is a seam the demo system fills (StartDemoHook below); the link cable's transfers are
// systems/serial_link.h's, and two-player Start with nobody linked leads to the connect screens
// (render/screens/connect/connect.h).

#include <cstddef>
#include <functional>
#include <string_view>

#include "systems/game_context.h"

namespace kirpich::systems {

class GameStateDispatcher;

// The two words the title screen's bottom row can hold: the settings item alone when the statistics
// are switched off, and both items under the player-count columns when they are on.
inline constexpr std::string_view kTitleSettingsWord = "settings";
inline constexpr std::string_view kTitleStatsWord    = "stats";

// The buffer entry the bottom row starts at, and the span it is given. The span is sized to the
// longer of the two layouts - each item costs one object per cell of its word and one per cell of the
// line under it - and the shorter layout simply leaves the rest of it empty.
//
// The row is given a fixed span so that what follows it keeps its entries. An object the game writes
// into the buffer itself is named for the entry it sits in (src/render/sprites.cpp), so an entry that
// changes hands between two frames is one the renderer can match to the last object there and glide
// between the two positions - which is what the copyright line did, a letter at a time, whenever the
// statistics were switched on or off.
inline constexpr std::size_t kTitleFirstBottomObject = 1;
inline constexpr std::size_t kTitleBottomRowObjects =
    2 * (kTitleSettingsWord.size() + kTitleStatsWord.size());
inline constexpr std::size_t kTitleCopyrightFirstObject =
    kTitleFirstBottomObject + kTitleBottomRowObjects;

// Lay the title screen's own objects down for the setting as it now stands: the bottom row, the
// copyright line under it, and the selector over it.
//
// The title screen does this itself every frame, so it is not something that screen needs. It is for a
// screen RETURNING to the title after changing whether the statistics are offered. A screen that saved
// the object buffer on its way in puts back the row the player left, and the title's own redraw does
// not happen until its next tick - so the frames in between show the old row, and the renderer glides
// its words to the new one. Calling this on the way out leaves the first frame back already correct.
void refreshTitleScreenObjects(GameContext& game, bool twoItems);

// The seam the title screen fires when its attract countdown reaches zero, where the original launches an
// attract demo (StartDemo). The default is a no-op — a build without the demo system idles at the title —
// and the demo system installs the real launch; tests pass a probe to confirm the seam fires at the right
// point.
using StartDemoHook = std::function<void(GameContext&)>;

// Whether the player has asked for the statistics to be offered (Settings::showStats). Asked per
// frame rather than read once, so switching it off in the settings screen and coming back leaves the
// title screen the one item it has always had.
//
// The title screen reads a setting through a seam for the same reason the config screen reads the
// extra-modes flag through one: the settings are the host's, they outlive a reset, and they are not
// part of the machine's state.
//
// A build that binds nothing has the statistics off, which is the shipped default.
using ShowStatsQuery = std::function<bool()>;

// ── State handlers ──────────────────────────────────────────────────────────────────────────────────

// GameState_24 — init the copyright screen: clear the object buffer, seed the piece ring from the demo
// list, arm the display timer, and enter the copyright hold.
void initCopyrightScreen(GameContext& game);

// GameState_25 — hold the copyright screen for the display timer, then advance to the skippable copyright
// screen.
void copyrightHold(GameContext& game);

// GameState_35 — the skippable copyright screen: any newly-pressed input, or the display timer expiring,
// advances to the title-screen init.
void copyrightSkippable(GameContext& game);

// GameState_06 — init the title screen: reset leftover game state from a prior round, clear the score and
// line-clear tallies, paint the title board (walls and floor), place the one/two-player cursor, cue the
// title music, and arm the attract countdown.
//
// The bottom row is the port's own, and it holds one item or two: the settings item alone, centered, or
// settings and stats under the one- and two-player columns once the statistics are switched on.
void initTitleScreen(GameContext& game, const ShowStatsQuery& showStats = {});

// GameState_07 — the title screen: run the attract countdown (firing startDemo when it expires), and the
// one/two-player cursor. Left/Right move it and Select turns heart mode on and off. Start (or A) in
// one-player enters the config screen. In two-player, a copy already elected master goes to the music
// screen; a copy linked to another clocks the handshake (startHandshake, systems/serial_link.h), and the
// screen's poll goes to the music screen once a role is elected; a copy with nobody linked opens the
// connection menu (openConnectMenu, render/screens/connect/connect.h).
//
// Down and up move between the player-count row and the port's own bottom row. On a bottom row holding
// two items, left and right move between them; each leaves the other's column where the player left it,
// exactly as moving down and back up leaves the player count alone.
void titleScreen(GameContext& game, const StartDemoHook& startDemo = {},
                 const ShowStatsQuery& showStats = {});

// .launchMultiplayer (tetris.asm:686-687): leave for the two-player music screen, zeroing what leaving
// the title screen zeroes - the frame timer, the three difficulty selections and the demo. The title
// screen's poll calls it once a role is elected, and so do the connect screens once the handshake they
// carried has elected one.
void launchMultiplayer(GameContext& game);

// ── Installer ─────────────────────────────────────────────────────────────────────────────────────

// Install the five copyright / title handlers into their dispatch slots ($24, $25, $35, $06, $07).
//
// The demo seam is bound here because the title-screen handler that fires it is wrapped in this call.
// It defaults to empty, so a build that installs only these screens still runs — it simply idles at
// the title instead of playing a demo. The statistics query defaults the same way, to off.
void installTitleScreenHandlers(GameStateDispatcher& dispatcher, StartDemoHook startDemo = {},
                                ShowStatsQuery showStats = {});

}  // namespace kirpich::systems
