#pragma once

// A room's five screens, as the layers they are.
//
// Two layers: the backdrop (Backdrop) and the content, which is the picture for the state the game is in.
//
//   ROOM_LOBBY    The `hosting room` heading on the host's, `room` on a joiner's; the room's mode and count
//                 against its maximum, `endless  3 of 8`, and under it the rules its matches are played by,
//                 `ghost on`; the roster (Roster, roster.h beside this file); `start begin  b close` on the
//                 host's, `b close` alone while a match is being played, and `b leave` on a joiner's. While
//                 the lobby asks whether to leave, the shared YesNoQuestion (`room-question`) is the content
//                 instead, under the lobby's heading: `close` / `the room` on the host's, `leave` / `the room`
//                 on a joiner's.
//   ROOM_RESULT   In a room: the winner's `you won!` and the loser's `you lost!`, or for a seated player who
//                 watched, `<winner> has defeated <loser>!` - `<winner> has won!` when the loser has left the
//                 room. The loser's `you will return to the back of the queue`, or in a Knockout `you have been
//                 eliminated`; the winner's `the next challenger`, or the watcher's `next challenger`, over the
//                 next challenger's card, both once the host has said who that is, and neither while nobody is
//                 waiting. `start next match` on the host's while a match can start and the room is playing -
//                 never once the match has brought it to its tie-breaker or its end. The back arrow, as on the
//                 lobby.
//                 In a Host Game: `you won!` or `you lost!`, `the next challenger` over the other player's
//                 card, and `push start` on the master's.
//   ROOM_UPDATES  The `room updates` heading; a passage per player who has left since the last match ended,
//                 `<name> has left the room`, a blank line between two, as many as fit above the presses.
//   ROOM_TIE_BREAK  The lobby's heading; `the series is tied!`; `tie breaker` over the two tied players' rows
//                 (TieBreakRows, roster.h), each ending with the player's series wins and losses, `2-1`; `start
//                 begin` on the host's, nothing on a joiner's. While it asks whether to leave, the lobby's
//                 question is the content instead.
//   ROOM_CHOICE   The lobby's heading; `<winner> wins the series!`, in a Knockout `<winner> is the last one
//                 standing!`, in an Endless room the host ended `<winner> has won!`, nothing while no seated
//                 player won it; on the host's `play again` and `close
//                 room` with the blinking cursor before the chosen one, and on a joiner's `waiting for the
//                 host`. While a joiner's asks whether to leave, the lobby's question is the content instead.
//
// The lobby, a room's end-of-match screen, Room Updates, the tie-breaker screen and a joiner's choice screen
// have the back arrow (BackButton) at the top left while the mouse is here; the host's choice screen has none. A card is drawn in its border (BoxBorder), as on the connect screens' notices. A
// player with no username is named `player`. Everything draws through the palette `ramp`; laid out in pixels
// by layout.h beside this file.

#include <cstdint>
#include <optional>
#include <span>

#include <kirpich/game_state.h>
#include <kirpich/serial_role.h>

#include "render/icon_sheet.h"
#include "render/screens/room/room_screen_state.h"
#include "render/tile_atlas.h"
#include "render/types.h"
#include "state/game_rules.h"
#include "state/player_profile.h"  // LinkedProfile
#include "state/room_state.h"

namespace kirpich::render {

// Whether `state` is one of the five a room's screens draw through RoomScreen: ROOM_LOBBY, ROOM_RESULT,
// ROOM_UPDATES, ROOM_TIE_BREAK and ROOM_CHOICE.
[[nodiscard]] bool roomScreenShown(kirpich::GameState state) noexcept;

// The screen for `state`, from the screens' state `ui` and the room `room`. `rules` are the rules of the
// match being played (GameFlowState::twoPlayerRules); `role` is this copy's in a Host Game, whose master's
// screen shows `push start`; `other` and `otherIcon` are a Host Game's other player and the uploaded sheet of
// their icon, for its card; `roomIcons` holds each seat's uploaded icon, by seat, for the roster and a room's
// card; `blinkOn` is the shared cursor's blink, which the question's cursor and the choice screen's follow.
[[nodiscard]] Layers RoomScreen(const kirpich::RoomScreenState& ui, const kirpich::RoomState& room,
                                kirpich::GameState state, const kirpich::GameRules& rules,
                                kirpich::SerialRole role, const std::optional<kirpich::LinkedProfile>& other,
                                const IconSheet& otherIcon, std::span<const IconSheet> roomIcons, bool blinkOn,
                                const TileAtlas& atlas, std::uint8_t ramp);

}  // namespace kirpich::render
