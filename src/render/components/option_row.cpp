#include "render/components/option_row.h"

#include <string>

#include "render/components/arrow.h"
#include "render/components/glyphs.h"
#include "render/components/scroller_arrows.h"

namespace kirpich::render {

Sprites OptionRow(std::string_view label, std::string_view value, std::size_t line, bool left,
                  bool right, const TileAtlas& atlas, std::uint8_t ramp) {
    const int y = optionPixels(line);

    Sprites    out  = Glyphs(label, optionPixels(systems::kLabelCol), y, kOptionCell, atlas, ramp);
    const auto add  = [&out](const Sprites& part) { out.insert(out.end(), part.begin(), part.end()); };

    add(Glyphs(value, optionPixels(systems::kOptionValueCol), y, kOptionCell, atlas, ramp));
    add(ScrollerArrows(line, left, right, atlas, ramp));
    return out;
}

Sprites DimOptionRow(std::string_view label, std::string_view value, std::size_t line,
                     const TileAtlas& atlas, std::uint8_t ramp) {
    const int y = optionPixels(line);

    Sprites    out = DimGlyphs(label, optionPixels(systems::kLabelCol), y, kOptionCell, atlas, ramp);
    const auto add = [&out](const Sprites& part) { out.insert(out.end(), part.begin(), part.end()); };

    add(DimGlyphs(value, optionPixels(systems::kOptionValueCol), y, kOptionCell, atlas, ramp));
    return out;
}

Sprites WideOptionRow(std::string_view label, std::string_view value, std::size_t line, bool left,
                      bool right, const TileAtlas& atlas, std::uint8_t ramp) {
    const int         y    = optionPixels(line);
    const std::string stem = "scroller-" + std::to_string(line);

    Sprites    out = Glyphs(label, optionPixels(systems::kLabelCol), y, kOptionCell, atlas, ramp);
    const auto add = [&out](const Sprites& part) { out.insert(out.end(), part.begin(), part.end()); };

    add(Glyphs(value, optionPixels(systems::kWideOptionValueCol), y, kOptionCell, atlas, ramp));
    if (left) {
        add(Arrow(stem + "-left", optionPixels(systems::kWideOptionLeftArrowCol), y,
                  ArrowDirection::LEFT, /*z=*/0, atlas, ramp));
    }
    if (right) {
        add(Arrow(stem + "-right", optionPixels(systems::kOptionRightArrowCol), y,
                  ArrowDirection::RIGHT, /*z=*/0, atlas, ramp));
    }
    return out;
}

Sprites DimWideOptionRow(std::string_view label, std::string_view value, std::size_t line,
                         const TileAtlas& atlas, std::uint8_t ramp) {
    const int y = optionPixels(line);

    Sprites    out = DimGlyphs(label, optionPixels(systems::kLabelCol), y, kOptionCell, atlas, ramp);
    const auto add = [&out](const Sprites& part) { out.insert(out.end(), part.begin(), part.end()); };

    add(DimGlyphs(value, optionPixels(systems::kWideOptionValueCol), y, kOptionCell, atlas, ramp));
    return out;
}

}  // namespace kirpich::render
