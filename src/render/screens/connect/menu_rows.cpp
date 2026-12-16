#include "render/screens/connect/menu_rows.h"

#include "render/components/glyphs.h"
#include "render/screens/connect/layout.h"

namespace kirpich::render {

using namespace connect;

Sprites MenuRows(kirpich::ConnectMenuRow row, bool blinkOn, const TileAtlas& atlas,
                 std::uint8_t ramp) {
    using kirpich::ConnectMenuRow;
    Sprites    out;
    const auto add = [&out](const Sprites& part) { out.insert(out.end(), part.begin(), part.end()); };

    add(Glyphs(kConnectHeading, kHeadingX, kConnectHeadingY, kGlyph, atlas, ramp));
    add(Glyphs(kDirectWord, kMenuRowX, menuRowY(ConnectMenuRow::DIRECT), kGlyph, atlas, ramp));
    add(Glyphs(kSearchWord, kMenuRowX, menuRowY(ConnectMenuRow::SEARCH), kGlyph, atlas, ramp));
    add(Glyphs(kHostHeading, kHeadingX, kHostHeadingY, kGlyph, atlas, ramp));
    add(Glyphs(kGameWord, kMenuRowX, menuRowY(ConnectMenuRow::HOST_GAME), kGlyph, atlas, ramp));
    add(DimGlyphs(kRoomWord, kMenuRowX, menuRowY(ConnectMenuRow::HOST_ROOM), kGlyph, atlas, ramp));
    if (blinkOn) {
        add(Glyphs(kCursor, kMenuCursorX, menuRowY(row), kGlyph, atlas, ramp));
    }
    return out;
}

}  // namespace kirpich::render
