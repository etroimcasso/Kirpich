#include "render/screens/stats_pages/pieces_grid.h"

#include <string>

#include "render/components/cell_grid.h"  // optionPixels
#include "render/components/piece_shape.h"
#include "render/screens/stats_pages/stat_line.h"    // StatNumber
#include "render/screens/stats_pages/stats_pages.h"  // the grid's geometry

namespace kirpich::render {

ShapeOrigin statsPieceShapeOrigin(std::size_t kind) noexcept {
    const systems::StatsPieceSlot slot = systems::statsPieceSlot(kind);
    return ShapeOrigin{
        .x = optionPixels(systems::kStatsPieceCols[slot.column]) + kStatsShapeXOffset,
        .y = optionPixels(systems::statsPieceLine(slot.row)) + kStatsShapeYOffset,
    };
}

Sprites PiecesGrid(const std::array<std::uint32_t, kirpich::kPieceKindCount>& counts, const TileAtlas& atlas,
                   std::uint8_t ramp) {
    Sprites out;
    out.reserve(kirpich::kPieceKindCount * 10);

    for (std::size_t kind = 0; kind < kirpich::kPieceKindCount; ++kind) {
        const ShapeOrigin             origin = statsPieceShapeOrigin(kind);
        const systems::StatsPieceSlot slot   = systems::statsPieceSlot(kind);
        const Sprites shape = PieceShape(static_cast<kirpich::PieceKind>(kind), origin.x, origin.y, kShapeZ,
                                         "stats-piece-" + std::to_string(kind), atlas, ramp);
        const Sprites count = StatNumber(counts[kind], systems::kStatsPieceCountPairs,
                                         systems::kStatsPieceCols[slot.column],
                                         systems::statsPieceCountLine(slot.row), atlas, ramp);
        out.insert(out.end(), shape.begin(), shape.end());
        out.insert(out.end(), count.begin(), count.end());
    }
    return out;
}

}  // namespace kirpich::render
