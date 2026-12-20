#pragma once

// Watching a room's match: the screens its players send, and what a watcher keeps of them.
//
// A seated player who is not playing the match being played watches it (RoomState::watching). What they see is
// the round - the master's own screen with the challenger's field beside it, as the master sees it - and, at the
// match's end, the winner's victory screen; never the music or height screens, and never the loser's defeat
// screen. The master's copy sends its whole screen - the displayed map's visible window, the forty objects, the
// tile set, whether the round's own screen is up, and the countdown's number - as a ScreenFrame
// (state/link_state.h) on every tick of the round it changes, and the winner's copy sends its victory screen the
// same way, with what a watcher needs to draw that copy's names and icons over it. The room's host sends the
// newest screen and the challenger's newest field to every watcher, each when it changes
// (systems/link_transport.h, LinkMessage::SCREEN and FIELD). A watcher keeps the newest of each in
// RoomState::watched.
//
// Nothing here touches the link or draws: the transport carries the frames, and a watcher's screen
// (render/screens/room/spectate_screen.h) draws what is kept.

#include "state/link_state.h"
#include "state/room_state.h"
#include "systems/game_context.h"

namespace kirpich::systems {

// Whether this copy's victory screen is up at the end of a match it won: a two-player result screen on a copy
// whose round ended in its win, and a win that counts (MultiplayerState::winDoesNotCount clear).
[[nodiscard]] bool celebrationShown(const GameContext& game) noexcept;

// Whether this copy's screen crosses this tick: it is in a room and plays a two-player match, the match is the
// screen that is up (twoPlayerMatchOnScreen, systems/picture.h), and either this copy is the match's master and
// its round's own screen is up (twoPlayerRoundOnScreen), or its victory screen is (celebrationShown). Under the
// settings screen over a pause nothing crosses, and the watchers keep the last screen they were sent.
[[nodiscard]] bool screenCrossesThisTick(const GameContext& game) noexcept;

// This copy's screen as it goes out: the displayed map's top-left kScreenCols by kScreenRows cells, row by row;
// every entry of the object buffer's place, tile, horizontal and vertical flip and palette; DisplayState::sheet;
// twoPlayerRoundOnScreen; the countdown's number (GetReadyState::count) while this copy is on GET_READY,
// kNoCountdown otherwise; celebrationShown; MultiplayerState::role, ourWins and theirWins; and the sprite in the
// big winner's slot (kBigWinnerSlot, systems/two_player_victory.h).
[[nodiscard]] ScreenFrame screenFrame(const GameContext& game);

// A screen of the watched match has arrived: it replaces the one RoomState::watched holds, except that a round's
// screen never replaces the winner's victory screen, which stands until the match ends.
void onScreenArrived(GameContext& game, const ScreenFrame& frame);

// Whether there is a match to show this watcher: it watches (RoomState::watching), and the screen it holds is the
// master's round or the winner's victory screen. Until then a watcher stays on the room's screen it is on.
[[nodiscard]] bool watchedMatchShown(const RoomState& room) noexcept;

// The challenger's field of the watched match has arrived: it replaces the one RoomState::watched holds.
void onWatchedFieldArrived(GameContext& game, const FieldFrame& frame);

// This copy starts or stops watching: RoomState::watching takes `watching`, and RoomState::watched returns to
// its defaults, so nothing of one match is drawn in the next.
void setWatching(RoomState& room, bool watching);

// A watcher with the settings screen open, or any screen it opens, when the host starts a match it plays: the
// settings close (closeSettings, systems/settings_screen.h), so the dispatch finds the watched match, whose
// screen takes the match up. Does nothing otherwise - a match that only ends waits under the settings until
// they close. The host program calls it once a tick, after the link has delivered and before the dispatch.
void leaveSettingsForMatch(GameContext& game);

}  // namespace kirpich::systems
