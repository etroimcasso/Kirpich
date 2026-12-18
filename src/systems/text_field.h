#pragma once

// A text field the pad and the keyboard write together: a row of places, one of them picked out.
//
// A screen opens a field (openTextField) with its length, the characters its wheel turns through and
// how A walks it; gives it the frame while the cursor is on it (textFieldFrame), which reads the
// buttons and the typed text and answers what the screen should do next; and reads its value back
// (textFieldValue). The connect screens' address, passwords and the host's port, the rotation editor's
// name and the profile's username are all this one field.
//
// The pad turns the picked place through the wheel and moves the pick along the row. The keyboard
// writes at the pick: each typed character lands in the picked place and moves the pick on, and a
// Backspace clears the last thing written. The two stamp the same row of places, so a player can turn
// two places with the pad, type the rest and go back with the pad again, and the field reads as one
// value throughout.
//
// The field draws nothing and names no drawing type; its picture is the TextField component
// (render/components/text_field.h). It is plain data, so a screen keeps one in its own state and a
// test builds one directly.
//
// While a field has the cursor the host declares text input, so the keyboard's lettered keys type
// rather than act (textFieldFocused, systems/text_input.h) and the keyboard acts with Enter, Tab,
// Escape and the arrows.

#include <array>
#include <cstddef>
#include <cstdint>
#include <string_view>

namespace kirpich::render {
struct TextFieldLayout;
}

namespace kirpich::systems {

struct GameContext;

// The most places a field has. A field uses the first `limit` of them.
inline constexpr std::size_t kTextFieldCapacity = 40;

// The wheel a field has unless its screen hands it another: the letters, the digits, the period, the
// hyphen and the colon an address needs, and the space, in the order Up turns them.
//
// A wheel is a ring of characters the game's font draws - Up from its last is its first - and it holds
// a space, which is what a place with nothing written in it holds. A typed character the field's wheel
// lacks is dropped.
inline constexpr std::string_view kTextFieldWheel = "abcdefghijklmnopqrstuvwxyz0123456789.-: ";

// The wheel a name is written on - a rotation's and the player's username: the letters, the period, the
// hyphen, the digits and the space, in the order Up turns them, which is the top-score entry's.
inline constexpr std::string_view kNameWheel = "abcdefghijklmnopqrstuvwxyz.-0123456789 ";

// The wheel a port is written on: the digits and the space, in the order Up turns them.
inline constexpr std::string_view kPortWheel = "0123456789 ";

// How the pad walks a field, and what is an end of it.
enum class TextFieldEntry : std::uint8_t {
    // A and Right move the pick forward, B and Left back, each stopping at the field's ends. B on the
    // first place or in an empty field backs out.
    FREE,

    // As the top-score name entry: A moves the pick on, a blank place it reaches starting at `a`, and
    // on the last place finishes; B moves it back, and on the first place backs out. Right and Left step
    // the pick through the field, stopping at its ends, and change no place.
    IN_ORDER,
};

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

    // How many places this field uses, the characters it keeps, and how the pad walks it: set when its
    // screen opens it (openTextField). `wheel` points at a constant and is never owned here.
    std::uint8_t     limit = kTextFieldCapacity;
    std::string_view wheel = kTextFieldWheel;
    TextFieldEntry   entry = TextFieldEntry::FREE;

    // The picked place: the one the wheel turns and a typed character lands in. Always below `limit`.
    std::uint8_t place = 0;

    // While this is not zero textFieldFrame drops every Backspace; it counts down the ticks without one
    // (ignoreHeldBackspace).
    std::uint8_t backspaceWait = 0;

    friend bool operator==(const TextField&, const TextField&) = default;
};

// Empty the field: every place a space, the pick at the first place, `limit` places in use (held to
// kTextFieldCapacity, and to at least one), walked as `entry` says through `wheel`, which must hold a
// space and outlive the field. A screen that opens a field holding something writes `text` after this.
void openTextField(TextField& field, std::uint8_t limit, std::string_view wheel = kTextFieldWheel,
                   TextFieldEntry entry = TextFieldEntry::FREE);

// How long Backspace has to be quiet before it counts as let go: a second, so a key still waiting to
// start repeating counts as held.
inline constexpr std::uint8_t kHeldBackspaceTicks = 60;

// Drop the Backspaces of a key that is already down, until kHeldBackspaceTicks ticks have passed without
// one. A screen calls it on the field the cursor reaches by backing out of another, so a Backspace held
// to clear the one does not go on into the other. What else is typed is kept.
void ignoreHeldBackspace(TextField& field);

// What a frame on a field asks of its screen.
enum class TextFieldResult : std::uint8_t {
    EDITING,     // nothing: the field took the frame, or no press was for it
    FINISHED,    // Start from any place, or A on an IN_ORDER field's last place
    NEXT_FIELD,  // NextField (Tab, or a controller's Select) - the next row, where the screen has one
    BACKED_OUT,  // Escape (LeaveField) from any place, B where `entry` says, or Backspace in an empty field
};

// One frame with the cursor on `field`. What the keyboard typed (JoypadState::typed) is written first,
// so a frame that carries both a character and a press holds the character when the screen acts on the
// press. Then the first of these that was pressed: Start, NextField, a way out, a direction, A, B.
//
// Up and Down turn the picked place's wheel and Right and Left move the pick, all on the
// key repeat (keyRepeatFire, on GameFlowState::keyRepeatTimer): a press acts at once, a hold again after
// 23 frames and every 9 after that. A held direction is the rest of the frame's input.
//
// A turn cues TINK, and A moving an IN_ORDER field's pick cues CHANGE_SCREEN. Nothing else is cued: the
// cue for finishing or backing out is the screen's.
[[nodiscard]] TextFieldResult textFieldFrame(GameContext& game, TextField& field);

// Turn the picked place's wheel by `delta` steps, wrapping around the ring: positive is Up's way,
// negative Down's. A character the wheel lacks turns as the space does.
void turnTextField(TextField& field, int delta);

// Move the pick by `delta` places within the field. The first and last places are end stops: a move
// past either leaves the pick where it is. Returns whether the pick moved.
bool moveTextFieldPlace(TextField& field, int delta);

// A left click on `field`, which stands at `layout` (render/components/text_field.h). On one of the picked place's
// arrows, which are there while the field is `focused`, it turns that place as Up or Down does and cues TINK; on a
// place, it puts the pick there (pickTextFieldPlace). A click on neither does nothing. The screen decides whether the
// frame's click is the field's.
void clickTextField(GameContext& game, TextField& field, const render::TextFieldLayout& layout, bool focused);

// Put the pick on `place`, as a click there does. Past the end of what is written it goes to the first place after
// the text instead, so what is typed next goes on from it, and it never leaves the field.
void pickTextFieldPlace(TextField& field, int place);

// Write what the keyboard typed, in order (retropp::InputState::textEntered: UTF-8, each Backspace as
// '\b'). A letter is written in lowercase - the font draws capitals, host names are case-insensitive,
// and a password is compared lowercase on both copies. A character outside the field's wheel is
// dropped, and so is every byte of a multi-byte UTF-8 sequence. A kept character lands in the picked
// place and moves the pick on; on the last place it replaces that place's character and the pick
// stays.
//
// A '\b' clears the picked place when something is written in it, and otherwise clears the place before
// and moves the pick back to it, so holding Backspace from the end of the text clears all of it. On a
// blank first place with text after it, it does nothing. A '\b' in an empty field backs out: it ends the
// call, the rest of `typed` is dropped and the answer is true. Answers false otherwise.
bool typeIntoTextField(TextField& field, std::string_view typed);

// The field's value: its places up to the last one that is not a space, so a field with nothing
// written reads as empty. The view points into `field` and is valid while it is unchanged.
[[nodiscard]] std::string_view textFieldValue(const TextField& field);

}  // namespace kirpich::systems
