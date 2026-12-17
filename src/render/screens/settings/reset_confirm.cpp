#include "render/screens/settings/reset_confirm.h"

#include "render/components/backdrop.h"
#include "render/components/background_layer.h"
#include "render/components/yes_no_question.h"
#include "systems/settings_screen.h"  // resetConfirmContent

namespace kirpich::render {

bool resetConfirmShown(kirpich::GameState state) noexcept {
    return state == kirpich::GameState::INIT_RESET_CONFIRM || state == kirpich::GameState::RESET_CONFIRM;
}

Layers ResetConfirm(const kirpich::ScreenUiState& ui, bool blinkOn, const TileAtlas& atlas,
                    std::uint8_t ramp) {
    const systems::ConfirmContent words = systems::resetConfirmContent(ui);
    return {
        BackgroundLayer("settings-confirm-backdrop", 0, Backdrop(atlas, ramp)),
        TwoChoiceQuestion("settings-confirm", words.title, words.first, words.second, words.leftChoice,
                          words.rightChoice, ui.confirmRight, blinkOn, atlas, ramp),
    };
}

}  // namespace kirpich::render
