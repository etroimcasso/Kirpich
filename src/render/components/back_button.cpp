#include "render/components/back_button.h"

#include "render/glyph_extras.h"  // kBackArrowCell
#include "systems/back_button.h"  // kBackButtonX, kBackButtonY

namespace kirpich::render {

Sprites BackButton(bool mouseHere, const TileAtlas& atlas, std::uint8_t ramp) {
    if (!mouseHere) {
        return {};
    }
    return {retropp::Sprite{
        .key     = retropp::ObjectKey{"back-button"},
        .x       = systems::kBackButtonX,
        .y       = systems::kBackButtonY,
        .atlas   = atlas.glyphExtras,
        .tile    = kBackArrowCell,
        .palette = palettesFor(atlas, ramp).fontSprite,
    }};
}

}  // namespace kirpich::render
