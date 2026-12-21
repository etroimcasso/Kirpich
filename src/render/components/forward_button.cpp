#include "render/components/forward_button.h"

#include "render/glyph_extras.h"     // kBackArrowCell
#include "systems/forward_button.h"  // kForwardButtonX, kForwardButtonY, forwardButtonScale

namespace kirpich::render {

Sprites ForwardButton(bool mouseHere, std::uint32_t tick, const TileAtlas& atlas, std::uint8_t ramp) {
    if (!mouseHere) {
        return {};
    }
    constexpr float kMiddle = static_cast<float>(systems::kForwardButtonSize) / 2.0f;
    const float     scale   = systems::forwardButtonScale(tick);
    return {retropp::Sprite{
        .key       = retropp::ObjectKey{"forward-button"},
        .x         = systems::kForwardButtonX,
        .y         = systems::kForwardButtonY,
        .atlas     = atlas.glyphExtras,
        .tile      = kBackArrowCell,
        .palette   = palettesFor(atlas, ramp).fontSprite,
        .flipX     = true,
        .transform = retropp::Transform::scale(scale, scale),
        .pivot     = retropp::Point{.x = kMiddle, .y = kMiddle},
    }};
}

}  // namespace kirpich::render
