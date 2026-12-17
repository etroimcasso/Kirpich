#include "render/components/profile_icon.h"

#include <string>

#include "state/player_profile.h"  // kProfileIconSide

namespace kirpich::render {

Sprites ProfileIcon(std::string_view key, int x, int y, const IconSheet& sheet,
                    const TileAtlas& atlas, std::uint8_t ramp) {
    if (!sheet.uploaded) {
        return {};
    }
    return {retropp::Sprite{
        .key     = retropp::ObjectKey{std::string{key}},
        .x       = x,
        .y       = y,
        .size    = {kirpich::kProfileIconSide, kirpich::kProfileIconSide},
        .atlas   = sheet.id,
        .tile    = 0,
        .palette = palettesFor(atlas, ramp).content,
    }};
}

}  // namespace kirpich::render
