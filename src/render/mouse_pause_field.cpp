#include "render/mouse_pause_field.h"

#include <kirpich/game_state.h>

#include "render/components/tile_layer.h"
#include "render/two_player_pause.h"    // PausedField, kTwoPlayerPauseZ
#include "state/display_state.h"        // DisplayedMap
#include "state/playing_field_state.h"  // kPlayingFieldCols, kPlayingFieldRows, kPlayingFieldOriginCol

namespace kirpich::render {

bool mousePauseFieldShown(const systems::GameContext& game) noexcept {
    // A one-player round plays in NORMAL_GAMEPLAY and a two-player round never does, so the state alone tells them
    // apart.
    return game.flow.gameState == GameState::NORMAL_GAMEPLAY && game.flow.paused &&
           game.display.displayed == DisplayedMap::SECOND && game.screens.pauseMouseHere;
}

retropp::DrawLayer MousePauseField(const TileAtlas& atlas, std::uint8_t ramp) {
    constexpr int kCell = 8;
    return TileLayer("pause-field", kTwoPlayerPauseZ,
                     PausedField(/*canContinue=*/true, /*roomHint=*/false, /*mouseHere=*/true, atlas, ramp),
                     kPlayingFieldCols, kPlayingFieldRows,
                     {.scroll = {.x = -static_cast<int>(kPlayingFieldOriginCol) * kCell}});
}

}  // namespace kirpich::render
