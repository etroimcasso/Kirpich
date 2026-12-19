#include "systems/spectate.h"

#include <cstddef>

#include <kirpich/game_state.h>
#include <kirpich/serial_role.h>

#include "render/background.h"  // kVisibleCols, kVisibleRows
#include "systems/picture.h"    // twoPlayerMatchOnScreen, twoPlayerRoundOnScreen

namespace kirpich::systems {

static_assert(kScreenCols == render::kVisibleCols && kScreenRows == render::kVisibleRows,
              "a screen frame carries the visible window the background bridge draws");
static_assert(kScreenObjects == std::tuple_size_v<decltype(EngineState::oam)>,
              "a screen frame carries every entry of the object buffer");

bool screenCrossesThisTick(const GameContext& game) noexcept {
    return game.room.inRoom && game.multiplayer.isMultiplayer && game.multiplayer.role == SerialRole::MASTER &&
           twoPlayerMatchOnScreen(game);
}

ScreenFrame screenFrame(const GameContext& game) {
    ScreenFrame          frame;
    const BackgroundMap& map = game.display.displayedMap();
    for (std::size_t row = 0; row < kScreenRows; ++row) {
        for (std::size_t col = 0; col < kScreenCols; ++col) {
            frame.cells[row * kScreenCols + col] = map[row][col];
        }
    }
    for (std::size_t i = 0; i < kScreenObjects; ++i) {
        const OamEntry& entry    = game.engine.oam[i];
        frame.objectY[i]         = entry.y;
        frame.objectX[i]         = entry.x;
        frame.objectTile[i]      = entry.tile;
        frame.objectXflip[i]     = entry.xflip;
        frame.objectYflip[i]     = entry.yflip;
        frame.objectPalette1[i]  = entry.palette1;
    }
    frame.sheet         = static_cast<std::uint8_t>(game.display.sheet);
    frame.roundOnScreen = twoPlayerRoundOnScreen(game);
    frame.countdown     = game.flow.gameState == GameState::GET_READY ? game.getReady.count : kNoCountdown;
    return frame;
}

void onScreenArrived(GameContext& game, const ScreenFrame& frame) { game.room.watched.screen = frame; }

void onWatchedFieldArrived(GameContext& game, const FieldFrame& frame) { game.room.watched.field = frame; }

void setWatching(RoomState& room, bool watching) {
    room.watching = watching;
    room.watched  = WatchedMatch{};
}

}  // namespace kirpich::systems
