#include "render/screens/link_notice/warning_icon.h"

#include <array>
#include <string>
#include <string_view>

#include "render/glyph_extras.h"  // the icon's four cells
#include "render/screens/link_notice/layout.h"

namespace kirpich::render {

namespace {

// One quarter of the icon: its cell in the extras sheet, its key, and where it sits from the corner.
struct Quarter {
    std::uint16_t    cell;
    std::string_view key;
    int              dx;
    int              dy;
};

constexpr std::array kQuarters{
    Quarter{kWarningTopLeftCell, "link-warn-tl", 0, 0},
    Quarter{kWarningTopRightCell, "link-warn-tr", kGlyphExtraSide, 0},
    Quarter{kWarningBottomLeftCell, "link-warn-bl", 0, kGlyphExtraSide},
    Quarter{kWarningBottomRightCell, "link-warn-br", kGlyphExtraSide, kGlyphExtraSide},
};

}  // namespace

Sprites WarningIcon(int x, int y, const TileAtlas& atlas, std::uint8_t ramp) {
    const retropp::PaletteId palette = palettesFor(atlas, ramp).fontSprite;

    Sprites out;
    out.reserve(kQuarters.size());
    for (const Quarter& quarter : kQuarters) {
        out.push_back(retropp::Sprite{
            .key     = retropp::ObjectKey{std::string{quarter.key}},
            .x       = x + quarter.dx,
            .y       = y + quarter.dy,
            .z       = kLinkNoticeIconSpriteZ,
            .atlas   = atlas.glyphExtras,
            .tile    = quarter.cell,
            .palette = palette,
        });
    }
    return out;
}

}  // namespace kirpich::render
