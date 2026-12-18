#include "systems/name_entry.h"

#include <algorithm>
#include <optional>

#include <kirpich/action.h>

#include "data/sfx.h"                          // SquareSfxId
#include "render/components/name_entry.h"      // nameEntryChoiceAt, nameEntryFieldLayout
#include "render/components/text_field.h"      // TextFieldLayout
#include "retropp/input.h"                     // actionId
#include "systems/back_button.h"
#include "systems/game_context.h"
#include "systems/settings_screen.h"           // kScreenBlinkFrames

namespace kirpich::systems {

namespace {

bool pressed(const GameContext& game, Action action) {
    return game.joypad.pressed.test(retropp::actionId(action));
}

// The cursor shown and the blink armed, so it is on the moment it moves.
void showCursor(GameContext& game) {
    game.screens.cursorVisible = true;
    game.flow.timer1           = kScreenBlinkFrames;
}

// The cursor to `row`, with the menu's tick. The key repeat starts again, so a held direction does not carry into
// the field.
void moveTo(GameContext& game, NameEntry& entry, NameEntryRow row) {
    entry.row                = row;
    game.flow.keyRepeatTimer = 0;
    game.audioCues.square    = SquareSfxId::TINK;
    showCursor(game);
}

// A frame with the cursor on a choice.
NameEntryResult choiceFrame(GameContext& game, NameEntry& entry) {
    const bool onConfirm = entry.row == NameEntryRow::CONFIRM;
    if (pressed(game, Action::Confirm) || pressed(game, Action::Start)) {
        return onConfirm ? NameEntryResult::CONFIRMED : NameEntryResult::CANCELLED;
    }
    if (pressed(game, Action::LeaveField)) {
        return NameEntryResult::CANCELLED;
    }
    if (pressed(game, Action::NextField)) {
        moveTo(game, entry, onConfirm ? NameEntryRow::CANCEL : NameEntryRow::FIELD);
    } else if (pressed(game, Action::MenuUp)) {
        moveTo(game, entry, onConfirm ? NameEntryRow::FIELD : NameEntryRow::CONFIRM);
    } else if (pressed(game, Action::MenuDown)) {
        if (onConfirm) moveTo(game, entry, NameEntryRow::CANCEL);
    } else if (pressed(game, Action::Back)) {
        moveTo(game, entry, NameEntryRow::FIELD);
    }
    return NameEntryResult::EDITING;
}

}  // namespace

void openNameEntry(GameContext& game, NameEntry& entry, std::uint8_t limit, std::string_view text) {
    entry = NameEntry{};
    openTextField(entry.field, limit, kNameWheel, TextFieldEntry::IN_ORDER);
    std::copy_n(text.begin(), std::min<std::size_t>(text.size(), entry.field.limit), entry.field.text.begin());
    entry.mouseHere          = mouseHereOnOpening(game.joypad.pointer);
    game.flow.keyRepeatTimer = 0;
    showCursor(game);
}

NameEntryResult nameEntryFrame(GameContext& game, NameEntry& entry) {
    const render::TextFieldLayout layout = render::nameEntryFieldLayout(entry.field.limit);
    const PointerState&           mouse  = game.joypad.pointer;
    entry.mouseHere           = mouseHereNow(entry.mouseHere, mouse);

    if (mouseGoesBack(mouse)) {
        return NameEntryResult::CANCELLED;
    }
    if (mouse.onScreen) {
        if (const std::optional<NameEntryRow> choice = render::nameEntryChoiceAt(mouse.cursor.x, mouse.cursor.y)) {
            if (mouse.clicked) {
                return *choice == NameEntryRow::CONFIRM ? NameEntryResult::CONFIRMED : NameEntryResult::CANCELLED;
            }
            if (mouse.moved && entry.row != *choice) {
                entry.row = *choice;
                showCursor(game);
            }
        } else if (const bool onField = entry.row == NameEntryRow::FIELD;
                   mouse.clicked &&
                   (render::textFieldPlaceAt(layout, entry.field.limit, mouse.cursor.x, mouse.cursor.y) ||
                    (onField && render::textFieldArrowAt(layout, entry.field.place, mouse.cursor.x,
                                                         mouse.cursor.y) != 0))) {
            entry.row = NameEntryRow::FIELD;
            showCursor(game);
            clickTextField(game, entry.field, layout, onField);
            return NameEntryResult::EDITING;
        }
    }

    if (entry.row != NameEntryRow::FIELD) {
        return choiceFrame(game, entry);
    }
    switch (textFieldFrame(game, entry.field)) {
        case TextFieldResult::FINISHED:
            return NameEntryResult::CONFIRMED;
        case TextFieldResult::BACKED_OUT:
            return NameEntryResult::CANCELLED;
        case TextFieldResult::NEXT_FIELD:
            moveTo(game, entry, NameEntryRow::CONFIRM);
            return NameEntryResult::EDITING;
        case TextFieldResult::EDITING:
            return NameEntryResult::EDITING;
    }
    return NameEntryResult::EDITING;
}

}  // namespace kirpich::systems
