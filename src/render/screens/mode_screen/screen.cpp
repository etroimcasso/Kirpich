#include "render/screens/mode_screen/screen.h"

#include "render/components/back_button.h"
#include "render/components/backdrop.h"
#include "render/components/background_layer.h"
#include "render/components/body_lines.h"
#include "render/components/enable_row.h"
#include "render/components/glyphs.h"
#include "render/components/selector.h"
#include "render/components/sprite_layer.h"
#include "render/screens/mode_screen/layout.h"

namespace kirpich::render {

using namespace mode_screen;

bool modeScreenShown(kirpich::GameState state) noexcept {
    return state == kirpich::GameState::MODE_SCREEN;
}

Layers ModeScreen(const kirpich::ScreenUiState& ui, const systems::ModeScreenWiring& wiring, bool blinkOn,
                  const TileAtlas& atlas, std::uint8_t ramp) {
    const systems::ModeScreenContent& content = wiring.content;
    const bool                        enabled = wiring.enabled != nullptr && *wiring.enabled;
    return {
        BackgroundLayer("mode-backdrop", 0, Backdrop(atlas, ramp)),
        SpriteLayer("mode-content", kContentZ, {
            Glyphs(content.title, titleX(content.title.size()), kTitleY, kPitch, atlas, ramp),
            Selector(kEnableRowLayout, kEnableLabel, enableOption(enabled), enableIndex(enabled), kEnableOptionCount,
                     /*locked=*/false, atlas, ramp),
            BodyLines(content.body, kBodyFirstLine, kBodyRows, atlas, ramp),
            wiring.preview ? wiring.preview(atlas, ramp) : Sprites{},
            BackButton(ui.modeScreenMouseHere, atlas, ramp),
            blinkOn ? Glyphs("-", kCursorX, kCursorY, kPitch, atlas, ramp) : Sprites{},
        }),
    };
}

}  // namespace kirpich::render
