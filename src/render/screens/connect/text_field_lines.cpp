#include "render/screens/connect/text_field_lines.h"

#include <string>

#include "render/components/arrow.h"
#include "render/components/glyphs.h"
#include "render/screens/connect/layout.h"

namespace kirpich::render {

using namespace connect;

namespace {

// What a place nothing is written in shows: the underscore Glyphs draws from the extras sheet.
constexpr std::string_view kEmptyPlace = "_";

}  // namespace

FieldPlace textFieldPlaceAt(int x, int y, int placesPerLine, int place) noexcept {
    return {.x = x + (place % placesPerLine) * kGlyph, .y = y + (place / placesPerLine) * kFieldLineGap};
}

Sprites TextFieldLines(std::string_view keyStem, const kirpich::systems::TextField& field, int x,
                       int y, int placesPerLine, bool focused, bool locked, bool blinkOn,
                       const TileAtlas& atlas, std::uint8_t ramp) {
    Sprites    out;
    const auto add = [&out](const Sprites& part) { out.insert(out.end(), part.begin(), part.end()); };

    for (int i = 0; i < static_cast<int>(field.limit); ++i) {
        if (focused && i == field.place && !blinkOn) {
            continue;
        }
        const FieldPlace       at = textFieldPlaceAt(x, y, placesPerLine, i);
        const char             c  = field.text[static_cast<std::size_t>(i)];
        const std::string_view glyph =
            c == ' ' ? kEmptyPlace : std::string_view(&field.text[static_cast<std::size_t>(i)], 1);
        if (focused) {
            add(SelectedGlyphs(glyph, at.x, at.y, kGlyph, atlas, ramp));
        } else if (locked) {
            add(DimGlyphs(glyph, at.x, at.y, kGlyph, atlas, ramp));
        } else {
            add(Glyphs(glyph, at.x, at.y, kGlyph, atlas, ramp));
        }
    }

    if (focused) {
        const FieldPlace  at   = textFieldPlaceAt(x, y, placesPerLine, field.place);
        const std::string stem = "connect-field-" + std::string{keyStem};
        add(Arrow(stem + "-up", at.x, at.y - kFieldArrowRise, ArrowDirection::UP, kArrowZ, atlas, ramp));
        add(Arrow(stem + "-down", at.x, at.y + kFieldArrowRise, ArrowDirection::DOWN, kArrowZ, atlas,
                  ramp));
    }
    return out;
}

}  // namespace kirpich::render
