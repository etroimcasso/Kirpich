#pragma once

// A room's lines, as every screen that shows a room writes them: the search screen's found room, the joiner's
// confirm screen and the room's lobby.
//
//   roomCountLine  how many are seated against the most the room holds: `3 of 8`
//   roomKindWord   the room's mode as a word: `series`, `knockout` or `endless`
//   roomRulesLine  the rules a room's matches are played by: the ghost piece, `ghost on` or `ghost off`
//
// A room has no wins rule on any screen: its mode decides how long it runs, and every match in it ends at the
// first round won.

#include <string>
#include <string_view>

#include "state/game_rules.h"
#include "state/room_state.h"  // RoomKind

namespace kirpich::render::connect {

[[nodiscard]] std::string      roomCountLine(int count, int maxPlayers);
[[nodiscard]] std::string_view roomKindWord(kirpich::RoomKind kind) noexcept;
[[nodiscard]] std::string      roomRulesLine(const kirpich::GameRules& rules);

}  // namespace kirpich::render::connect
