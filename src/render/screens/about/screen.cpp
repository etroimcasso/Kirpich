#include "render/screens/about/screen.h"

#include <cstddef>
#include <cstdint>
#include <vector>

#include "render/components/backdrop.h"
#include "render/components/background_layer.h"
#include "render/components/body_lines.h"
#include "render/components/cell_grid.h"   // optionHeadingX, kOptionHeadingY, kOptionCell
#include "render/components/enable_row.h"  // kEnableLine
#include "render/components/glyphs.h"
#include "render/components/page_arrows.h"
#include "render/components/sprite_layer.h"
#include "systems/settings_screen.h"  // kPageDownArrowRow

namespace kirpich::render {

namespace {

constexpr std::string_view kHeading = "about";

// The lines start on the row the enhancement screens' switch stands on, and run to the row above the down arrow.
constexpr std::size_t kFirstLine = kEnableLine;
constexpr std::size_t kRows      = systems::kPageDownArrowRow - kFirstLine;

constexpr std::int32_t kContentZ = 10;

}  // namespace

std::array<std::string, 9> aboutLines(std::string_view version) {
    return {"kirpich", "version " + std::string(version), "", "", "(c) 2026", "etroimcasso", "",
            "licensed under the", "agpl-3.0"};
}

Layers AboutScreen(std::string_view version, const TileAtlas& atlas, std::uint8_t ramp) {
    const std::array<std::string, 9> lines = aboutLines(version);
    const std::vector<std::string_view> views(lines.begin(), lines.end());
    return {
        BackgroundLayer("about-backdrop", 0, Backdrop(atlas, ramp)),
        SpriteLayer("about-content", kContentZ, {
            PageArrows("about", /*up=*/false, /*down=*/true, atlas, ramp),
            Glyphs(kHeading, optionHeadingX(kHeading.size()), kOptionHeadingY, kOptionCell, atlas, ramp),
            BodyLines(views, kFirstLine, kRows, atlas, ramp),
        }),
    };
}

}  // namespace kirpich::render
