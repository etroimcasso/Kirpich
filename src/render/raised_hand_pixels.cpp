#include "render/raised_hand_pixels.h"

#include <kirpich/sprite_id.h>

#include "data/sprites.h"  // getSprite

namespace kirpich::render {

namespace {

// The hand's tile: the third part of the pose, the outer tile of the row under the top one.
constexpr std::size_t kHandPart = 2;
static_assert(getSprite(SpriteId::JUMPING_LARGE_MARIO_2).parts[kHandPart].x == 0 &&
                  getSprite(SpriteId::JUMPING_LARGE_MARIO_2).parts[kHandPart].y == kSheetTileSide,
              "the hand is the outer tile of the second row");

}  // namespace

std::optional<RaisedHandPixels> raisedHandFromSheet(const retropp::LoadedImage& sheet) {
    const std::optional<SheetTile> tile =
        linkCableTile(sheet, getSprite(SpriteId::JUMPING_LARGE_MARIO_2).parts[kHandPart].tile);
    if (!tile) {
        return std::nullopt;
    }
    return raisedHandFromTile(*tile);
}

}  // namespace kirpich::render
