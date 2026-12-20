#include "systems/opponent_field.h"

#include <cstddef>

#include "systems/picture.h"
#include "systems/sprite_renderer.h"  // kActivePieceOamStart

namespace kirpich::systems {

bool fieldCrossesThisTick(const GameContext& game) noexcept { return twoPlayerRoundOnScreen(game); }

FieldFrame fieldFrame(const GameContext& game) {
    FieldFrame           frame;
    const BackgroundMap& map = game.display.displayedMap();
    for (std::size_t row = 0; row < kPlayingFieldRows; ++row) {
        for (std::size_t col = 0; col < kPlayingFieldCols; ++col) {
            frame.cells[row * kPlayingFieldCols + col] = map[row][kPlayingFieldOriginCol + col];
        }
    }
    for (std::size_t part = 0; part < kFieldPieceParts; ++part) {
        const OamEntry& entry  = game.engine.oam[kActivePieceOamStart + part];
        frame.pieceY[part]     = entry.y;
        frame.pieceX[part]     = entry.x;
        frame.pieceTile[part]  = entry.tile;
        frame.pieceXflip[part] = entry.xflip;
    }
    return frame;
}

void onFieldArrived(GameContext& game, const FieldFrame& frame) { game.link.opponent = frame; }

void forgetOldOpponentField(GameContext& game) {
    if (!twoPlayerRoundOnScreen(game) && !settingsOverTwoPlayerRound(game) && !roomMenuOverTwoPlayerRound(game)) {
        game.link.opponent = FieldFrame{};
    }
}

}  // namespace kirpich::systems
