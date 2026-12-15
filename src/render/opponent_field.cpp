#include "render/opponent_field.h"

#include <cstddef>
#include <string>

#include "data/tilemaps.h"        // kMultiplayerGameplayTilemap
#include "state/display_state.h"  // TileSheet

namespace kirpich::render {

Cells OpponentField(const FieldFrame& field, const TileAtlas& atlas, std::uint8_t ramp) {
    constexpr std::size_t kRightCol = kFieldFrameLeftCol + kOpponentFieldCols - 1;

    Cells cells;
    cells.reserve(static_cast<std::size_t>(kOpponentFieldCols) * kVisibleRows);
    const auto add = [&](std::uint8_t tile) {
        const ResolvedTile art = resolveTile(tile, TileSheet::GAMEPLAY, atlas, ramp);
        cells.push_back(
            retropp::TileCell{.atlas = art.atlas, .tile = art.cell, .palette = art.palette});
    };
    for (std::size_t row = 0; row < kVisibleRows; ++row) {
        add(kMultiplayerGameplayTilemap[row][kFieldFrameLeftCol]);
        for (std::size_t col = 0; col < kPlayingFieldCols; ++col) {
            add(field.cells[row * kPlayingFieldCols + col]);
        }
        add(kMultiplayerGameplayTilemap[row][kRightCol]);
    }
    return cells;
}

Sprites OpponentPiece(const FieldFrame& field, std::uint16_t tick, const TileAtlas& atlas,
                      std::uint8_t ramp) {
    Sprites sprites;
    for (std::size_t part = 0; part < kFieldPieceParts; ++part) {
        const int x = static_cast<int>(field.pieceX[part]) - kSpriteScreenOffsetX;
        const int y = static_cast<int>(field.pieceY[part]) - kSpriteScreenOffsetY;
        if (!onScreen(x, y)) {
            continue;
        }
        const ResolvedTile art = resolveSpriteTile(field.pieceTile[part], TileSheet::GAMEPLAY,
                                                   /*palette1=*/false, atlas, ramp);
        sprites.push_back(retropp::Sprite{
            .key     = "opp" + std::to_string(part) + "." + std::to_string(tick),
            .x       = x + kOpponentPieceOffsetX,
            .y       = y,
            .atlas   = art.atlas,
            .tile    = art.cell,
            .palette = art.palette,
            .flipX   = field.pieceXflip[part],
        });
    }
    return sprites;
}

}  // namespace kirpich::render
