#include "render/components/page_arrows.h"

#include <string>

#include "render/components/arrow.h"

namespace kirpich::render {

Sprites PageArrows(std::string_view keyStem, bool up, bool down, const TileAtlas& atlas,
                   std::uint8_t ramp) {
    const std::string stem{keyStem};
    Sprites           out;
    if (up) {
        const Sprites arrow =
            Arrow(stem + "-up", kPageArrowX, kPageUpArrowY, ArrowDirection::UP, kPageArrowZ, atlas, ramp);
        out.insert(out.end(), arrow.begin(), arrow.end());
    }
    if (down) {
        const Sprites arrow =
            Arrow(stem + "-down", kPageArrowX, kPageDownArrowY, ArrowDirection::DOWN, kPageArrowZ, atlas, ramp);
        out.insert(out.end(), arrow.begin(), arrow.end());
    }
    return out;
}

}  // namespace kirpich::render
