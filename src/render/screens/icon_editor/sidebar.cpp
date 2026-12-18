#include "render/screens/icon_editor/sidebar.h"

#include <array>
#include <cstddef>
#include <string>

#include "render/components/glyphs.h"
#include "render/components/selection_corners.h"
#include "render/screens/icon_editor/layout.h"
#include "render/screens/icon_editor/tool_icon.h"
#include "render/solid_cells.h"  // kCheckerGrey, kCheckerWhite
#include "systems/palette_walk.h"  // paletteChoiceText

namespace kirpich::render {

using namespace icon_editor;

namespace {

// The four colors the canvas is shown in, darkest first.
std::array<retropp::Rgba8, 4> canvasShades(const TileAtlas& atlas) {
    const ShadeRamp& ramp = atlas.previewShades;
    return {ramp.darkest, ramp.dark, ramp.light, ramp.lightest};
}

// A rectangle of one color on an item's icon, (x, y) from the icon's top left corner.
retropp::Region Filled(const std::string& key, kirpich::SidebarItem item, int x, int y, int w, int h,
                       retropp::Rgba8 color) {
    color.a = 255;
    return retropp::Region{
        .key   = retropp::ObjectKey{key},
        .shape = retropp::ShapePoints::rectangle(
            retropp::Point{static_cast<float>(kIconX + x), static_cast<float>(iconY(item) + y)},
            static_cast<float>(w), static_cast<float>(h)),
        .effects = {retropp::ScreenSpaceEffect{.kind = retropp::ScreenSpaceEffectKind::ColorFill,
                                               .fill = color}},
    };
}

}  // namespace

Sprites Sidebar(const kirpich::IconEditorState& ui, const TileAtlas& atlas, std::uint8_t ramp) {
    Sprites out;
    for (std::size_t i = 0; i < kirpich::kSidebarItemCount; ++i) {
        const auto    item = static_cast<kirpich::SidebarItem>(i);
        const auto    tool = kirpich::toolOf(item);
        const bool    ink  = tool ? *tool == ui.tool
                             : item == kirpich::SidebarItem::PALETTE ? !ui.paletteHeld
                                                                     : ui.grid;
        const Sprites icon = ToolIcon(item, ink, kIconX, iconY(item), atlas, ramp);
        out.insert(out.end(), icon.begin(), icon.end());
    }
    const Sprites divider = Glyphs(kDividerRun, kIconX, kDividerY - kUnderlineDrop, kGlyph, atlas, ramp,
                                   GlyphUnderline{});
    out.insert(out.end(), divider.begin(), divider.end());
    const std::string stop =
        ui.paletteHeld ? std::string{kHeldWord} : kirpich::systems::paletteChoiceText(ui.preview);
    const Sprites text = Glyphs(stop, stopTextX(stop), kStopTextY, kGlyph, atlas, ramp);
    out.insert(out.end(), text.begin(), text.end());
    return out;
}

Regions PaletteDots(const TileAtlas& atlas) {
    const std::array<retropp::Rgba8, 4> shades = canvasShades(atlas);

    Regions out;
    out.reserve(shades.size());
    for (std::size_t i = 0; i < shades.size(); ++i) {
        out.push_back(Filled("icon-dot-" + std::to_string(i), kirpich::SidebarItem::PALETTE,
                             kPaletteDots[i].x, kPaletteDots[i].y, kDotSide, kDotSide, shades[i]));
    }
    return out;
}

Regions ToolPaint(const kirpich::IconEditorState& ui, const TileAtlas& atlas) {
    // Transparent is shown as the canvas shows it: grey and white, here a pixel at a time, since the parts are
    // too small for the canvas's squares.
    if (ui.shade > kirpich::kLightestShade) {
        Regions out;
        for (std::size_t i = 0; i < kPaintSpans.size(); ++i) {
            const PaintSpan& span = kPaintSpans[i];
            for (int y = span.y; y < span.y + span.h; ++y) {
                for (int x = span.x; x < span.x + span.w; ++x) {
                    out.push_back(Filled("icon-paint-" + std::to_string(i) + "-" + std::to_string(x) + "-" +
                                             std::to_string(y),
                                         span.item, x, y, 1, 1, (x + y) % 2 == 0 ? kCheckerGrey : kCheckerWhite));
                }
            }
        }
        return out;
    }
    const retropp::Rgba8 shade = canvasShades(atlas)[ui.shade];

    Regions out;
    out.reserve(kPaintSpans.size());
    for (std::size_t i = 0; i < kPaintSpans.size(); ++i) {
        const PaintSpan& span = kPaintSpans[i];
        out.push_back(Filled("icon-paint-" + std::to_string(i), span.item, span.x, span.y, span.w,
                             span.h, shade));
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
