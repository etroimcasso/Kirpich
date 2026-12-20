#pragma once

// The settings screen's confirm, as the layers it is: the question that guards a row that erases something or ends
// the game.
//
// Two layers: the backdrop (Backdrop) and the shared two-answer question (TwoChoiceQuestion,
// render/components/yes_no_question.h), `settings-confirm`, with the words the settings screen gives it
// (resetConfirmContent, systems/settings_screen.h) and the cursor on the answer ScreenUiState::confirmRight names.

#include <cstdint>

#include <kirpich/game_state.h>

#include "render/tile_atlas.h"
#include "render/types.h"
#include "state/screen_ui_state.h"

namespace kirpich::render {

// Whether `state` draws through ResetConfirm: RESET_CONFIRM, which openResetConfirm (systems/settings_screen.h)
// enters, so the question is up from the frame it opens on.
[[nodiscard]] bool resetConfirmShown(kirpich::GameState state) noexcept;

// The confirm that is up, `blinkOn` being the shared cursor's blink.
[[nodiscard]] Layers ResetConfirm(const kirpich::ScreenUiState& ui, bool blinkOn, const TileAtlas& atlas,
                                  std::uint8_t ramp);

}  // namespace kirpich::render
