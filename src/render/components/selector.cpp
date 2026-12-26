#include "render/components/selector.h"

#include <string>

#include "render/components/arrow.h"

namespace kirpich::render {

namespace {

constexpr int kGlyph = 8;

Sprites OptionGlyphs(std::string_view option, const SelectorLayout& layout, const SelectorLook& look,
                     const TileAtlas& atlas, std::uint8_t ramp) {
    const SelectorInk ink = look.locked ? SelectorInk::DIM : look.option;
    switch (ink) {
        case SelectorInk::DIM:
            return DimGlyphs(option, layout.valueX, layout.y, kGlyph, atlas, ramp, look.underline);
        case SelectorInk::SELECTED:
            return SelectedGlyphs(option, layout.valueX, layout.y, kGlyph, atlas, ramp, look.underline);
        case SelectorInk::INK:
            break;
    }
    return Glyphs(option, layout.valueX, layout.y, kGlyph, atlas, ramp, look.underline);
}

}  // namespace

Sprites Selector(const SelectorLayout& layout, std::string_view label, std::string_view option, int index, int count,
                 const SelectorLook& look, const TileAtlas& atlas, std::uint8_t ramp) {
    Sprites    out = look.locked ? DimGlyphs(label, layout.labelX, layout.labelY, kGlyph, atlas, ramp)
                                 : Glyphs(label, layout.labelX, layout.labelY, kGlyph, atlas, ramp);
    const auto add = [&out](const Sprites& part) { out.insert(out.end(), part.begin(), part.end()); };
    add(OptionGlyphs(option, layout, look, atlas, ramp));
    if (look.locked) {
        return out;
    }
    const std::string stem{look.key.empty() ? label : look.key};
    if (index > 0) {
        add(Arrow(stem + "-left", layout.leftArrowX, layout.y, ArrowDirection::LEFT, layout.arrowZ, atlas, ramp));
        if (layout.downArrow) {
            add(Arrow(stem + "-down", layout.downArrow->x, layout.downArrow->y, ArrowDirection::DOWN, layout.arrowZ,
                      atlas, ramp));
        }
    }
    if (index < count - 1) {
        add(Arrow(stem + "-right", layout.rightArrowX, layout.y, ArrowDirection::RIGHT, layout.arrowZ, atlas, ramp));
        if (layout.upArrow) {
            add(Arrow(stem + "-up", layout.upArrow->x, layout.upArrow->y, ArrowDirection::UP, layout.arrowZ, atlas,
                      ramp));
        }
    }
    return out;
}

}  // namespace kirpich::render
