#include "render/screens/dmg_screen/selector_row.h"

#include <string>

#include "render/components/arrow.h"
#include "render/components/glyphs.h"
#include "render/screens/dmg_screen/layout.h"

namespace kirpich::render {

using namespace dmg_screen;

Sprites SelectorRow(kirpich::DmgScreenRow row, std::string_view label, std::string_view value,
                    bool left, bool right, bool locked, const TileAtlas& atlas,
                    std::uint8_t ramp) {
    const int y = rowY(row);

    Sprites    out = locked ? DimGlyphs(label, kLabelX, y, kGlyph, atlas, ramp)
                            : Glyphs(label, kLabelX, y, kGlyph, atlas, ramp);
    const auto add = [&out](const Sprites& part) { out.insert(out.end(), part.begin(), part.end()); };
    add(locked ? DimGlyphs(value, kValueX, y, kGlyph, atlas, ramp)
               : Glyphs(value, kValueX, y, kGlyph, atlas, ramp));
    if (locked) {
        return out;
    }
    const std::string stem{label};
    if (left) {
        add(Arrow(stem + "-left", kLeftArrowX, y, ArrowDirection::LEFT, kArrowZ, atlas, ramp));
    }
    if (right) {
        add(Arrow(stem + "-right", kRightArrowX, y, ArrowDirection::RIGHT, kArrowZ, atlas, ramp));
    }
    return out;
}

}  // namespace kirpich::render
