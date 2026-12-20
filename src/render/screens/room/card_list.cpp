#include "render/screens/room/card_list.h"

#include <cstddef>
#include <string>

#include <kirpich/serial_role.h>

#include "render/components/arrow.h"
#include "render/components/box_border.h"
#include "render/components/player_card.h"
#include "render/components/selection_corners.h"
#include "render/screens/room/layout.h"

namespace kirpich::render {

using namespace room;

namespace {

const IconSheet& sheetFor(std::span<const IconSheet> sheets, int seat) {
    static const IconSheet kNone{};
    return seat >= 0 && seat < static_cast<int>(sheets.size()) ? sheets[static_cast<std::size_t>(seat)] : kNone;
}

void append(Sprites& out, const Sprites& part) { out.insert(out.end(), part.begin(), part.end()); }
void append(Regions& out, const Regions& part) { out.insert(out.end(), part.begin(), part.end()); }

}  // namespace

CardListPicture CardList(const kirpich::RoomState& room, int first, int cursor, std::span<const IconSheet> sheets,
                         bool blinkOn, const TileAtlas& atlas, std::uint8_t ramp) {
    const int       seats = static_cast<int>(room.roster.size());
    CardListPicture out;
    for (int shown = 0; shown < kMenuCards && first + shown < seats; ++shown) {
        const int                 seat = first + shown;
        const int                 top  = menuCardY(shown);
        const std::string         stem = "room-menu-card-" + std::to_string(seat);
        const kirpich::SerialRole role = seat == 0 ? kirpich::SerialRole::MASTER : kirpich::SerialRole::SLAVE;
        append(out.sprites, PlayerCard(stem, room.roster[static_cast<std::size_t>(seat)], role,
                                       sheetFor(sheets, seat), menuCardLayout(top), atlas, ramp));
        append(out.regions, BoxBorder(stem + "-box", kCardX, static_cast<float>(top), kCardWidth, kCardHeight,
                                      kCardBorder, shadesOf(atlas, ramp)[0]));
        if (room.standing && *room.standing == seat) {
            append(out.sprites, Arrow("room-menu-standing", kStandingMarkX, top + kMenuMarkDrop,
                                      ArrowDirection::RIGHT, kRoomArrowZ, atlas, ramp));
        }
        if (seat == cursor && blinkOn) {
            append(out.regions,
                   SelectionCorners("room-menu-cursor", static_cast<float>(kCardX - kMenuSelectMargin),
                                    static_cast<float>(top - kMenuSelectMargin),
                                    static_cast<float>(kCardWidth + 2 * kMenuSelectMargin),
                                    static_cast<float>(kCardHeight + 2 * kMenuSelectMargin),
                                    shadesOf(atlas, ramp)[0]));
        }
    }
    if (first > 0) {
        append(out.sprites,
               Arrow("room-menu-up", kScrollArrowX, kMenuUpArrowY, ArrowDirection::UP, kRoomArrowZ, atlas, ramp));
    }
    if (first + kMenuCards < seats) {
        append(out.sprites, Arrow("room-menu-down", kScrollArrowX, kMenuDownArrowY, ArrowDirection::DOWN,
                                  kRoomArrowZ, atlas, ramp));
    }
    return out;
}

}  // namespace kirpich::render
