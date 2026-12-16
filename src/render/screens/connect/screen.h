#pragma once

// The connect screens, as the layers they are.
//
// Two layers: the backdrop (Backdrop) and the content, which is the picture for the state the game is
// in.
//
//   CONNECT_MENU    The three headed groups of rows and the cursor (MenuRows); both `tournament` rows,
//                   `room` and `settings` dimmed.
//   CONNECT_DIRECT  The `direct` heading; the `address` label and its field on the three lines under it;
//                   the `password` label and its field on one line; the `connect` row; the cursor
//                   before the row it is on; the status line at the bottom.
//   CONNECT_SEARCH  The `search` heading and the status line under it; the found host's address, its
//                   port and its rules, `ghost` reading `on` or `off`; and, once a host that wants a
//                   password is found, the `password` rows and `connect` as on the direct screen.
//   HOST_SETUP      The `host game` heading; `mode` reading `open` or `password` with an arrow on each
//                   side it can still step to; the `password` label and field, dimmed while open;
//                   `game options`; `start hosting`; the cursor; the status line at the bottom.
//   HOST_WAITING    The `host game` heading and the status line under it; the address another copy
//                   dials and the port; and the password while the host wants one, so the host can read
//                   it to the other player.
//   GAME_OPTIONS    The `game options` heading; `ghost` reading `off` or `on` with an arrow on the side
//                   it can step to; the cursor.
//   HOST_APPROVAL   The `host game` heading; the joiner's address, or `a player` while it has none, over
//                   `wants to connect`; `a accept  b deny` at the bottom.
//   JOIN_WAITING    The heading of the screen the joiner dialed from; `awaiting approval from host` over
//                   the host's address and port, with the dots after the port.
//   JOIN_CONFIRM    The same heading; `host`, its address and port, and `connected`; `game rules:` and
//                   the rules that are on, or `none`; `a accept  b deny` at the bottom.
//
// The last three are notices (NoticeLines): centered lines with no cursor. A status line whose screen is
// waiting on the network has its dots after it (StatusLine).
//
// The field the cursor is on draws with its picked place blinking and an arrow over and under it
// (TextField, render/components/text_field.h); a place nothing is written in shows an underscore. Every
// number is decimal. Everything draws through the palette `ramp`; laid out in pixels by layout.h beside
// this file.

#include <cstdint>
#include <string_view>

#include <kirpich/game_state.h>

#include "render/screens/connect/connect_state.h"
#include "render/tile_atlas.h"
#include "render/types.h"
#include "state/game_rules.h"

namespace kirpich::render {

// Whether `state` is one of the nine connect screens, which draw through ConnectScreen.
[[nodiscard]] bool connectScreenShown(kirpich::GameState state) noexcept;

// The screen for `state` and the screens' state `ui`. `rules` are the rules of the game this copy was
// welcomed to (GameFlowState::twoPlayerRules), for the confirm screen; `ownAddress` is this machine's
// address for the waiting screen, empty when it has none; `blinkOn` is the shared cursor's blink.
[[nodiscard]] Layers ConnectScreen(const kirpich::ConnectState& ui, kirpich::GameState state,
                                   const kirpich::GameRules& rules, std::string_view ownAddress,
                                   bool blinkOn, const TileAtlas& atlas, std::uint8_t ramp);

}  // namespace kirpich::render
