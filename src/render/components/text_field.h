#pragma once

// A text field, as sprites: the one picture of a systems::TextField, whichever screen holds it.
//
// The field's places stand a glyph apart from its layout's (x, y), `placesPerLine` to a line, each line
// `lineGap` below the last. A place nothing is written in draws the layout's `emptyPlace`: an underscore
// where the field's length should show before anything is typed, or nothing, which still takes its
// place.
//
// It has three looks. FOCUSED is the field the cursor is on: drawn through the selected font palette
// (SelectedGlyphs), its picked place blinking - drawn only while `blinkOn` - with an up arrow over it
// and a down arrow under it, named `<key>-up` and `<key>-down`. PLAIN is a field the cursor is not on
// (Glyphs), and DIMMED one that takes no press (DimGlyphs); neither has arrows.
//
// It draws what it is handed. What the buttons and the keyboard do to a field is textFieldFrame
// (systems/text_field.h); the words around it are the screen's.

#include <cstdint>
#include <string_view>

#include "render/tile_atlas.h"
#include "render/types.h"
#include "systems/text_field.h"

namespace kirpich::render {

// A place's side, and how far the arrows stand above and below the picked place.
inline constexpr int kTextFieldGlyph     = 8;
inline constexpr int kTextFieldArrowRise = 8;

// What an empty place shows in a field whose length should show before anything is typed. Two side by
// side stand apart.
inline constexpr std::string_view kTextFieldUnderscore = "_";

// Where a screen puts a field, in viewport pixels, and what its empty places show. A field of one line
// leaves `lineGap` out; on more, a gap of two glyphs leaves room between the lines for the arrows.
struct TextFieldLayout {
    int              x             = 0;
    int              y             = 0;
    int              placesPerLine = static_cast<int>(kirpich::systems::kTextFieldCapacity);
    int              lineGap       = 2 * kTextFieldGlyph;
    std::string_view emptyPlace    = " ";
};

enum class TextFieldLook : std::uint8_t { PLAIN, FOCUSED, DIMMED };

// The field's sprites, through the object palettes of `ramp`.
[[nodiscard]] Sprites TextField(std::string_view key, const kirpich::systems::TextField& field,
                                const TextFieldLayout& layout, TextFieldLook look, bool blinkOn,
                                const TileAtlas& atlas, std::uint8_t ramp);

}  // namespace kirpich::render
