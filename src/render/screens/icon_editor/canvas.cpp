#include "render/screens/icon_editor/canvas.h"

#include <array>
#include <string>
#include <string_view>
#include <utility>

#include "render/components/glyphs.h"  // PaletteColor, paletteFrom
#include "render/components/tile_layer.h"
#include "render/glyph_extras.h"       // kGridTileCell
#include "render/screens/icon_editor/layout.h"
#include "render/solid_cells.h"        // kCheckerFirstShade

namespace kirpich::render {

using namespace icon_editor;

namespace {

// The far end of the palette from `shade`: the lightest for the two dark shades, the darkest for the two light
// and for a transparent pixel, which the canvas shows in grey and white.
constexpr std::uint8_t farShade(std::uint8_t shade) noexcept {
    return shade < 2 ? kirpich::kLightestShade : std::uint8_t{0};
}

// The color the cursor's outer ring is drawn in: the shade it carries, and for transparent the checkered cell's
// grey (render/solid_cells.h), so the ring reads as the canvas's transparent pixels do.
retropp::Rgba8 ringColor(std::uint8_t shade, const ShadeRamp& ramp) noexcept {
    switch (shade) {
        case 0: return ramp.darkest;
        case 1: return ramp.dark;
        case 2: return ramp.light;
        case kirpich::kLightestShade: return ramp.lightest;
        default: return kCheckerGrey;
    }
}

retropp::Region Bar(const std::string& key, int x, int y, int w, int h, retropp::Rgba8 color) {
    color.a = 255;
    return retropp::Region{
        .key   = retropp::ObjectKey{key},
        .shape = retropp::ShapePoints::rectangle(
            retropp::Point{static_cast<float>(x), static_cast<float>(y)}, static_cast<float>(w),
            static_cast<float>(h)),
        .effects = {retropp::ScreenSpaceEffect{.kind = retropp::ScreenSpaceEffectKind::ColorFill,
                                               .fill = color}},
    };
}

// A square ring a pixel thick, its outside corner at (x, y): the top and bottom run its whole width and the
// sides stand between them.
void addRing(Regions& out, const std::string& key, int x, int y, int side, retropp::Rgba8 color) {
    out.push_back(Bar(key + "-t", x, y, side, 1, color));
    out.push_back(Bar(key + "-b", x, y + side - 1, side, 1, color));
    out.push_back(Bar(key + "-l", x, y + 1, 1, side - 2, color));
    out.push_back(Bar(key + "-r", x + side - 1, y + 1, 1, side - 2, color));
}

}  // namespace

retropp::DrawLayer Canvas(const kirpich::ProfileIcon& icon, const TileAtlas& atlas) {
    Cells cells;
    cells.reserve(icon.size());
    for (const std::uint8_t shade : icon) {
        const bool transparent = shade > kirpich::kLightestShade;
        cells.push_back(retropp::TileCell{.atlas   = atlas.solid,
                                          .tile    = transparent ? kTransparentCell : shade,
                                          .palette = transparent ? atlas.transparentChecker : atlas.preview});
    }
    return TileLayer("icon-canvas", kCanvasZ, std::move(cells), kirpich::kProfileIconSide,
                     kirpich::kProfileIconSide, LayerOptions{.scroll = {-kCanvasX, -kCanvasY}});
}

retropp::DrawLayer PixelGrid(const kirpich::ProfileIcon& icon, const TileAtlas& atlas) {
    Cells cells;
    cells.reserve(icon.size());
    for (const std::uint8_t shade : icon) {
        cells.push_back(retropp::TileCell{
            .atlas   = atlas.glyphExtras,
            .tile    = kGridTileCell,
            .palette = paletteFrom({.palette = atlas.preview, .index = farShade(shade)}),
        });
    }
    return TileLayer("icon-grid", kGridZ, std::move(cells), kirpich::kProfileIconSide,
                     kirpich::kProfileIconSide,
                     LayerOptions{.scroll = {-kCanvasX, -kCanvasY}, .alpha = kGridAlpha});
}

Regions CanvasCursor(const kirpich::IconEditorState& ui, bool blinkOn, const TileAtlas& atlas) {
    if (ui.focus != kirpich::IconEditorFocus::CANVAS || !blinkOn) {
        return {};
    }
    const ShadeRamp&                    ramp = atlas.previewShades;
    const std::array<retropp::Rgba8, 4> shades{ramp.darkest, ramp.dark, ramp.light, ramp.lightest};

    Regions   out;
    const int x = cellX(ui.cursor);
    const int y = cellY(ui.cursor);
    out.reserve(8);
    addRing(out, "icon-cursor-outer", x, y, kCell, ringColor(ui.shade, ramp));
    addRing(out, "icon-cursor-inner", x + 1, y + 1, kCell - 2, shades[farShade(ui.shade)]);
    return out;
}

}  // namespace kirpich::render
