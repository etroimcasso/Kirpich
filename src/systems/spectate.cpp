#include "systems/spectate.h"

#include <cstddef>
#include <optional>

#include <kirpich/game_state.h>
#include <kirpich/serial_role.h>

#include "render/background.h"  // kVisibleCols, kVisibleRows
#include "state/multiplayer_state.h"  // RoundOutcome
#include "systems/picture.h"    // twoPlayerMatchOnScreen, twoPlayerRoundOnScreen, settingsOverSpectating
#include "systems/two_player_victory.h"  // kBigWinnerSlot
#include "systems/settings_screen.h"  // closeSettings

namespace kirpich::systems {

static_assert(kScreenCols == render::kVisibleCols && kScreenRows == render::kVisibleRows,
              "a screen frame carries the visible window the background bridge draws");
static_assert(kScreenObjects == std::tuple_size_v<decltype(EngineState::oam)>,
              "a screen frame carries every entry of the object buffer");

bool celebrationShown(const GameContext& game) noexcept {
    const MultiplayerState& multiplayer = game.multiplayer;
    return multiplayer.isMultiplayer && twoPlayerMatchOnScreen(game) &&
           game.display.sheet == TileSheet::MULTIPLAYER_BURAN && multiplayer.roundOutcome == RoundOutcome::WE_WON &&
           !multiplayer.winDoesNotCount;
}

bool screenCrossesThisTick(const GameContext& game) noexcept {
    if (!game.room.inRoom || !game.multiplayer.isMultiplayer || !twoPlayerMatchOnScreen(game)) {
        return false;
    }
    const bool master = game.multiplayer.role == SerialRole::MASTER;
    return (master && twoPlayerRoundOnScreen(game)) || celebrationShown(game);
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
    frame.celebration   = celebrationShown(game);
    frame.role          = static_cast<std::uint8_t>(game.multiplayer.role);
    frame.ourWins       = game.multiplayer.ourWins;
    frame.theirWins     = game.multiplayer.theirWins;
    frame.winnerPose    = static_cast<std::uint8_t>(game.spriteRenderer.slots[kBigWinnerSlot].spriteId);
    return frame;
}

void onScreenArrived(GameContext& game, const ScreenFrame& frame) {
    ScreenFrame& held = game.room.watched.screen;
    if (held.celebration && !frame.celebration) {
        return;
    }
    held = frame;
}

bool watchedMatchShown(const RoomState& room) noexcept {
    return room.watching && (room.watched.screen.roundOnScreen || room.watched.screen.celebration);
}

void onWatchedFieldArrived(GameContext& game, const FieldFrame& frame) { game.room.watched.field = frame; }

void setWatching(RoomState& room, bool watching) {
    room.watching = watching;
    room.watched  = WatchedMatch{};
}

void leaveSettingsForMatch(GameContext& game) {
    const std::optional<RoomMatchStart>& start = game.room.matchStart;
    if (settingsOverSpectating(game) && start && start->opponentSeat) {
        closeSettings(game);
    }
}

}  // namespace kirpich::systems
