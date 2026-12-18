#include "systems/field_row.h"

#include "data/sfx.h"                      // SquareSfxId
#include "render/components/number_entry.h"  // NumberEntryLayout, numberEntryHit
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

void enterEntryRow(GameContext& game, bool& entered, NumberEntry& entry) {
    entered            = true;
    entry.valueOnEntry = entry.value;
    entry.place        = 0;
    game.flow.keyRepeatTimer = 0;
    showRowCursor(game);
    game.audioCues.square = SquareSfxId::TINK;
}

void leaveEntryRow(GameContext& game, bool& entered) {
    entered               = false;
    game.audioCues.square = SquareSfxId::TINK;
}

bool rightClickLeavesEntryRow(GameContext& game, bool& entered, NumberEntry* entry) {
    const PointerState& mouse = game.joypad.pointer;
    if (!entered || entry == nullptr || !mouse.onScreen || !mouse.rightClicked) {
        return false;
    }
    entry->value = entry->valueOnEntry;
    leaveEntryRow(game, entered);
    return true;
}

bool clickEnteredEntry(GameContext& game, NumberEntry* entry, const render::NumberEntryLayout& layout) {
    const PointerState& mouse = game.joypad.pointer;
    if (entry == nullptr || !mouse.onScreen || !mouse.clicked) {
        return false;
    }
    return clickNumberEntry(game, *entry, layout);
}

void clickEntryRow(GameContext& game, bool& entered, NumberEntry& entry, const render::NumberEntryLayout& layout) {
    const retropp::Vec2i at = game.joypad.pointer.cursor;
    if (const auto hit = render::numberEntryHit(layout, entry, at.x, at.y);
        hit && hit->part == render::NumberEntryPart::DIGIT) {
        enterEntryRow(game, entered, entry);
        entry.place = static_cast<std::uint8_t>(hit->digit);
        return;
    }
    enterEntryRow(game, entered, entry);
}

void clickFieldRow(GameContext& game, bool& entered, TextField& field, const render::TextFieldLayout& layout,
                   bool sameRow) {
    clickTextField(game, field, layout, entered && sameRow);
    entered = true;
}

}  // namespace kirpich::systems
