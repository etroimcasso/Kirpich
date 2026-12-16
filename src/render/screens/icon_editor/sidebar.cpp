#include "render/screens/icon_editor/sidebar.h"

#include <array>
#include <cstddef>
#include <string>

#include "render/components/glyphs.h"
#include "render/components/selection_corners.h"
#include "render/screens/icon_editor/layout.h"
#include "render/screens/icon_editor/tool_icon.h"
#include "systems/palette_walk.h"  // paletteChoiceText

namespace kirpich::render {

using namespace icon_editor;

Sprites Sidebar(const kirpich::IconEditorState& ui, const TileAtlas& atlas, std::uint8_t ramp) {
    Sprites out;
    for (std::size_t i = 0; i < kirpich::kSidebarItemCount; ++i) {
        const auto    item = static_cast<kirpich::SidebarItem>(i);
        const auto    tool = kirpich::toolOf(item);
        const Sprites icon = ToolIcon(item, !tool || *tool == ui.tool, kIconX, iconY(item), atlas, ramp);
        out.insert(out.end(), icon.begin(), icon.end());
    }
    const std::string stop = kirpich::systems::paletteChoiceText(ui.preview);
    const Sprites     text = Glyphs(stop, stopTextX(stop), kStopTextY, kGlyph, atlas, ramp);
    out.insert(out.end(), text.begin(), text.end());
    return out;
}

Regions PaletteDots(const TileAtlas& atlas) {
    const ShadeRamp&                    ramp = atlas.previewShades;
    const std::array<retropp::Rgba8, 4> shades{ramp.darkest, ramp.dark, ramp.light, ramp.lightest};

    Regions out;
    out.reserve(shades.size());
    for (std::size_t i = 0; i < shades.size(); ++i) {
        const retropp::Point corner{static_cast<float>(kIconX + kPaletteDots[i].x),
                                    static_cast<float>(iconY(kirpich::SidebarItem::PALETTE) +
                                                       kPaletteDots[i].y)};
        retropp::Rgba8 fill = shades[i];
        fill.a              = 255;
        out.push_back(retropp::Region{
            .key     = retropp::ObjectKey{"icon-dot-" + std::to_string(i)},
            .shape   = retropp::ShapePoints::rectangle(corner, static_cast<float>(kDotSide),
                                                       static_cast<float>(kDotSide)),
            .effects = {retropp::ScreenSpaceEffect{
                .kind = retropp::ScreenSpaceEffectKind::ColorFill, .fill = fill}},
        });
    }
    return out;
}

Regions SidebarMarker(const kirpich::IconEditorState& ui, bool blinkOn, const TileAtlas& atlas,
                      std::uint8_t ramp) {
    if (ui.focus != kirpich::IconEditorFocus::SIDEBAR || !blinkOn) {
        return {};
    }
    constexpr int kSide = kIconSide + 2 * kMarkerMargin;
    return SelectionCorners("icon-marker", static_cast<float>(kIconX - kMarkerMargin),
                            static_cast<float>(iconY(ui.item) - kMarkerMargin), static_cast<float>(kSide),
                            static_cast<float>(kSide), shadesOf(atlas, ramp)[0]);
}

}  // namespace kirpich::render
