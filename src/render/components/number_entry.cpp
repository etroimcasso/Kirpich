#include "render/components/number_entry.h"

#include <string>

#include "render/components/arrow.h"
#include "render/components/glyphs.h"

namespace kirpich::render {

namespace {

// The arrows stand above the glyphs inside the layer.
constexpr std::int32_t kArrowZ = 30;

bool canStep(const kirpich::systems::NumberEntry& entry, int delta) noexcept {
    return kirpich::systems::steppedNumber(entry, delta) != entry.value;
}

bool inSquare(int x, int y, int left, int top) noexcept {
    return x >= left && x < left + kNumberEntryGlyph && y >= top && y < top + kNumberEntryGlyph;
}

int digitX(const NumberEntryLayout& layout, int place) noexcept {
    return layout.x + place * kNumberEntryGlyph;
}

}  // namespace

std::optional<NumberEntryHit> numberEntryHit(const NumberEntryLayout&            layout,
                                             const kirpich::systems::NumberEntry& entry,
                                             int x, int y) noexcept {
    const int picked = digitX(layout, entry.place);
    if (canStep(entry, +1) && inSquare(x, y, picked, layout.y - kNumberEntryArrowRise)) {
        return NumberEntryHit{.part = NumberEntryPart::UP_ARROW};
    }
    if (canStep(entry, -1) && inSquare(x, y, picked, layout.y + kNumberEntryArrowRise)) {
        return NumberEntryHit{.part = NumberEntryPart::DOWN_ARROW};
    }
    if (kirpich::systems::numberPlaceCanMove(entry, -1) &&
        inSquare(x, y, layout.x - kNumberEntryGlyph, layout.y)) {
        return NumberEntryHit{.part = NumberEntryPart::LEFT_ARROW};
    }
    if (kirpich::systems::numberPlaceCanMove(entry, +1) &&
        inSquare(x, y, digitX(layout, entry.places), layout.y)) {
        return NumberEntryHit{.part = NumberEntryPart::RIGHT_ARROW};
    }
    for (int place = 0; place < static_cast<int>(entry.places); ++place) {
        if (inSquare(x, y, digitX(layout, place), layout.y)) {
            return NumberEntryHit{.part = NumberEntryPart::DIGIT, .digit = place};
        }
    }
    return std::nullopt;
}

Sprites NumberEntry(std::string_view key, const kirpich::systems::NumberEntry& entry, NumberEntryLayout layout,
                    NumberEntryLook look, const TileAtlas& atlas, std::uint8_t ramp) {
    const kirpich::systems::NumberEntryDigits digits = kirpich::systems::numberEntryText(entry);
    switch (look) {
        case NumberEntryLook::PLAIN:
            return Glyphs(digits.text(), layout.x, layout.y, kNumberEntryGlyph, atlas, ramp);
        case NumberEntryLook::DIMMED:
            return DimGlyphs(digits.text(), layout.x, layout.y, kNumberEntryGlyph, atlas, ramp);
        case NumberEntryLook::FOCUSED:
            break;
    }

    Sprites    out = SelectedGlyphs(digits.text(), layout.x, layout.y, kNumberEntryGlyph, atlas, ramp);
    const auto add = [&out](const Sprites& part) { out.insert(out.end(), part.begin(), part.end()); };
    const std::string name{key};
    const int         picked = digitX(layout, entry.place);
    if (kirpich::systems::numberPlaceCanMove(entry, -1)) {
        add(Arrow(name + "-left", layout.x - kNumberEntryGlyph, layout.y, ArrowDirection::LEFT, kArrowZ,
                  atlas, ramp));
    }
    if (kirpich::systems::numberPlaceCanMove(entry, +1)) {
        add(Arrow(name + "-right", digitX(layout, entry.places), layout.y, ArrowDirection::RIGHT, kArrowZ,
                  atlas, ramp));
    }
    if (canStep(entry, +1)) {
        add(Arrow(name + "-up", picked, layout.y - kNumberEntryArrowRise, ArrowDirection::UP, kArrowZ, atlas,
                  ramp));
    }
    if (canStep(entry, -1)) {
        add(Arrow(name + "-down", picked, layout.y + kNumberEntryArrowRise, ArrowDirection::DOWN, kArrowZ,
                  atlas, ramp));
    }
    return out;
}

}  // namespace kirpich::render
