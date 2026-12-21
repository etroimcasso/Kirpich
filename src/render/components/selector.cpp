#include "render/components/selector.h"

#include <string>

#include "render/components/arrow.h"
#include "render/components/glyphs.h"

namespace kirpich::render {

namespace {

constexpr int kGlyph = 8;

}  // namespace

Sprites Selector(const SelectorLayout& layout, std::string_view label, std::string_view option, int index, int count,
                 bool locked, const TileAtlas& atlas, std::uint8_t ramp, bool optionDimmed) {
    const int  y   = layout.y;
    Sprites    out = locked ? DimGlyphs(label, layout.labelX, y, kGlyph, atlas, ramp)
                            : Glyphs(label, layout.labelX, y, kGlyph, atlas, ramp);
    const auto add = [&out](const Sprites& part) { out.insert(out.end(), part.begin(), part.end()); };
    add(locked || optionDimmed ? DimGlyphs(option, layout.valueX, y, kGlyph, atlas, ramp)
               : Glyphs(option, layout.valueX, y, kGlyph, atlas, ramp));
    if (locked) {
        return out;
    }
    const std::string stem{label};
    if (index > 0) {
        add(Arrow(stem + "-left", layout.leftArrowX, y, ArrowDirection::LEFT, layout.arrowZ, atlas, ramp));
    }
    if (index < count - 1) {
        add(Arrow(stem + "-right", layout.rightArrowX, y, ArrowDirection::RIGHT, layout.arrowZ, atlas, ramp));
    }
    return out;
}

}  // namespace kirpich::render
