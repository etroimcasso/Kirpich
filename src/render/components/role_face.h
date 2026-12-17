#pragma once

// The face two-player play puts in a player's box, 16 x 16, by their role: Mario's for the master, Luigi's
// for the slave. It stands for a player who has set a username and has no icon of their own: the Profile
// screen shows Mario's, and a player card (render/components/player_card.h) the face of the role that player
// takes. The icon editor opens on Mario's too, and the icon library offers both, as pixels
// (render/face_pixels.h).
//
// Each is four objects (kMarioFaceObjects, kLuigiFaceObjects, src/data/misc.h): two tiles of the gameplay
// sheet, each beside its mirror image. They draw through the first object palette, whose lightest shade is
// see-through.

#include <cstdint>
#include <string_view>

#include <kirpich/serial_role.h>

#include "render/tile_atlas.h"
#include "render/types.h"

namespace kirpich::render {

// The face of `role` with its top-left corner at `x`, `y`; a role that is not SLAVE is Mario's. Its sprites
// are keyed `<keyStem>-tl`, `<keyStem>-tr`, `<keyStem>-bl` and `<keyStem>-br`.
[[nodiscard]] Sprites RoleFace(std::string_view keyStem, kirpich::SerialRole role, int x, int y,
                               const TileAtlas& atlas, std::uint8_t ramp);

}  // namespace kirpich::render
