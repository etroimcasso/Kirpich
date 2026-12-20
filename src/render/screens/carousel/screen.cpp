#include "render/screens/carousel/screen.h"

#include "render/components/back_button.h"
#include "render/components/backdrop.h"
#include "render/components/background_layer.h"
#include "render/components/body_lines.h"
#include "render/components/enable_row.h"
#include "render/components/glyphs.h"
#include "render/components/page_arrows.h"
#include "render/components/selector.h"
#include "render/components/sprite_layer.h"
#include "render/screens/carousel/layout.h"

namespace kirpich::render {

using namespace carousel;

bool carouselScreenShown(kirpich::GameState state) noexcept {
    switch (state) {
        case kirpich::GameState::FIXES_SCREEN:
        case kirpich::GameState::GHOST_SCREEN:
        case kirpich::GameState::STATS_SCREEN:
        case kirpich::GameState::NAME_DIGITS_SCREEN:
            return true;
        default:
            return false;
    }
}

Layers CarouselScreen(const kirpich::ScreenUiState& ui, const systems::CarouselWiring& wiring, bool blinkOn,
                      const TileAtlas& atlas, std::uint8_t ramp) {
    const systems::CarouselOption* option = systems::shownCarouselOption(ui.carouselOption, wiring);
    const std::size_t              shown  = option != nullptr ? static_cast<std::size_t>(option - wiring.options.data()) : 0;
    const bool                     moreBefore = option != nullptr && shown > 0;
    const bool                     moreAfter  = option != nullptr && shown + 1 < wiring.options.size();
    const bool                     enabled    = systems::carouselOptionEnabled(option);

    return {
        BackgroundLayer("carousel-backdrop", 0, Backdrop(atlas, ramp)),
        SpriteLayer("carousel-content", kContentZ, {
            PageArrows("carousel", moreBefore, moreAfter, atlas, ramp),
            option != nullptr ? Glyphs(option->title, titleX(option->title.size()), kTitleY, kPitch, atlas, ramp)
                              : Sprites{},
            option != nullptr ? Selector(kEnableRowLayout, kEnableLabel, enableOption(enabled), enableIndex(enabled),
                                         kEnableOptionCount, /*locked=*/false, atlas, ramp)
                              : Sprites{},
            option != nullptr ? BodyLines(option->body, kBodyFirstLine, kBodyRows, atlas, ramp) : Sprites{},
            BackButton(ui.carouselMouseHere, atlas, ramp),
            blinkOn ? Glyphs("-", kCursorX, kCursorY, kPitch, atlas, ramp) : Sprites{},
        }),
    };
}

}  // namespace kirpich::render
