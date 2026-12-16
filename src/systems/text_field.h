#pragma once

// A text field the pad and the keyboard write together: a row of places, one of them picked out.
//
// The pad turns the picked place through a wheel of characters (turnTextField) and moves the pick
// along the row (moveTextFieldPlace). The keyboard writes at the pick (typeIntoTextField): each typed
// character lands in the picked place and moves the pick on, and a Backspace clears
// the last thing written. The two stamp the same row of places, so a player can turn two places with the pad,
// type the rest and go back with the pad again, and the field reads as one value throughout.
//
// The field draws nothing and names no drawing type; the connect screens draw it
// (render/screens/connect/text_field_lines.h). It is plain data, so a screen keeps one in its own
// state and a test builds one directly.

#include <array>
#include <cstddef>
#include <cstdint>
#include <string_view>

namespace kirpich::systems {

// The most places a field has. A field uses the first `limit` of them.
inline constexpr std::size_t kTextFieldCapacity = 40;

// The characters the pad's wheel turns through, in the order Up turns it: the letters, the digits, the
// period, the hyphen and the colon an address needs, and the space, which closes the ring - Up from the
// space is `a`, Down from `a` the space. They are the characters the game's font draws. A typed
// character outside them is dropped.
inline constexpr std::string_view kTextFieldWheel = "abcdefghijklmnopqrstuvwxyz0123456789.-: ";

// A row of places with nothing written: every one a space.
[[nodiscard]] constexpr std::array<char, kTextFieldCapacity> blankTextFieldText() noexcept {
    std::array<char, kTextFieldCapacity> text{};
    text.fill(' ');
    return text;
}

struct TextField {
    // Every place's character, a space where nothing is written. The field's value is the text up to
    // its last non-space (textFieldValue); a field whose every place is a space is empty.
    std::array<char, kTextFieldCapacity> text = blankTextFieldText();

    // How many places this field uses, set when its screen opens it (openTextField).
    std::uint8_t limit = kTextFieldCapacity;

    // The picked place: the one the wheel turns and a typed character lands in. Always below `limit`.
    std::uint8_t place = 0;

    friend bool operator==(const TextField&, const TextField&) = default;
};

// Empty the field: every place a space, the pick at the first place, `limit` places in use (held to
// kTextFieldCapacity, and to at least one).
void openTextField(TextField& field, std::uint8_t limit);

// Turn the picked place's wheel by `delta` steps through kTextFieldWheel, wrapping around the ring:
// positive is Up's way, negative Down's. A character the wheel lacks turns as the space does.
void turnTextField(TextField& field, int delta);

// Move the pick by `delta` places within the field. The first and last places are end stops: a move
// past either leaves the pick where it is. Returns whether the pick moved.
bool moveTextFieldPlace(TextField& field, int delta);

// Write what the keyboard typed, in order (retropp::InputState::textEntered: UTF-8, each Backspace as
// '\b'). A letter is written in lowercase - the font draws capitals, host names are case-insensitive,
// and a password is compared lowercase on both copies. A character outside kTextFieldWheel is
// dropped, and so is every byte of a multi-byte UTF-8 sequence. A kept character lands in the picked
// place and moves the pick on; on the last place it replaces that place's character and the pick
// stays.
//
// A '\b' clears the picked place when something is written in it, and otherwise clears the place before
// and moves the pick back to it, so holding Backspace from the end of the text clears all of it. A '\b'
// with nothing to clear - the field is empty, or the pick is
// on a blank first place - ends the call: the rest of `typed` is dropped and the answer is true, which
// the connect screens read as backing out of the field. Answers false otherwise.
bool typeIntoTextField(TextField& field, std::string_view typed);

// The field's value: its places up to the last one that is not a space, so a field with nothing
// written reads as empty. The view points into `field` and is valid while it is unchanged.
[[nodiscard]] std::string_view textFieldValue(const TextField& field);

}  // namespace kirpich::systems
