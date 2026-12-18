#pragma once

// A number the pad, the keyboard and the mouse enter together: one value held to a range, shown in every
// place the range needs, one place picked out.
//
// A screen opens an entry (openNumberEntry) with the value it starts from, the lowest and highest values it
// takes and how many places it shows; gives it the frame while it is entered (numberEntryFrame), which reads
// the buttons and the typed digits and answers what the screen should do next; hands it the frame's click
// (clickNumberEntry); and reads `value` back. The palette editor's channels are entries.
//
// Up and Down step the value by the picked place - a hundred on the hundreds, ten on the tens - and Left and
// Right move the pick. A step past either end of the range stops at that end, and a step that would change
// nothing is an end stop: it cues nothing, and the picture draws no arrow for it. A typed digit replaces the
// picked place's digit and moves the pick on.
//
// The entry draws nothing and names no drawing type; its picture is the NumberEntry component
// (render/components/number_entry.h). It is plain data, so a screen keeps one in its own state and a test
// builds one directly.
//
// While an entry is entered the host declares text input (textFieldFocused, systems/text_input.h), so the
// digit keys type rather than act, and the keyboard acts with Enter, Tab, Escape and the arrows.

#include <array>
#include <cstddef>
#include <cstdint>
#include <string_view>

namespace kirpich::render {
struct NumberEntryLayout;
}

namespace kirpich::systems {

struct GameContext;

// The fewest and the most places an entry shows.
inline constexpr std::uint8_t kNumberEntryMinPlaces = 2;
inline constexpr std::uint8_t kNumberEntryMaxPlaces = 5;

struct NumberEntry {
    // The value, always inside [low, high].
    std::uint32_t value = 0;
    std::uint32_t low   = 0;
    std::uint32_t high  = 0;

    // How many places the value is shown in, zeros before it, and the picked one, 0 the leftmost. The highest
    // value fits in `places` digits.
    std::uint8_t places = kNumberEntryMinPlaces;
    std::uint8_t place  = 0;

    // The value when the entry was opened, which RESTORED puts back.
    std::uint32_t valueOnEntry = 0;

    friend constexpr bool operator==(const NumberEntry&, const NumberEntry&) = default;
};

// Set every field: `value` held to [low, high] and recorded as the value on entry, `places` held to
// kNumberEntryMinPlaces-kNumberEntryMaxPlaces, and the pick on the leftmost place. `high` must fit in
// `places` digits and be no lower than `low`.
void openNumberEntry(NumberEntry& entry, std::uint32_t value, std::uint32_t low, std::uint32_t high,
                     std::uint8_t places);

// The value as `places` digits, zeros before it: 4 in three places reads `004`. Fixed storage, so reading it
// every frame allocates nothing.
struct NumberEntryDigits {
    std::array<char, kNumberEntryMaxPlaces> digits{};
    std::uint8_t                            size = 0;

    [[nodiscard]] constexpr std::string_view text() const noexcept { return {digits.data(), size}; }
};
[[nodiscard]] NumberEntryDigits numberEntryText(const NumberEntry& entry) noexcept;

// What one step adds or takes away at the picked place: ten to the power of the places right of it.
[[nodiscard]] std::uint32_t placeStep(const NumberEntry& entry) noexcept;

// What a step of `delta` (+1 up, -1 down) at the picked place makes of the value, held to [low, high]. A
// result equal to `value` is an end stop. The frame, a click on an arrow and the picture's arrows all ask
// this.
[[nodiscard]] std::uint32_t steppedNumber(const NumberEntry& entry, int delta) noexcept;

// Whether the pick can move by `delta` places: the first and last places are end stops.
[[nodiscard]] bool numberPlaceCanMove(const NumberEntry& entry, int delta) noexcept;

// Move the pick by `delta` places, stopping at the first and the last. Answers whether it moved.
bool moveNumberPlace(NumberEntry& entry, int delta);

// Write what the keyboard typed, in order (JoypadState::typed). A digit replaces the picked place's digit -
// the value with that digit in that place, then held to the range - and moves the pick one place right,
// staying on the last place. Every other character, Backspace included, is dropped. Answers whether the
// value changed.
bool typeIntoNumberEntry(NumberEntry& entry, std::string_view typed);

// What a frame on an entered entry asks of its screen.
enum class NumberEntryResult : std::uint8_t {
    EDITING,     // nothing: the entry took the frame, or no press was for it
    KEPT,        // Confirm or Start: the value stands
    RESTORED,    // Back or LeaveField (Escape): the value is back to `valueOnEntry`
    NEXT_FIELD,  // NextField (Tab): the value stands, and the screen moves on where it has somewhere to go
};

// One frame of an entered entry. What the keyboard typed is written first. Then Up, then Down, on the key
// repeat (keyRepeatFire, on GameFlowState::keyRepeatTimer): a press steps at once, a hold again after 23
// frames and every 9 after that, and a held direction is the whole frame's input. Then the first of these
// that was pressed: Confirm or Start (KEPT), Back or LeaveField (RESTORED, `value` set back to
// `valueOnEntry`), NextField (NEXT_FIELD), MenuLeft and MenuRight (the pick moved).
//
// A typed digit, a step and a move of the pick each cue TINK when they change something. Nothing else is
// cued: the cue for keeping or restoring is the screen's. The screen resets GameFlowState::keyRepeatTimer
// when it opens the entry, so the first press steps at once.
[[nodiscard]] NumberEntryResult numberEntryFrame(GameContext& game, NumberEntry& entry);

// The frame's left click, on an entered entry standing at `layout` (render/components/number_entry.h). On
// the up or down arrow it steps the value as Up or Down does, cueing TINK when it changes; on the left or
// right arrow it moves the pick, cueing TINK; on a digit it picks that place. Answers whether the click was
// on the entry at all. The screen decides whether the frame's click is the entry's.
bool clickNumberEntry(GameContext& game, NumberEntry& entry, const render::NumberEntryLayout& layout);

}  // namespace kirpich::systems
