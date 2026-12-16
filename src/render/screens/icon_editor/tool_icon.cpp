#include "render/screens/icon_editor/tool_icon.h"

#include <array>
#include <string>

#include "render/glyph_extras.h"  // the pictures' cells

namespace kirpich::render {

namespace {

// Each item's first cell, in SidebarItem's order.
constexpr std::array kFirstCells{kPencilFirstCell, kDropperFirstCell, kFillFirstCell, kPaletteFirstCell,
                                 kGridFirstCell};

static_assert(kFirstCells.size() == kirpich::kSidebarItemCount, "a picture for each item");

}  // namespace

Sprites ToolIcon(kirpich::SidebarItem item, bool ink, int x, int y, const TileAtlas& atlas,
                 std::uint8_t ramp) {
    const auto          index   = static_cast<std::size_t>(item);
    const RampPalettes& set     = palettesFor(atlas, ramp);
    const std::string   keyStem = "icon-tool-" + std::to_string(index) + "-";

    Sprites out;
    out.reserve(4);
    for (int quarter = 0; quarter < 4; ++quarter) {
        out.push_back(retropp::Sprite{
            .key     = retropp::ObjectKey{keyStem + std::to_string(quarter)},
            .x       = x + quarter % 2 * kGlyphExtraSide,
            .y       = y + quarter / 2 * kGlyphExtraSide,
            .atlas   = atlas.glyphExtras,
            .tile    = static_cast<std::uint16_t>(kFirstCells[index] + quarter),
            .palette = ink ? set.fontSprite : set.fontSpriteDim,
        });
    }
    return out;
}

}  // namespace kirpich::render
