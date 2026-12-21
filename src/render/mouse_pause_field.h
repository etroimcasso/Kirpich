#pragma once

// The one-player paused screen's words for the mouse.
//
// The paused screen is the second background map, and the round init writes its words into it naming the buttons:
// "hit start to continue game", and "hit a" over "settings" (systems::stampPauseMessage, stampSettingsHint).
// While the mouse is over the picture they say to click instead - "click here to continue game", and "click here"
// over "settings" - and a click on either does what its button does (systems::pauseMessageAt, settingsHintAt). So
// the paused field is drawn over the map with the mouse's words: the same field a two-player pause draws
// (render/two_player_pause.h, PausedField), which is the one-player paused screen's, cell for cell. The map keeps
// the buttons' words underneath.

#include <cstdint>

#include <retropp/draw_state.h>  // DrawLayer

#include "render/tile_atlas.h"
#include "systems/game_context.h"

namespace kirpich::render {

// Whether the mouse's paused field is up: a one-player round paused on its paused screen, with the mouse over the
// picture.
[[nodiscard]] bool mousePauseFieldShown(const systems::GameContext& game) noexcept;

// The paused field with the mouse's words, `pause-field`: the field's ten columns and eighteen rows, placed over
// the paused screen's own.
[[nodiscard]] retropp::DrawLayer MousePauseField(const TileAtlas& atlas, std::uint8_t ramp);

}  // namespace kirpich::render
