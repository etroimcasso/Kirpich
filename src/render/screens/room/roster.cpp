#include "render/screens/room/roster.h"

#include <algorithm>
#include <string>
#include <string_view>

#include <kirpich/serial_role.h>

#include "render/components/arrow.h"
#include "render/components/glyphs.h"
#include "render/components/player_card.h"  // PlayerPicture, wonLostText
#include "render/screens/room/layout.h"

namespace kirpich::render {

using namespace room;

namespace {

void append(Sprites& out, const Sprites& part) { out.insert(out.end(), part.begin(), part.end()); }

const IconSheet& sheetFor(std::span<const IconSheet> sheets, int seat) {
    static const IconSheet kNone{};
    return seat < static_cast<int>(sheets.size()) ? sheets[static_cast<std::size_t>(seat)] : kNone;
}

// One row: the seat's picture, the name, and `record` ending at the right, keyed from `stem`.
void appendRow(Sprites& out, const std::string& stem, const kirpich::LinkedProfile& profile, int seat, int y,
               std::string_view record, std::span<const IconSheet> sheets, const TileAtlas& atlas,
               std::uint8_t ramp) {
    const kirpich::SerialRole role = seat == 0 ? kirpich::SerialRole::MASTER : kirpich::SerialRole::SLAVE;
    const std::string_view    name = profile.name ? kirpich::usernameText(*profile.name) : kirpich::kUnnamedPlayer;
    append(out, PlayerPicture(stem, profile, role, sheetFor(sheets, seat), kRosterIconX, y, atlas, ramp));
    append(out, Glyphs(name, kRosterNameX, y, kGlyph, atlas, ramp));
    append(out, Glyphs(record, kRosterValueEndX - static_cast<int>(record.size()) * kGlyph, y, kGlyph, atlas, ramp));
}

}  // namespace

int rosterScrollLimit(int seats) noexcept { return std::max(0, seats - kRosterRows); }

std::string seriesRecordText(const kirpich::RoomSeatStanding& standing) {
    return wonLostText(standing.seriesWins, standing.seriesLosses);
}

Sprites Roster(const std::vector<kirpich::LinkedProfile>& roster, std::optional<int> standing, int scroll,
               std::span<const IconSheet> sheets, const TileAtlas& atlas, std::uint8_t ramp) {
    const int seats = static_cast<int>(roster.size());
    scroll          = std::clamp(scroll, 0, rosterScrollLimit(seats));

    Sprites out;
    for (int row = 0; row < kRosterRows && scroll + row < seats; ++row) {
        const int                     seat    = scroll + row;
        const kirpich::LinkedProfile& profile = roster[static_cast<std::size_t>(seat)];
        const int                     y       = rosterRowY(row);
        appendRow(out, "room-roster-" + std::to_string(row), profile, seat, y,
                  wonLostText(profile.figures.matchesWon, profile.figures.matchesLost), sheets, atlas, ramp);
        if (standing && *standing == seat) {
            append(out, Arrow("room-standing", kStandingMarkX, y + kStandingMarkDrop, ArrowDirection::RIGHT,
                              kRoomArrowZ, atlas, ramp));
        }
    }
    if (scroll > 0) {
        append(out, Arrow("room-scroll-up", kScrollArrowX, kScrollUpArrowY, ArrowDirection::UP, kRoomArrowZ, atlas,
                          ramp));
    }
    if (scroll + kRosterRows < seats) {
        append(out, Arrow("room-scroll-down", kScrollArrowX, kScrollDownArrowY, ArrowDirection::DOWN, kRoomArrowZ,
                          atlas, ramp));
    }
    return out;
}

Sprites TieBreakRows(const std::vector<kirpich::LinkedProfile>&    roster,
                     const std::vector<kirpich::RoomSeatStanding>& standings, std::span<const IconSheet> sheets,
                     const TileAtlas& atlas, std::uint8_t ramp) {
    Sprites out;
    for (int seat = 0; seat < kTieRows && seat < static_cast<int>(roster.size()); ++seat) {
        const auto                       index    = static_cast<std::size_t>(seat);
        const kirpich::RoomSeatStanding standing = index < standings.size() ? standings[index]
                                                                            : kirpich::RoomSeatStanding{};
        appendRow(out, "room-tie-" + std::to_string(seat), roster[index], seat,
                  kTieRowsFirstY + seat * kRosterPitch, seriesRecordText(standing), sheets, atlas, ramp);
    }
    return out;
}

}  // namespace kirpich::render
