#include "render/components/role_face.h"

#include <array>
#include <cstddef>
#include <string>
#include <string_view>

#include "data/misc.h"  // kMarioFaceObjects, kLuigiFaceObjects

namespace kirpich::render {

namespace {

// The quarters' names, in the order the objects are listed: left to right, then down.
constexpr std::array<std::string_view, 4> kQuarterNames{"-tl", "-tr", "-bl", "-br"};

static_assert(kQuarterNames.size() == kMarioFaceObjects.size(), "a name for each quarter");
static_assert(kLuigiFaceObjects.size() == kMarioFaceObjects.size(), "the two faces are one size");

}  // namespace

Sprites RoleFace(std::string_view keyStem, kirpich::SerialRole role, int x, int y,
                 const TileAtlas& atlas, std::uint8_t ramp) {
    const auto& objects = role == kirpich::SerialRole::SLAVE ? kLuigiFaceObjects : kMarioFaceObjects;
    const OamObject& corner = objects.front();

    Sprites out;
    out.reserve(objects.size());
    for (std::size_t i = 0; i < objects.size(); ++i) {
        const OamObject&   quarter = objects[i];
        const ResolvedTile art =
            resolveSpriteTile(quarter.tile, TileSheet::GAMEPLAY, /*palette1=*/false, atlas, ramp);
        out.push_back(retropp::Sprite{
            .key     = retropp::ObjectKey{std::string{keyStem} + std::string{kQuarterNames[i]}},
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
