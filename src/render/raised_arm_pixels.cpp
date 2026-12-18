#include "render/raised_arm_pixels.h"

#include <kirpich/sprite_id.h>

#include "data/sprites.h"  // getSprite

namespace kirpich::render {

namespace {

// The arm's tile: the fourth part of the pose, the head's lower tile.
constexpr std::size_t kArmPart = 3;
static_assert(getSprite(SpriteId::JUMPING_LARGE_LUIGI_2).parts[kArmPart].x == kSheetTileSide &&
                  getSprite(SpriteId::JUMPING_LARGE_LUIGI_2).parts[kArmPart].y == kSheetTileSide,
              "the arm is on the inner tile of the second row");

}  // namespace

std::optional<RaisedArmPixels> raisedArmFromSheet(const retropp::LoadedImage& sheet) {
    const std::optional<SheetTile> tile =
        linkCableTile(sheet, getSprite(SpriteId::JUMPING_LARGE_LUIGI_2).parts[kArmPart].tile);
    if (!tile) {
        return std::nullopt;
    }
    return raisedArmFromTile(*tile);
}

}  // namespace kirpich::render
