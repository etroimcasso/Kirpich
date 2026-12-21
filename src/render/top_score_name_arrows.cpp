#include "render/top_score_name_arrows.h"

#include "render/components/arrow.h"

namespace kirpich::render {

namespace {

// Above the object buffer, as the heart indicator is, so no cursor the screen left there hides an
// arrow.
constexpr std::int32_t kArrowZ = 200;

}  // namespace

Sprites TopScoreNameArrows(bool here, std::uint8_t rank, std::uint8_t column, const TileAtlas& atlas,
                           std::uint8_t ramp) {
    if (!here) {
        return {};
    }
    const TextFieldLayout layout = topScoreNameLayout(rank);
    const int             x      = layout.x + static_cast<int>(column) * kTextFieldGlyph;
    Sprites               out    = Arrow("top-score-name-up", x, layout.y - kTextFieldArrowRise,
                                         ArrowDirection::UP, kArrowZ, atlas, ramp);
    const Sprites down = Arrow("top-score-name-down", x, layout.y + kTextFieldArrowRise,
                               ArrowDirection::DOWN, kArrowZ, atlas, ramp);
    out.insert(out.end(), down.begin(), down.end());
    return out;
}

}  // namespace kirpich::render
