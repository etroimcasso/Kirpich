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
// (systems/text_field.h); the words around it are the screen's. Its layout also says what of it the mouse is over:
// one of its places, or one of the picked place's two arrows.

#include <cstdint>
#include <optional>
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

// The place of a field of `limit` places under a pixel of the screen, or nothing off them. A place is a glyph wide
// and its line's gap high, with half of what the gap leaves over above it and half below, so there is no dead space
// between two lines.
[[nodiscard]] constexpr std::optional<int> textFieldPlaceAt(const TextFieldLayout& layout, int limit, int x,
                                                            int y) noexcept {
    const int fromLeft = x - layout.x;
    const int fromTop  = y - (layout.y - (layout.lineGap - kTextFieldGlyph) / 2);
    if (fromLeft < 0 || fromTop < 0 || fromLeft >= layout.placesPerLine * kTextFieldGlyph) {
        return std::nullopt;
    }
    const int place = fromTop / layout.lineGap * layout.placesPerLine + fromLeft / kTextFieldGlyph;
    return place < limit ? std::optional{place} : std::nullopt;
}

// Which way the arrow under a pixel of the screen turns the picked `place`: 1 over the up arrow, -1 over the down
// one, and 0 over neither. Only a FOCUSED field has them.
[[nodiscard]] constexpr int textFieldArrowAt(const TextFieldLayout& layout, int place, int x, int y) noexcept {
    const int left = layout.x + (place % layout.placesPerLine) * kTextFieldGlyph;
    const int top  = layout.y + (place / layout.placesPerLine) * layout.lineGap;
    if (x < left || x >= left + kTextFieldGlyph) {
        return 0;
    }
    const auto over = [y](int arrowTop) { return y >= arrowTop && y < arrowTop + kTextFieldGlyph; };
    return over(top - kTextFieldArrowRise) ? 1 : over(top + kTextFieldArrowRise) ? -1 : 0;
}

enum class TextFieldLook : std::uint8_t { PLAIN, FOCUSED, DIMMED };

// The field's sprites, through the object palettes of `ramp`.
[[nodiscard]] Sprites TextField(std::string_view key, const kirpich::systems::TextField& field,
                                const TextFieldLayout& layout, TextFieldLook look, bool blinkOn,
                                const TileAtlas& atlas, std::uint8_t ramp);

}  // namespace kirpich::render
