#pragma once

// A text field that stands among a screen's rows: a row like any other until it is entered. The connect screens'
// address, passwords and port and the name screen's name (systems/name_entry.h) are all rows of this kind, and
// this file is how every one of them behaves.
//
// The cursor walks past a field's row as it walks past any row. A, or a click on the field, enters it, and only then
// do the pad and the keyboard write in it; the host declares text input only while a field is entered
// (textFieldFocused, systems/text_input.h). The field's ways out - Escape, B on the first place, Backspace in an
// empty field - and a right click leave it, the cursor kept on its row.
//
// The mouse puts the cursor on the row it moves onto, but not while a field is entered: a nudge of the mouse does not
// take the cursor from what is being typed. A click moves it whatever is entered.
//
// A screen keeps whether its field is entered as a value of its own state and hands it here with the field.

#include <optional>

#include "systems/game_context.h"
#include "systems/input.h"  // PointerState
#include "systems/text_field.h"

namespace kirpich::render {
struct TextFieldLayout;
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

// The cursor shown at once, with the blink armed.
void showRowCursor(GameContext& game);

// Put the cursor on the row the mouse is `over`, shown at once: when it has moved onto it while no field is
// `entered`, or been clicked there. Answers whether the left button was pressed on a row.
template <typename Row>
bool pointAtRow(GameContext& game, Row& row, std::optional<Row> over, bool entered) {
    const PointerState& mouse = game.joypad.pointer;
    if (!mouse.onScreen || !over || !(mouse.clicked || (mouse.moved && !entered))) {
        return false;
    }
    row = *over;
    showRowCursor(game);
    return mouse.clicked;
}

}  // namespace kirpich::systems
