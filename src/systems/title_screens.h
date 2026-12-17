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
// systems/serial_link.h's. Two-player Start with nobody linked leads to the connect screens
// (render/screens/connect/connect.h), by way of the notice that a username is required
// (render/screens/profile/profile.h) while the player has set none.

#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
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
// between the two positions. With the span fixed, switching the statistics on or off leaves the copyright
// line where it stands.
inline constexpr std::size_t kTitleFirstBottomObject = 1;
inline constexpr std::size_t kTitleBottomRowObjects =
    2 * (kTitleSettingsWord.size() + kTitleStatsWord.size());
inline constexpr std::size_t kTitleCopyrightFirstObject =
    kTitleFirstBottomObject + kTitleBottomRowObjects;

// What the title screen's cursor can stand on: the two player counts, and the bottom row's items, of which
// STATS is there only while that row holds two.
enum class TitleItem : std::uint8_t { ONE_PLAYER, TWO_PLAYER, SETTINGS, STATS };

// The two rows, in pixels of the Game Boy's screen, as the mouse finds them: the player counts from the top of
// their words, and the bottom row from under the player counts' line to just over the copyright line.
inline constexpr int kTitlePlayerRowTop  = 112;
inline constexpr int kTitleBottomRowTop  = 122;
inline constexpr int kTitleBottomRowEnd  = 134;

// The item under a pixel of the screen, or nothing off the two rows. Two items on a row halve the screen's width
// between them; the settings item has the whole of it while it is alone.
[[nodiscard]] constexpr std::optional<TitleItem> titleItemAt(int x, int y, bool twoItems) noexcept {
    constexpr int kWidth = 160;
    if (x < 0 || x >= kWidth || y < kTitlePlayerRowTop || y >= kTitleBottomRowEnd) {
        return std::nullopt;
    }
    const bool right = x >= kWidth / 2;
    if (y < kTitleBottomRowTop) {
        return right ? TitleItem::TWO_PLAYER : TitleItem::ONE_PLAYER;
    }
    return twoItems && right ? TitleItem::STATS : TitleItem::SETTINGS;
}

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

// Whether the player has set a username (PlayerProfile::name, state/player_profile.h). Two-player Start
// with nobody linked asks it before it opens the connection menu: while it answers false, the notice that a
// username is required opens instead (openUsernameRequired, render/screens/profile/profile.h). One-player
// play never asks.
//
// A build that binds nothing has no profile to ask about, and the menu opens.
using UsernameSetQuery = std::function<bool()>;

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
// connection menu (openConnectMenu, render/screens/connect/connect.h), or the notice that a username is
// required while `usernameSet` answers false.
//
// Down and up move between the player-count row and the port's own bottom row. On a bottom row holding
// two items, left and right move between them; each leaves the other's column where the player left it,
// exactly as moving down and back up leaves the player count alone.
//
// The mouse puts the cursor on the item it moves onto (titleItemAt), cueing nothing, and its left button there does
// what Start does on that item. Its right button does nothing: the title screen has no screen to go back to.
void titleScreen(GameContext& game, const StartDemoHook& startDemo = {},
                 const ShowStatsQuery& showStats = {}, const UsernameSetQuery& usernameSet = {});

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
// the title instead of playing a demo. The two queries default the same way: the statistics to off, and
// the username to one that is never asked for.
void installTitleScreenHandlers(GameStateDispatcher& dispatcher, StartDemoHook startDemo = {},
                                ShowStatsQuery showStats = {}, UsernameSetQuery usernameSet = {});

}  // namespace kirpich::systems
