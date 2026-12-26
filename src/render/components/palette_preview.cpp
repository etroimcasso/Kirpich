#include "render/components/palette_preview.h"

#include <cstddef>
#include <string>

#include "render/components/glyphs.h"
#include "render/components/piece_preview.h"
#include "render/components/selector.h"
#include "state/custom_rotations.h"  // kRotationLevelCount

namespace kirpich::render {

namespace {

constexpr int kGlyph = kPalettePreviewGlyph;

[[nodiscard]] int wordX(std::size_t i) noexcept {
    return palettePreviewWordX(kPalettePreviewWords[i].size());
}

[[nodiscard]] int wordY(std::size_t i) noexcept {
    return palettePreviewWordY(i);
}

}  // namespace

static_assert(kirpich::kRotationLevelCount <= 10, "a level's number is one digit, which the arrows abut");

Sprites PalettePreview(const TileAtlas& atlas, std::uint8_t ramp,
                       std::optional<std::uint8_t> level) {
    Sprites    out;
    const auto add = [&out](const Sprites& part) { out.insert(out.end(), part.begin(), part.end()); };
    add(SelectedGlyphs(kPalettePreviewWords[0], wordX(0), wordY(0), kGlyph, atlas, ramp));
    add(Glyphs(kPalettePreviewWords[1], wordX(1), wordY(1), kGlyph, atlas, ramp));
    add(DimGlyphs(kPalettePreviewWords[2], wordX(2), wordY(2), kGlyph, atlas, ramp));
    add(PiecePreview("preview-piece", atlas, ramp));
    if (level) {
        add(Selector(kPalettePreviewLevelLayout, kPalettePreviewLevelWord, std::to_string(*level), *level,
                     static_cast<int>(kirpich::kRotationLevelCount), {.key = "preview-level"}, atlas, ramp));
    }
    return out;
}

}  // namespace kirpich::render
