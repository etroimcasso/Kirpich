#pragma once

// A question mark, 16 x 16: the picture of a player who has not said who they are, in the place and at the
// size of a player's icon.
//
// It is four sprites, the quarters of one picture in the extras sheet (render/glyph_extras.h), inked
// through the font's object palette in the ramp's darkest shade, as text is.

#include <cstdint>
#include <string_view>

#include "render/tile_atlas.h"
#include "render/types.h"

namespace kirpich::render {

// The picture with its top-left corner at `x`, `y`. Its sprites are named `<keyStem>-tl`, `<keyStem>-tr`,
// `<keyStem>-bl` and `<keyStem>-br`.
[[nodiscard]] Sprites QuestionMark(std::string_view keyStem, int x, int y, const TileAtlas& atlas,
                                   std::uint8_t ramp);

}  // namespace kirpich::render
