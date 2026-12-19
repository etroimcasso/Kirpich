#pragma once

// A room's roster, as the lobby shows it, and the tied players' rows the tie-breaker screen shows.
//
// A row is the seat's picture (PlayerPicture, render/components/player_card.h) - the player's own icon, the
// face of the role the seat plays, or a question mark for a player with no username - then the player's name,
// `player` for one with none, and a record ending at the right. The first seat plays its next match as the
// master and has Mario's face; every other seat has Luigi's.
//
// On the lobby the record is the player's won-lost record. kRosterRows rows show at once from `scroll`, the
// first row shown; the standing winner's row, the first seat, carries an arrow pointing at it while it is
// shown. An arrow under the rows points down while seats lie below them, and one over them points up while
// seats lie above.
//
// On the tie-breaker screen the rows are the first kTieRows seats - the tied players, whom the room has moved
// to the front of the queue - and each record is the player's wins and losses in this room's series. No mark,
// no scroll. Laid out by layout.h beside this file.

#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include "render/icon_sheet.h"
#include "render/tile_atlas.h"
#include "render/types.h"
#include "state/player_profile.h"  // LinkedProfile
#include "state/room_state.h"      // RoomSeatStanding

namespace kirpich::render {

// The rows of `roster` from `scroll`, with the mark while `standing` names a seat. `sheets` holds each seat's
// uploaded icon, by seat, read only for a player who has an icon of their own; a seat past its end reads an
// empty sheet. `scroll` is held to 0-rosterScrollLimit.
[[nodiscard]] Sprites Roster(const std::vector<kirpich::LinkedProfile>& roster, std::optional<int> standing,
                             int scroll, std::span<const IconSheet> sheets, const TileAtlas& atlas,
                             std::uint8_t ramp);

// The tie-breaker's rows: the first kTieRows seats of `roster`, from kTieRowsFirstY, each ending with its series
// record from `standings` (parallel to `roster`; a seat past its end reads no wins and no losses). Fewer rows
// when fewer seats are held.
[[nodiscard]] Sprites TieBreakRows(const std::vector<kirpich::LinkedProfile>&    roster,
                                   const std::vector<kirpich::RoomSeatStanding>& standings,
                                   std::span<const IconSheet> sheets, const TileAtlas& atlas, std::uint8_t ramp);

// A seat's wins and losses in this room's series, as a row ends with them: `2-1`.
[[nodiscard]] std::string seriesRecordText(const kirpich::RoomSeatStanding& standing);

// The first row the lobby can be scrolled to with `seats` seated: no further than leaves its last rows filled.
[[nodiscard]] int rosterScrollLimit(int seats) noexcept;

}  // namespace kirpich::render
