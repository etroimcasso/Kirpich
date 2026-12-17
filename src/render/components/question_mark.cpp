#include "render/components/question_mark.h"

#include <array>
#include <string>

#include "render/glyph_extras.h"  // the picture's four cells

namespace kirpich::render {

namespace {

// One quarter of the picture: its cell in the extras sheet, its name, and where it sits from the corner.
struct Quarter {
    std::uint16_t    cell;
    std::string_view name;
    int              dx;
    int              dy;
};

constexpr std::array kQuarters{
    Quarter{kQuestionTopLeftCell, "-tl", 0, 0},
    Quarter{kQuestionTopRightCell, "-tr", kGlyphExtraSide, 0},
    Quarter{kQuestionBottomLeftCell, "-bl", 0, kGlyphExtraSide},
    Quarter{kQuestionBottomRightCell, "-br", kGlyphExtraSide, kGlyphExtraSide},
};

}  // namespace

Sprites QuestionMark(std::string_view keyStem, int x, int y, const TileAtlas& atlas, std::uint8_t ramp) {
    const retropp::PaletteId palette = palettesFor(atlas, ramp).fontSprite;

    Sprites out;
    out.reserve(kQuarters.size());
    for (const Quarter& quarter : kQuarters) {
        out.push_back(retropp::Sprite{
            .key     = retropp::ObjectKey{std::string{keyStem} + std::string{quarter.name}},
            .x       = x + quarter.dx,
            .y       = y + quarter.dy,
            .atlas   = atlas.glyphExtras,
            .tile    = quarter.cell,
            .palette = palette,
        });
    }
    return out;
}

}  // namespace kirpich::render
