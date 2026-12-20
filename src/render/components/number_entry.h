#pragma once

// A number entry, as sprites: the one picture of a systems::NumberEntry, whichever screen holds it.
//
// The value's digits stand a glyph apart from its layout's (x, y), every place of the entry drawn, zeros
// before the value. It has three looks. FOCUSED is an entry being entered: its digits through the selected
// font palette (SelectedGlyphs), a left arrow a glyph before them while the pick can move left and a right
// arrow just after them while it can move right, and an up arrow over the picked digit and a down arrow
// under it, kNumberEntryArrowRise from it, while a step that way changes the value. The arrows are named
// `<key>-left`, `<key>-right`, `<key>-up` and `<key>-down`. No place blinks: the selected ink says the value
// is entered and the arrows say which place is picked. PLAIN is an entry not entered (Glyphs), and DIMMED one
// that takes no press (DimGlyphs); neither has arrows.
//
// It draws what it is handed. What the buttons, the keyboard and the mouse do to an entry is
// numberEntryFrame and clickNumberEntry (systems/number_entry.h); the words around it are the screen's. Its
// layout also says what of it the mouse is over (numberEntryHit).

#include <cstdint>
#include <optional>
#include <string_view>

#include "render/tile_atlas.h"
#include "render/types.h"
#include "systems/number_entry.h"

namespace kirpich::render {

// A digit's side, and how far the up and down arrows stand above and below the picked digit.
inline constexpr int kNumberEntryGlyph     = 8;
inline constexpr int kNumberEntryArrowRise = 8;

// Where a screen puts an entry: its first digit's top-left corner, in viewport pixels.
struct NumberEntryLayout {
    int x = 0;
    int y = 0;
};

enum class NumberEntryLook : std::uint8_t { PLAIN, FOCUSED, DIMMED };

// A part of an entered entry the mouse can be over.
enum class NumberEntryPart : std::uint8_t { DIGIT, UP_ARROW, DOWN_ARROW, LEFT_ARROW, RIGHT_ARROW };

struct NumberEntryHit {
    NumberEntryPart part  = NumberEntryPart::DIGIT;
    int             digit = 0;  // the place, 0 the leftmost, when `part` is DIGIT

    friend constexpr bool operator==(const NumberEntryHit&, const NumberEntryHit&) = default;
};

// What of an entered entry standing at `layout` is under a pixel of the screen: one of its digits, or one of
// the four arrows where the FOCUSED picture draws it. Nothing off them. Each part is a glyph square.
[[nodiscard]] std::optional<NumberEntryHit> numberEntryHit(const NumberEntryLayout&          layout,
                                                           const kirpich::systems::NumberEntry& entry,
                                                           int x, int y) noexcept;

// The entry's sprites, through the object palettes of `ramp`.
[[nodiscard]] Sprites NumberEntry(std::string_view key, const kirpich::systems::NumberEntry& entry,
                                  NumberEntryLayout layout, NumberEntryLook look, const TileAtlas& atlas,
                                  std::uint8_t ramp);

}  // namespace kirpich::render
