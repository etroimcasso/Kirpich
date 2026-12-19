#pragma once

// Watching a room's match: the screen its master sends, and what a watcher keeps of it.
//
// A seated player who is not playing the match being played watches it (RoomState::watching). What they see is
// the master's own screen with the challenger's field beside it, as the master sees the round. The master's
// copy sends its whole screen - the displayed map's visible window, the forty objects, the tile set, whether
// the round's own screen is up, and the countdown's number - as a ScreenFrame (state/link_state.h) on every
// tick of the match it changes; the room's host sends the newest screen and the challenger's newest field to
// every watcher, each when it changes (systems/link_transport.h, LinkMessage::SCREEN and FIELD). A watcher keeps
// the newest of each in RoomState::watched.
//
// Nothing here touches the link or draws: the transport carries the frames, and a watcher's screen draws what
// is kept.

#include "state/link_state.h"
#include "state/room_state.h"
#include "systems/game_context.h"

namespace kirpich::systems {

// Whether this copy's screen crosses this tick: it is in a room, plays a two-player match as its master, and
// the match is the screen that is up (twoPlayerMatchOnScreen, systems/picture.h). Under the settings screen
// over a pause nothing crosses, and the watchers keep the last screen they were sent.
[[nodiscard]] bool screenCrossesThisTick(const GameContext& game) noexcept;

// This copy's screen as it goes out: the displayed map's top-left kScreenCols by kScreenRows cells, row by row;
// every entry of the object buffer's place, tile, horizontal and vertical flip and palette; DisplayState::sheet;
// twoPlayerRoundOnScreen; and the countdown's number (GetReadyState::count) while this copy is on GET_READY,
// kNoCountdown otherwise.
[[nodiscard]] ScreenFrame screenFrame(const GameContext& game);

// A screen of the watched match has arrived: it replaces the one RoomState::watched holds.
void onScreenArrived(GameContext& game, const ScreenFrame& frame);

// The challenger's field of the watched match has arrived: it replaces the one RoomState::watched holds.
void onWatchedFieldArrived(GameContext& game, const FieldFrame& frame);

// This copy starts or stops watching: RoomState::watching takes `watching`, and RoomState::watched returns to
// its defaults, so nothing of one match is drawn in the next.
void setWatching(RoomState& room, bool watching);

}  // namespace kirpich::systems
