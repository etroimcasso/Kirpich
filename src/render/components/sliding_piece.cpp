#include "render/components/sliding_piece.h"

#include "render/components/piece_shape.h"

namespace kirpich::render {

Sprites SlidingPiece(std::string_view keyStem, kirpich::PieceKind kind, int trackX, int y,
                     int offset, std::int32_t z, const TileAtlas& atlas, std::uint8_t ramp) {
    return PieceShape(kind, trackX + offset, y, z, keyStem, atlas, ramp);
}

}  // namespace kirpich::render
