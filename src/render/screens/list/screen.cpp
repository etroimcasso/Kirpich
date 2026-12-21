#include "render/screens/list/screen.h"

#include <algorithm>
#include <string>

#include "render/components/back_button.h"
#include "render/components/backdrop.h"
#include "render/components/background_layer.h"
#include "render/components/glyphs.h"
#include "render/components/page_arrows.h"
#include "render/components/sprite_layer.h"
#include "render/screens/list/layout.h"

namespace kirpich::render {

using namespace list_screen;

namespace {

// The words of each row in the window, each on its own line.
Sprites VisibleRows(std::size_t top, std::size_t rows, const systems::GameContext& game,
                    const systems::ListWiring& wiring, const TileAtlas& atlas, std::uint8_t ramp) {
    Sprites           out;
    const std::size_t shown = std::min(systems::kListRows, rows - std::min(rows, top));
    for (std::size_t offset = 0; offset < shown; ++offset) {
        if (!wiring.rowText) {
            break;
        }
        const std::string words = wiring.rowText(game, top + offset);
        const Sprites     row   = Glyphs(words, kTextX, rowY(offset), kPitch, atlas, ramp);
        out.insert(out.end(), row.begin(), row.end());
    }
    return out;
}

}  // namespace

bool listScreenShown(kirpich::GameState state) noexcept {
    return state == kirpich::GameState::STATS_MENU;
}

Layers ListScreen(const kirpich::ScreenUiState& ui, const systems::GameContext& game,
                  const systems::ListWiring& wiring, bool blinkOn, const TileAtlas& atlas, std::uint8_t ramp) {
    const std::size_t      rows  = systems::listRowCount(wiring);
    const std::size_t      top   = ui.listTop;
    const std::string_view title = wiring.title ? wiring.title() : std::string_view{};
    const bool cursorShown = blinkOn && rows != 0 && ui.listRow >= top && ui.listRow < top + systems::kListRows;

    return {
        BackgroundLayer("list-backdrop", 0, Backdrop(atlas, ramp)),
        SpriteLayer("list-content", kContentZ, {
            PageArrows("list", top > 0, top + systems::kListRows < rows, atlas, ramp),
            Glyphs(title, titleX(title.size()), kTitleY, kPitch, atlas, ramp),
            VisibleRows(top, rows, game, wiring, atlas, ramp),
            BackButton(ui.listMouseHere, atlas, ramp),
            cursorShown ? Glyphs("-", kCursorX, rowY(ui.listRow - top), kPitch, atlas, ramp) : Sprites{},
        }),
    };
}

}  // namespace kirpich::render
