#include "render/components/text_field.h"

#include <cstddef>
#include <string>

#include "render/components/arrow.h"
#include "render/components/glyphs.h"

namespace kirpich::render {

namespace {

// The arrows stand above the glyphs inside the layer.
constexpr std::int32_t kArrowZ = 30;

struct Place {
    int x = 0;
    int y = 0;
};

Place placeAt(const TextFieldLayout& layout, int place) noexcept {
    return {.x = layout.x + (place % layout.placesPerLine) * kTextFieldGlyph,
            .y = layout.y + (place / layout.placesPerLine) * layout.lineGap};
}

Sprites placeGlyph(std::string_view glyph, Place at, TextFieldLook look, const TileAtlas& atlas,
                   std::uint8_t ramp) {
    switch (look) {
        case TextFieldLook::FOCUSED:
            return SelectedGlyphs(glyph, at.x, at.y, kTextFieldGlyph, atlas, ramp);
        case TextFieldLook::DIMMED:
            return DimGlyphs(glyph, at.x, at.y, kTextFieldGlyph, atlas, ramp);
        case TextFieldLook::PLAIN:
            break;
    }
    return Glyphs(glyph, at.x, at.y, kTextFieldGlyph, atlas, ramp);
}

}  // namespace

Sprites TextField(std::string_view key, const kirpich::systems::TextField& field,
                  const TextFieldLayout& layout, TextFieldLook look, bool blinkOn,
                  const TileAtlas& atlas, std::uint8_t ramp) {
    const bool             focused = look == TextFieldLook::FOCUSED;
    const std::string_view text{field.text.data(), field.limit};
    Sprites                out;
    const auto add = [&out](const Sprites& part) { out.insert(out.end(), part.begin(), part.end()); };

    for (std::size_t i = 0; i < text.size(); ++i) {
        // One place at a time, so the picked one can blink alone.
        if (focused && i == field.place && !blinkOn) {
            continue;
        }
        const std::string_view glyph = text[i] == ' ' ? layout.emptyPlace : text.substr(i, 1);
        add(placeGlyph(glyph, placeAt(layout, static_cast<int>(i)), look, atlas, ramp));
    }

    if (focused) {
        const Place       at = placeAt(layout, field.place);
        const std::string name{key};
        add(Arrow(name + "-up", at.x, at.y - kTextFieldArrowRise, ArrowDirection::UP, kArrowZ, atlas,
                  ramp));
        add(Arrow(name + "-down", at.x, at.y + kTextFieldArrowRise, ArrowDirection::DOWN, kArrowZ,
                  atlas, ramp));
    }
    return out;
}

}  // namespace kirpich::render
