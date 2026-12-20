#pragma once

// The pieces grid on a statistics pieces page: the seven shapes, each with its count on the row under it.
//
// The shapes are the game's own piece art (PieceShape, render/components/piece_shape.h), which is object
// art: placed by pixel, several tiles wide, its lightest shade see-through. The art is named explicitly as
// the gameplay set, so a shape draws the same whatever the screen beneath was drawing through.
//
// A shape is drawn at its spawn orientation, and its parts are placed relative to the shape's own smallest
// offsets rather than to the composed origin the renderer draws a falling piece from. That origin sits two
// rows above the shape and, for the square, one cell to its left; using it here would leave the seven
// hanging at different places on their lines.
//
// A count is a number in a field of kStatsPieceCountPairs digit pairs starting on its column
// (StatNumber, render/screens/stats_pages/stat_line.h). The grid's geometry is the content's
// (render/screens/stats_pages/stats_pages.h).

#include <array>
#include <cstddef>
#include <cstdint>

#include <kirpich/piece_kind.h>

#include "render/tile_atlas.h"
#include "render/types.h"

namespace kirpich::render {

// How far a shape sits from the corner of the cell its slot names, in viewport pixels. Both are here
// rather than buried in the drawing code because they are what gets nudged when the shapes sit a pixel off
// on a running build.
inline constexpr int kStatsShapeXOffset = 2;
inline constexpr int kStatsShapeYOffset = 0;

// The shapes stand above the page's text.
inline constexpr std::int32_t kShapeZ = 200;

// Where one shape's top-left pixel sits, by PieceKind index: its slot's cell in the pieces grid, nudged by
// the two offsets above. Every pieces page draws the grid in the same place, under its branch's picker.
struct ShapeOrigin {
    int x = 0;
    int y = 0;

    friend constexpr bool operator==(const ShapeOrigin&, const ShapeOrigin&) = default;
};

[[nodiscard]] ShapeOrigin statsPieceShapeOrigin(std::size_t kind) noexcept;

// The seven shapes, each named `stats-piece-<kind>`, and under each the count `counts` holds for it.
[[nodiscard]] Sprites PiecesGrid(const std::array<std::uint32_t, kirpich::kPieceKindCount>& counts,
                                 const TileAtlas& atlas, std::uint8_t ramp);

}  // namespace kirpich::render
