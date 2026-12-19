#include "render/components/selector_row.h"

#include <string>

#include "render/components/arrow.h"
#include "render/components/glyphs.h"

namespace kirpich::render {

namespace {

constexpr int kGlyph = 8;

}  // namespace

Sprites SelectorRow(const SelectorRowLayout& layout, std::string_view label, std::string_view value, bool left,
                    bool right, bool locked, const TileAtlas& atlas, std::uint8_t ramp) {
    const int  y   = layout.y;
    Sprites    out = locked ? DimGlyphs(label, layout.labelX, y, kGlyph, atlas, ramp)
                            : Glyphs(label, layout.labelX, y, kGlyph, atlas, ramp);
    const auto add = [&out](const Sprites& part) { out.insert(out.end(), part.begin(), part.end()); };
    add(locked ? DimGlyphs(value, layout.valueX, y, kGlyph, atlas, ramp)
               : Glyphs(value, layout.valueX, y, kGlyph, atlas, ramp));
    if (locked) {
        return out;
    }
    const std::string stem{label};
    if (left) {
        add(Arrow(stem + "-left", layout.leftArrowX, y, ArrowDirection::LEFT, layout.arrowZ, atlas, ramp));
    }
    if (right) {
        add(Arrow(stem + "-right", layout.rightArrowX, y, ArrowDirection::RIGHT, layout.arrowZ, atlas, ramp));
    }
    return out;
}

}  // namespace kirpich::render
