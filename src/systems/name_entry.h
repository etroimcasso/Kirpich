#pragma once

// A name screen: one text field, and the two choices `confirm` and `cancel` under it. The profile's username and the
// rotation editor's save are this one screen, each with a title of its own.
//
// The screen keeps a NameEntry in its own state, opens it (openNameEntry), gives it every frame it is up
// (nameEntryFrame), which answers whether the name was confirmed or the screen cancelled, and reads the name out of
// its field. Its picture is the NameEntryLayer component (render/components/name_entry.h), handed the same value.
//
// The field is a row like the two choices, as every field that stands among rows is (systems/field_row.h): the
// cursor walks past it, and A or a click enters it. The screen opens with the cursor on the field's row, the field
// not entered.
//
//   On a row       Up and Down walk the field, `confirm` and `cancel`, stopping at either end; Tab or Select moves on,
//                  from `cancel` to the field. A on the field enters it, and on a choice takes it. Start confirms from
//                  any row. B and Escape cancel.
//   In the field   The field's own frame (textFieldFrame, systems/text_field.h): the pad turns and steps through the
//                  places and the keyboard types. Finishing it - Start, or A on the last place - confirms. Its ways out
//                  - Escape, B on the first place, Backspace in an empty field - leave the field, the cursor kept on
//                  its row. Tab or Select leaves it for `confirm`.
//
// The mouse: moving it onto a row puts the cursor there; with the field entered, the field stays entered and the
// cursor is drawn on the row under the mouse, where the next click lands (NameEntry::pointed). Its left button on the
// field enters it and acts there as on any field (clickTextField); on a choice it takes it; on no row it leaves an
// entered field, what is written standing. A right click in the
// entered field leaves it; anywhere else, and a click on the back arrow at the top left (systems/back_button.h),
// cancels.
//
// A move of the cursor, entering the field and leaving it cue TINK. Confirming and cancelling cue nothing: what
// follows is the screen's.

#include <cstdint>
#include <optional>
#include <string_view>

#include "systems/text_field.h"

namespace kirpich::systems {

struct GameContext;

// Where the cursor stands, top to bottom.
enum class NameEntryRow : std::uint8_t { FIELD, CONFIRM, CANCEL };

struct NameEntry {
    TextField    field{};
    NameEntryRow row = NameEntryRow::FIELD;

    // The cursor is in the field rather than on its row.
    bool entered = false;

    // While the field is entered, the row the mouse has moved onto - where the next click lands - which the cursor is
    // drawn on; nothing while the mouse is on the field (pointAtRow, systems/field_row.h).
    std::optional<std::uint8_t> pointed{};

    // The mouse is over the picture, so the back arrow is drawn (mouseHereNow, systems/back_button.h).
    bool mouseHere = false;

    friend bool operator==(const NameEntry&, const NameEntry&) = default;
};

// What a frame of the screen asks of the screen that has it.
enum class NameEntryResult : std::uint8_t {
    EDITING,    // nothing yet
    CONFIRMED,  // `confirm` taken, Start, or the field finished
    CANCELLED,  // `cancel` taken, B or Escape on a row, the back arrow, or the right button outside the field
};

// Open the screen holding `text`: a field of `limit` places on kNameWheel, walked TextFieldEntry::IN_ORDER, the pick
// on its first place, and the cursor on the field's row, the field not entered, shown with the blink armed and the
// key repeat reset. It cues nothing.
void openNameEntry(GameContext& game, NameEntry& entry, std::uint8_t limit, std::string_view text);

// One frame of the screen: the mouse first, then the frame's presses, as the comment at the top of this file says. The
// screen blinks the cursor itself.
[[nodiscard]] NameEntryResult nameEntryFrame(GameContext& game, NameEntry& entry);

// Whether the field is entered, which is when the host declares text input for the screen
// (textFieldFocused, systems/text_input.h).
[[nodiscard]] constexpr bool nameEntryTyping(const NameEntry& entry) noexcept {
    return entry.row == NameEntryRow::FIELD && entry.entered;
}

}  // namespace kirpich::systems
