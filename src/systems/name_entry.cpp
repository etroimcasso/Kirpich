#include "systems/name_entry.h"

#include <algorithm>
#include <optional>

#include <kirpich/action.h>

#include "data/sfx.h"                          // SquareSfxId
#include "render/components/name_entry.h"      // nameEntryRowAt, nameEntryFieldLayout
#include "render/components/text_field.h"      // TextFieldLayout
#include "retropp/input.h"                     // actionId
#include "systems/back_button.h"
#include "systems/field_row.h"
#include "systems/game_context.h"

namespace kirpich::systems {

namespace {

bool pressed(const GameContext& game, Action action) {
    return game.joypad.pressed.test(retropp::actionId(action));
}

// The cursor to `row`, with the menu's tick. The key repeat starts again, so a held direction does not carry on.
void moveTo(GameContext& game, NameEntry& entry, NameEntryRow row) {
    entry.row                = row;
    game.flow.keyRepeatTimer = 0;
    game.audioCues.square    = SquareSfxId::TINK;
    showRowCursor(game);
}

// Up and Down, stopping at either end.
void walk(GameContext& game, NameEntry& entry, int delta) {
    const int next = static_cast<int>(entry.row) + delta;
    if (next < static_cast<int>(NameEntryRow::FIELD) || next > static_cast<int>(NameEntryRow::CANCEL)) {
        return;
    }
    moveTo(game, entry, static_cast<NameEntryRow>(next));
}

// Tab or Select: the next row, from `cancel` round to the field.
NameEntryRow nextRow(NameEntryRow row) {
    return row == NameEntryRow::FIELD     ? NameEntryRow::CONFIRM
           : row == NameEntryRow::CONFIRM ? NameEntryRow::CANCEL
                                          : NameEntryRow::FIELD;
}

// A frame with the cursor in the field.
NameEntryResult fieldFrame(GameContext& game, NameEntry& entry) {
    switch (textFieldFrame(game, entry.field)) {
        case TextFieldResult::FINISHED:
            return NameEntryResult::CONFIRMED;
        case TextFieldResult::BACKED_OUT:
            leaveFieldRow(game, entry.entered, entry.field);
            return NameEntryResult::EDITING;
        case TextFieldResult::NEXT_FIELD:
            entry.entered = false;
            moveTo(game, entry, NameEntryRow::CONFIRM);
            return NameEntryResult::EDITING;
        case TextFieldResult::EDITING:
            return NameEntryResult::EDITING;
    }
    return NameEntryResult::EDITING;
}

// A frame with the cursor on a row.
NameEntryResult rowFrame(GameContext& game, NameEntry& entry) {
    if (pressed(game, Action::Start)) {
        return NameEntryResult::CONFIRMED;
    }
    if (pressed(game, Action::NextField)) {
        moveTo(game, entry, nextRow(entry.row));
    } else if (pressed(game, Action::MenuUp)) {
        walk(game, entry, -1);
    } else if (pressed(game, Action::MenuDown)) {
        walk(game, entry, +1);
    } else if (pressed(game, Action::Confirm)) {
        switch (entry.row) {
            case NameEntryRow::FIELD:
                enterFieldRow(game, entry.entered);
                return NameEntryResult::EDITING;
            case NameEntryRow::CONFIRM:
                return NameEntryResult::CONFIRMED;
            case NameEntryRow::CANCEL:
                return NameEntryResult::CANCELLED;
        }
    } else if (pressed(game, Action::Back) || pressed(game, Action::LeaveField)) {
        return NameEntryResult::CANCELLED;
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
    showRowCursor(game);
}

NameEntryResult nameEntryFrame(GameContext& game, NameEntry& entry) {
    const PointerState& mouse = game.joypad.pointer;
    entry.mouseHere           = mouseHereNow(entry.mouseHere, mouse);

    if (rightClickLeavesFieldRow(game, entry.entered, nameEntryTyping(entry) ? &entry.field : nullptr)) {
        return NameEntryResult::EDITING;
    }
    if (mouseGoesBack(mouse)) {
        return NameEntryResult::CANCELLED;
    }
    const NameEntryRow                was  = entry.row;
    const std::optional<NameEntryRow> over = render::nameEntryRowAt(mouse.cursor.x, mouse.cursor.y);
    if (!over && mouse.onScreen && mouse.clicked) {
        entry.entered = false;  // a click on no row leaves the field, what is written standing
    }
    if (pointAtRow(game, entry.row, entry.pointed, over, entry.entered)) {
        if (entry.row == NameEntryRow::FIELD) {
            clickFieldRow(game, entry.entered, entry.field, render::nameEntryFieldLayout(entry.field.limit),
                          was == NameEntryRow::FIELD);
            return NameEntryResult::EDITING;
        }
        entry.entered = false;
        return entry.row == NameEntryRow::CONFIRM ? NameEntryResult::CONFIRMED : NameEntryResult::CANCELLED;
    }

    return nameEntryTyping(entry) ? fieldFrame(game, entry) : rowFrame(game, entry);
}

}  // namespace kirpich::systems
