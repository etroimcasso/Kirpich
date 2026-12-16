#include "render/screens/profile/mario_face.h"

#include <array>
#include <cstddef>
#include <string>
#include <string_view>

#include "data/misc.h"  // kMarioFaceObjects

namespace kirpich::render {

namespace {

// The quarters' keys, in the order the objects are listed: left to right, then down.
constexpr std::array<std::string_view, 4> kQuarterKeys{"profile-face-tl", "profile-face-tr",
                                                       "profile-face-bl", "profile-face-br"};

static_assert(kQuarterKeys.size() == kMarioFaceObjects.size(), "a key for each quarter");

}  // namespace

Sprites MarioFace(int x, int y, const TileAtlas& atlas, std::uint8_t ramp) {
    const OamObject& corner = kMarioFaceObjects.front();

    Sprites out;
    out.reserve(kMarioFaceObjects.size());
    for (std::size_t i = 0; i < kMarioFaceObjects.size(); ++i) {
        const OamObject&   quarter = kMarioFaceObjects[i];
        const ResolvedTile art =
            resolveSpriteTile(quarter.tile, TileSheet::GAMEPLAY, /*palette1=*/false, atlas, ramp);
        out.push_back(retropp::Sprite{
            .key     = retropp::ObjectKey{std::string{kQuarterKeys[i]}},
            .x       = x + quarter.x - corner.x,
            .y       = y + quarter.y - corner.y,
            .atlas   = art.atlas,
            .tile    = art.cell,
            .palette = art.palette,
            .flipX   = quarter.xflip,
        });
    }
    return out;
}

}  // namespace kirpich::render
