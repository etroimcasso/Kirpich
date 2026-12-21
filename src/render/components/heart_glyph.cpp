#include "render/components/heart_glyph.h"

#include <string>

#include <kirpich/char_tile.h>

#include "state/display_state.h"  // TileSheet

namespace kirpich::render {

namespace {

// The depth text stands at (render/components/glyphs.h).
constexpr std::int32_t kHeartGlyphZ = 20;

}  // namespace

Sprites HeartGlyph(int x, int y, const TileAtlas& atlas, std::uint8_t ramp) {
    const ResolvedTile art = resolveSpriteTile(static_cast<std::uint8_t>(kirpich::CharTile::HEART),
                                               kirpich::TileSheet::GAMEPLAY, /*palette1=*/false, atlas, ramp);
    return {retropp::Sprite{
        .key     = retropp::ObjectKey{"heart-" + std::to_string(x) + "-" + std::to_string(y)},
        .x       = x,
        .y       = y,
        .z       = kHeartGlyphZ,
        .atlas   = art.atlas,
        .tile    = art.cell,
        .palette = art.palette,
    }};
}

}  // namespace kirpich::render
