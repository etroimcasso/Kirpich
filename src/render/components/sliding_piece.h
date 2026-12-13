#pragma once

// A piece sliding along a track, as sprites: the shape of `kind` (PieceShape) standing `offset`
// pixels to the right of the track's start. The caller owns the offset and moves it on the tick, so
// the piece slides however the caller's law says - back and forth, one way, at any pace - and the
// picture is the offset's, frame by frame.
//
// It gives a screen something moving to show an effect against, such as a trail left behind a moving
// shape. The DMG screen slides the square along the foot of its preview.

#include <cstdint>
#include <string_view>

#include <kirpich/piece_kind.h>

#include "render/tile_atlas.h"
#include "render/types.h"

namespace kirpich::render {

// The shape of `kind` with its top-left pixel at (trackX + offset, y), at depth `z` in its layer,
// through `ramp`'s first object palette. Each part is named `keyStem` followed by a hyphen and the
// part's index, so the piece keeps its identity as it moves.
[[nodiscard]] Sprites SlidingPiece(std::string_view keyStem, kirpich::PieceKind kind, int trackX,
                                   int y, int offset, std::int32_t z, const TileAtlas& atlas,
                                   std::uint8_t ramp);

}  // namespace kirpich::render
