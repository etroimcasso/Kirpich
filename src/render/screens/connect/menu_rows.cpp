#include "render/screens/connect/menu_rows.h"

#include <array>
#include <string_view>

#include "render/components/glyphs.h"
#include "render/screens/connect/connect.h"  // connectMenuRowSelectable
#include "render/screens/connect/layout.h"

namespace kirpich::render {

using namespace connect;

namespace {

using kirpich::ConnectMenuRow;

struct RowWord {
    ConnectMenuRow   row;
    std::string_view word;
};

constexpr std::array kRowWords{
    RowWord{ConnectMenuRow::DIRECT, kDirectWord},
    RowWord{ConnectMenuRow::SEARCH, kSearchWord},
    RowWord{ConnectMenuRow::JOIN_TOURNAMENT, kTournamentWord},
    RowWord{ConnectMenuRow::HOST_GAME, kGameWord},
    RowWord{ConnectMenuRow::HOST_ROOM, kRoomWord},
    RowWord{ConnectMenuRow::HOST_TOURNAMENT, kTournamentWord},
    RowWord{ConnectMenuRow::PROFILE, kProfileWord},
    RowWord{ConnectMenuRow::SETTINGS, kSettingsWord},
};

static_assert(kRowWords.size() == static_cast<std::size_t>(ConnectMenuRow::SETTINGS) + 1,
              "a word for every row");

}  // namespace

Sprites MenuRows(ConnectMenuRow row, bool blinkOn, const TileAtlas& atlas, std::uint8_t ramp) {
    Sprites    out;
    const auto add = [&out](const Sprites& part) { out.insert(out.end(), part.begin(), part.end()); };

    add(Glyphs(kConnectHeading, kHeadingX, kConnectHeadingY, kGlyph, atlas, ramp));
    add(Glyphs(kHostHeading, kHeadingX, kHostHeadingY, kGlyph, atlas, ramp));
    add(Glyphs(kUserHeading, kHeadingX, kUserHeadingY, kGlyph, atlas, ramp));
    for (const RowWord& entry : kRowWords) {
        const int y = menuRowY(entry.row);
        add(kirpich::systems::connectMenuRowSelectable(entry.row)
                ? Glyphs(entry.word, kMenuRowX, y, kGlyph, atlas, ramp)
                : DimGlyphs(entry.word, kMenuRowX, y, kGlyph, atlas, ramp));
    }
    if (blinkOn) {
        add(Glyphs(kCursor, kMenuCursorX, menuRowY(row), kGlyph, atlas, ramp));
    }
    return out;
}

}  // namespace kirpich::render
