#pragma once

// A room's six screens, as the layers they are. The watched match draws through SpectateScreen
// (spectate_screen.h beside this file).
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
//                 lobby. Once the next match has started, a copy it does not name keeps these words until its
//                 round arrives (RoomScreenState::shownMatch), as Room Updates keeps its departures
//                 (shownDepartures).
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
//   ROOM_MENU     By RoomMenuState::view. The cards: the lobby's heading and its mode and count line, two of the
//                 seats' cards from RoomMenuState::first (CardList, card_list.h beside this file), the corners
//                 around the cursor's while the blink is on, and `a profile  b back` on a member's, `start menu
//                 b back` on the host's. The card menu, the host's: the cursor's seat's card at y 32, `view
//                 profile` and - on every card but the host's own - `remove player`, the blinking cursor before the
//                 chosen row, and `b back`. The host's menu: `end game` while an Endless room can end
//                 (hostMenuOffersEnd, room_screen_state.h), then `close room`, the cursor the same, and `b
//                 back`. While the menu asks a question, the shared YesNoQuestion (`room-question`) is the content
//                 instead, under the lobby's heading: `remove <name>` / `from the room?`, `end the game?` /
//                 `<standing winner> has won`, or the lobby's `close` / `the room`.
//
// The lobby, a room's end-of-match screen, Room Updates, the tie-breaker screen, a joiner's choice screen and the
// Room menu have the back arrow (BackButton) at the top left while the mouse is here; the host's choice screen has
// none. A card is drawn in its border (BoxBorder), as on the connect screens' notices. A
// player with no username is named `player`. Everything draws through the palette `ramp`; laid out in pixels
// by layout.h beside this file.

#include <cstdint>
#include <optional>
#include <span>
#include <string_view>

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

// Whether `state` is one of the six a room's screens draw through RoomScreen: ROOM_LOBBY, ROOM_RESULT,
// ROOM_UPDATES, ROOM_TIE_BREAK, ROOM_CHOICE and ROOM_MENU.
[[nodiscard]] bool roomScreenShown(kirpich::GameState state) noexcept;

// Where a room's host can be reached, as the page above its lobby shows it: this copy's address, the port it
// listens on, and the password for a room that wants one.
struct RoomConnection {
    std::string_view                address{};
    std::uint16_t                   port = 0;
    std::optional<std::string_view> password{};
};

// The screen for `state`, from the screens' state `ui` and the room `room`. `rules` are the rules of the
// match being played (GameFlowState::twoPlayerRules); `role` is this copy's in a Host Game, whose master's
// screen shows `push start`; `other` and `otherIcon` are a Host Game's other player and the uploaded sheet of
// their icon, for its card; `roomIcons` holds each seat's uploaded icon, by seat, for the roster and a room's
// card; `blinkOn` is the shared cursor's blink, which the question's cursor, the choice screen's, the Room menu's
// corners and its menus' cursors follow; `connection` is what the page above the host's lobby shows
// (RoomScreenState::connectionShown), read only there.
[[nodiscard]] Layers RoomScreen(const kirpich::RoomScreenState& ui, const kirpich::RoomState& room,
                                kirpich::GameState state, const kirpich::GameRules& rules,
                                kirpich::SerialRole role, const std::optional<kirpich::LinkedProfile>& other,
                                const IconSheet& otherIcon, std::span<const IconSheet> roomIcons, bool blinkOn,
                                const TileAtlas& atlas, std::uint8_t ramp, const RoomConnection& connection = {});

}  // namespace kirpich::render
