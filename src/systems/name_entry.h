#pragma once

// A name screen: one text field, and the two choices `confirm` and `cancel` under it. The profile's username and the
// rotation editor's save are this one screen, each with a title of its own.
//
// The screen keeps a NameEntry in its own state, opens it (openNameEntry), gives it every frame it is up
// (nameEntryFrame), which answers whether the name was confirmed or the screen cancelled, and reads the name out of
// its field. Its picture is the NameEntryLayer component (render/components/name_entry.h), handed the same value.
//
// The cursor stands on the field or on one of the two choices (NameEntryRow).
//
//   On the field   The field's own frame (textFieldFrame, systems/text_field.h): the pad turns and walks the places
//                  and the keyboard types. Finishing it confirms and backing out of it cancels. Tab or Select moves
//                  the cursor to `confirm`.
//   On a choice    Up and Down walk the three: up from `confirm` is the field, down from `cancel` an end stop. A or
//                  Start takes the choice; B returns the cursor to the field; Tab or Select moves it on, from
//                  `cancel` to the field; Escape cancels.
//
// The mouse: moving it onto a choice puts the cursor there; its left button on a choice takes it, and on the field
// puts the cursor on the field and acts there as on any field (clickTextField). A click on the back arrow at the top
// left (systems/back_button.h) and the right button anywhere cancel.
//
// A move of the cursor cues TINK. Confirming and cancelling cue nothing: what follows is the screen's.

#include <cstdint>
#include <string_view>

#include "systems/text_field.h"

namespace kirpich::render {
struct TextFieldLayout;
}

namespace kirpich::systems {

struct GameContext;

// Where the cursor stands, top to bottom.
enum class NameEntryRow : std::uint8_t { FIELD, CONFIRM, CANCEL };

struct NameEntry {
    TextField    field{};
    NameEntryRow row = NameEntryRow::FIELD;

    // The mouse is over the picture, so the back arrow is drawn (mouseHereNow, systems/back_button.h).
    bool mouseHere = false;

    friend bool operator==(const NameEntry&, const NameEntry&) = default;
};

// What a frame of the screen asks of the screen that has it.
enum class NameEntryResult : std::uint8_t {
    EDITING,    // nothing yet
    CONFIRMED,  // `confirm` taken, or the field finished
    CANCELLED,  // `cancel` taken, the field backed out of, Escape on a choice, the back arrow or the right button
};

// Open the screen holding `text`: a field of `limit` places on kNameWheel, walked TextFieldEntry::IN_ORDER, the pick
// on its first place and the cursor on it, shown, with the blink armed and the key repeat reset. It cues nothing.
void openNameEntry(GameContext& game, NameEntry& entry, std::uint8_t limit, std::string_view text);

// One frame of the screen, its field standing at `layout`: the mouse first, then the frame's presses, as the comment
// at the top of this file says. The screen blinks the cursor itself.
[[nodiscard]] NameEntryResult nameEntryFrame(GameContext& game, NameEntry& entry,
                                             const render::TextFieldLayout& layout);

// Whether the field has the cursor, which is when the host declares text input for the screen
// (textFieldFocused, systems/text_input.h).
[[nodiscard]] constexpr bool nameEntryTyping(const NameEntry& entry) noexcept {
    return entry.row == NameEntryRow::FIELD;
}

}  // namespace kirpich::systems
