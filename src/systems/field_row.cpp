#include "systems/field_row.h"

#include "data/sfx.h"                      // SquareSfxId
#include "render/components/text_field.h"  // TextFieldLayout
#include "systems/settings_screen.h"       // kScreenBlinkFrames

namespace kirpich::systems {

void showRowCursor(GameContext& game) {
    game.screens.cursorVisible = true;
    game.flow.timer1           = kScreenBlinkFrames;
}

void enterFieldRow(GameContext& game, bool& entered) {
    entered = true;
    showRowCursor(game);
    game.audioCues.square = SquareSfxId::TINK;
}

void leaveFieldRow(GameContext& game, bool& entered, TextField& field) {
    entered = false;
    ignoreHeldBackspace(field);
    game.audioCues.square = SquareSfxId::TINK;
}

bool rightClickLeavesFieldRow(GameContext& game, bool& entered, TextField* field) {
    const PointerState& mouse = game.joypad.pointer;
    if (!entered || field == nullptr || !mouse.onScreen || !mouse.rightClicked) {
        return false;
    }
    leaveFieldRow(game, entered, *field);
    return true;
}

void clickFieldRow(GameContext& game, bool& entered, TextField& field, const render::TextFieldLayout& layout,
                   bool sameRow) {
    clickTextField(game, field, layout, entered && sameRow);
    entered = true;
}

}  // namespace kirpich::systems
