#pragma once

// The connect screens, as the layers they are.
//
// Two layers: the backdrop (Backdrop) and the content, which is the picture for the state the game is
// in.
//
//   CONNECT_MENU    The three headed groups of rows and the cursor (MenuRows); both `tournament` rows
//                   dimmed.
//   CONNECT_DIRECT  The `direct` heading; the `address` label and its field on the three lines under it;
//                   the `password` label and its field on one line; the `connect` row; the cursor
//                   before the row it is on; the status line at the bottom.
//   CONNECT_SEARCH  The `search` heading and the status line under it; the found host's address, its
//                   port, its rules, `ghost` reading `on` or `off`, and for a game `wins` and its number, or
//                   for a room `room` and its count against its maximum, `room 3 of 8`, on the same line;
//                   and, once a host that wants a password is found, the `password` rows and `connect` as
//                   on the direct screen.
//   HOST_SETUP      The `host game` heading; `mode` reading `open` or `password` with an arrow on the
//                   side it can still step to; the `password` label and field, dimmed while open; `port`
//                   and its number entry; `set game rules` on the last line; the cursor.
//   HOST_ROOM_SETUP The `host room` heading; Host Game's rows a line apart, `max players` and its number
//                   entry after the port; `set game rules` on the same last line; the cursor.
//   HOST_WAITING    The `host game` heading and the status line under it; the address another copy
//                   dials and the port; and the password while the host wants one, so the host can read
//                   it to the other player.
//   GAME_RULES      The `game rules` heading; `ghost` reading `off` or `on` with an arrow on the side
//                   it can step to; under it `wins` and its number entry from Host Game, or `mode`
//                   reading `endless` from Host Room; `start hosting` on the setup screens' last line;
//                   the cursor; the status line at the bottom.
//   HOST_APPROVAL   The `host game` heading; the joiner's username, or `a player` for one with none, with
//                   its address in parentheses when that is known, over `wants to join`; the joiner's
//                   card; `a accept  b deny` at the bottom.
//   JOIN_WAITING    The heading of the screen the joiner dialed from; `awaiting approval from host` over
//                   the host's address and port, with the dots after the port; the host's card.
//   JOIN_CONFIRM    The same heading; `host`, its address and port, and `connected`; `game rules:`, and
//                   on the line under it the ghost piece while it is on and the wins, `ghost | wins 4`; the
//                   host's card; `a accept  b deny` at the bottom. From a room the rules line is the ghost
//                   piece alone, `ghost on` or `ghost off` (roomRulesLine, room_lines.h beside this file),
//                   and under it the room's mode and count, `endless 3 of 8`; `connected` is left out when
//                   those lines would reach the card.
//
// Every one of them has the back arrow (BackButton) at the top left while the mouse is here, but for
// JOIN_CONFIRM once this copy has accepted the game, when there is no going back.
//
// The last three are notices: centered lines with no cursor (NoticeLines), and under them the other
// player's card (PlayerCard) in its border (BoxBorder), which is not drawn until their profile has arrived.
// For a named player with no icon of their own the joiner's card shows Luigi's face and the host's
// Mario's: the roles they take. A status line whose screen is waiting on the network has its dots after it
// (StatusLine).
//
// An entered field draws with its picked place blinking and an arrow over and under it (TextField,
// render/components/text_field.h); a place nothing is written in shows an underscore. A number - the port,
// max players, the wins - draws every place, zeros before it, and entered, its digits selected and its arrows
// where they act (NumberEntry, render/components/number_entry.h). Every number is decimal. Everything draws
// through the palette `ramp`; laid out in pixels by layout.h beside this file.

#include <cstdint>
#include <optional>
#include <string_view>

#include <kirpich/game_state.h>

#include "render/icon_sheet.h"
#include "render/screens/connect/connect_state.h"
#include "render/tile_atlas.h"
#include "render/types.h"
#include "state/game_rules.h"
#include "state/player_profile.h"  // LinkedProfile
#include "state/room_state.h"

namespace kirpich::render {

// Whether `state` is one of the ten connect screens, which draw through ConnectScreen.
[[nodiscard]] bool connectScreenShown(kirpich::GameState state) noexcept;

// The screen for `state` and the screens' state `ui`. `rules` are the rules of the game this copy was
// welcomed to (GameFlowState::twoPlayerRules), for the confirm screen; `ownAddress` is this machine's
// address for the waiting screen, empty when it has none; `other` is the other player's profile
// (LinkState::opponentProfile) and `otherIcon` the uploaded sheet of their icon, for the notices' card;
// `blinkOn` is the shared cursor's blink; and `room` is the room this copy was welcomed to (RoomState), whose
// mode and count the confirm screen shows while it is one.
[[nodiscard]] Layers ConnectScreen(const kirpich::ConnectState& ui, kirpich::GameState state,
                                   const kirpich::GameRules& rules, std::string_view ownAddress,
                                   const std::optional<kirpich::LinkedProfile>& other,
                                   const IconSheet& otherIcon, bool blinkOn, const TileAtlas& atlas,
                                   std::uint8_t ramp, const kirpich::RoomState& room = kirpich::RoomState{});

}  // namespace kirpich::render
