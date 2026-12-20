#pragma once

// The Room menu's cards: the room's seats, two at a time, in queue order.
//
// Each card is a seat's player card (PlayerCard, render/components/player_card.h) in its box (BoxBorder): their
// picture, their name, their all-time score and their won-lost record. The first seat plays its next match as the
// master and has Mario's face for an undrawn icon; every other seat has Luigi's, as the lobby's roster does. The
// standing winner's card carries an arrow pointing at it; the cursor is the icon library's corners
// (SelectionCorners) around the cursor's card, drawn while the shared blink is on. An arrow over the cards points up
// while seats lie above them, and one under them points down while seats lie below. Laid out by layout.h beside this
// file.

#include <cstdint>
#include <span>

#include "render/icon_sheet.h"
#include "render/tile_atlas.h"
#include "render/types.h"
#include "state/room_state.h"

namespace kirpich::render {

// The cards' sprites, and the boxes and the cursor's corners as regions.
struct CardListPicture {
    Sprites sprites;
    Regions regions;
};

// The cards of `room`'s roster from seat `first`, kMenuCards of them or as many as are seated past it, with the
// cursor on seat `cursor` and the mark on the room's standing winner (RoomState::standing). `sheets` holds each
// seat's uploaded icon, by seat, read only for a player who has an icon of their own; a seat past its end reads an
// empty sheet. Sprites are keyed `room-menu-card-<seat>`; the boxes `room-menu-card-<seat>-box`.
[[nodiscard]] CardListPicture CardList(const kirpich::RoomState& room, int first, int cursor,
                                       std::span<const IconSheet> sheets, bool blinkOn, const TileAtlas& atlas,
                                       std::uint8_t ramp);

}  // namespace kirpich::render
