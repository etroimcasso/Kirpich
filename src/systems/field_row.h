#pragma once

// A text field or a number entry that stands among a screen's rows: a row like any other until it is entered. The
// connect screens' address and passwords and the name screen's name (systems/name_entry.h) are text fields of this
// kind, the host's port and the game's wins number entries of it, and this file is how every one of them behaves.
//
// The cursor walks past a field's row as it walks past any row. A, or a click on the field, enters it, and only then
// do the pad and the keyboard write in it; the host declares text input only while a field is entered
// (textFieldFocused, systems/text_input.h). The field's ways out - Escape, B on the first place, Backspace in an
// empty field - and a right click leave it, the cursor kept on its row.
//
// The mouse puts the cursor on the row it moves onto. With a field or a number entered, moving the mouse leaves it
// entered - it goes on taking the keys - and the cursor drawn on the row under the mouse shows where the next click
// will land (pointAtRow's `pointed`). A click on the entered field or number stays in it; a click anywhere else
// leaves it and acts where it landed.
//
// A screen keeps whether its field is entered as a value of its own state and hands it here with the field.

#include <cstdint>
#include <optional>

#include "systems/game_context.h"
#include "systems/input.h"  // PointerState
#include "systems/number_entry.h"
#include "systems/text_field.h"

namespace kirpich::render {
struct TextFieldLayout;
struct NumberEntryLayout;
}

namespace kirpich::systems {

// A or a click enters the field on the cursor's row, its pick blinking where it was left, with TINK.
void enterFieldRow(GameContext& game, bool& entered);

// Out of `field`, the cursor kept on its row, with TINK. A Backspace still held from emptying it does nothing when
// the field is entered again until it is let go.
void leaveFieldRow(GameContext& game, bool& entered, TextField& field);

// The right button goes back one step, and in an entered field the step back is out of the field. When `field` is the
// entered field and the frame's click is the right button's, leave it and answer true; otherwise do nothing.
bool rightClickLeavesFieldRow(GameContext& game, bool& entered, TextField* field);

// A left click on a field's row: it enters the field and puts the pick under the click, or turns the picked place by
// one of its arrows when the field was already entered and the cursor already on its row (`sameRow`). `layout` is
// where the field stands.
void clickFieldRow(GameContext& game, bool& entered, TextField& field, const render::TextFieldLayout& layout,
                   bool sameRow);

// A or a click enters the number entry on the cursor's row, with TINK: the value it holds now is the one B puts
// back, the pick is on its leftmost place, as an entry opens, and the key repeat starts afresh.
void enterEntryRow(GameContext& game, bool& entered, NumberEntry& entry);

// Out of the number entry, the cursor kept on its row, with TINK. Whatever value it holds stands; a way out that
// puts the value back has done so already (NumberEntryResult::RESTORED).
void leaveEntryRow(GameContext& game, bool& entered);

// The right button goes back one step, and in an entered number entry the step back is B's: the value put back and
// the entry left. When `entry` is the entered one and the frame's click is the right button's, do that and answer
// true; otherwise do nothing.
bool rightClickLeavesEntryRow(GameContext& game, bool& entered, NumberEntry* entry);

// A left click on the entered number entry `entry`, standing at `layout`: its arrows step it or move its pick and a
// digit picks that place (clickNumberEntry). Answers whether the click was the entry's; nothing happens otherwise,
// and nothing when `entry` is null.
bool clickEnteredEntry(GameContext& game, NumberEntry* entry, const render::NumberEntryLayout& layout);

// A left click on a number entry's row that is not entered: it enters the entry, and a click on one of its digits
// picks that place.
void clickEntryRow(GameContext& game, bool& entered, NumberEntry& entry, const render::NumberEntryLayout& layout);

// The cursor shown at once, with the blink armed.
void showRowCursor(GameContext& game);

// The mouse on a screen's rows. A click on the row it is `over` puts the cursor there, shown at once, and answers true.
// Moving onto a row with nothing `entered` puts the cursor there too. With a field or a number entered, moving leaves
// `row` - the entered one - as it is, and `pointed` holds the row the mouse is over, where the cursor is drawn to show
// where the next click lands: nothing while that is the entered row itself. A screen whose entered field or number
// reaches onto a neighbor's line - its arrows - hands that row as `over` while the mouse is on them. With nothing
// entered `pointed` is cleared, so the cursor is drawn on `row`.
template <typename Row>
bool pointAtRow(GameContext& game, Row& row, std::optional<std::uint8_t>& pointed, std::optional<Row> over,
                bool entered) {
    const PointerState& mouse = game.joypad.pointer;
    if (!entered) {
        pointed.reset();
    }
    if (!mouse.onScreen || !over || !(mouse.clicked || mouse.moved)) {
        return false;
    }
    if (mouse.clicked || !entered) {
        row = *over;
        pointed.reset();
    } else {
        pointed = *over == row ? std::nullopt : std::optional{static_cast<std::uint8_t>(*over)};
    }
    showRowCursor(game);
    return mouse.clicked;
}

// The row the cursor is drawn on: where the mouse points while something is `entered`, else `row`.
template <typename Row>
[[nodiscard]] Row drawnRow(Row row, std::optional<std::uint8_t> pointed, bool entered) noexcept {
    return entered && pointed ? static_cast<Row>(*pointed) : row;
}

}  // namespace kirpich::systems
