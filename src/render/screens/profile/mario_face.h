#pragma once

// Mario's face, 16 x 16: the picture the Profile screen shows for a player who has set a username and has no
// icon of their own saved. The icon editor opens on the same face, as pixels (render/face_pixels.h).
//
// It is the face two-player play puts in the master's box, from the same four objects
// (kMarioFaceObjects, src/data/misc.h): two tiles of the gameplay sheet, each beside its mirror image.
// It draws through the first object palette, whose lightest shade is see-through.

#include <cstdint>

#include "render/tile_atlas.h"
#include "render/types.h"

namespace kirpich::render {

// The face with its top-left corner at `x`, `y`. Its sprites are keyed profile-face-tl,
// profile-face-tr, profile-face-bl and profile-face-br.
[[nodiscard]] Sprites MarioFace(int x, int y, const TileAtlas& atlas, std::uint8_t ramp);

}  // namespace kirpich::render
