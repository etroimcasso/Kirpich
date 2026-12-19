// The selector row (src/render/components/selector_row.h): a label, a value and an arrow on each side the value
// can step, and where a click finds those arrows.
//
// Device-free: the picture is a pure function returning sprites, so the atlas here is a plain value with
// distinguishable handles. The row is the port's own, so every asserted value comes from its stated contract.

#include <gtest/gtest.h>

#include <algorithm>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

#include "render/components/glyphs.h"
#include "render/components/selector_row.h"
#include "render/tile_atlas.h"

namespace {

using kirpich::render::SelectorRow;
using kirpich::render::SelectorRowLayout;
using kirpich::render::selectorArrowAt;
using kirpich::render::TileAtlas;

constexpr std::uint8_t kRamp = 3;

TileAtlas makeAtlas() {
    TileAtlas atlas{
        .font             = static_cast<retropp::AtlasId>(11),
        .copyrightTitle   = static_cast<retropp::AtlasId>(22),
        .gameplay         = static_cast<retropp::AtlasId>(33),
        .multiplayerBuran = static_cast<retropp::AtlasId>(44),
        .glyphExtras      = static_cast<retropp::AtlasId>(55),
    };
    for (std::size_t ramp = 0; ramp < kirpich::render::kShadeRampCount; ++ramp) {
        auto&      set = atlas.palettes[ramp];
        const auto id  = [ramp](int kind) { return static_cast<retropp::PaletteId>(1000 * kind + static_cast<int>(ramp)); };
        set.font               = id(1);
        set.content            = id(2);
        set.fontDim            = id(3);
        set.fontSprite         = id(4);
        set.sprite0            = id(5);
        set.sprite1            = id(6);
        set.fontSpriteDim      = id(7);
        set.spriteDim          = id(8);
        set.fontSpriteSelected = id(9);
    }
    return atlas;
}

const TileAtlas kAtlas = makeAtlas();

constexpr SelectorRowLayout kLayout{.labelX = 24, .leftArrowX = 72, .valueX = 80, .rightArrowX = 144, .y = 48, .arrowZ = 30};

std::optional<retropp::Sprite> named(const kirpich::render::Sprites& sprites, std::string_view key) {
    const auto found =
        std::ranges::find_if(sprites, [key](const retropp::Sprite& s) { return s.key.value == key; });
    return found == sprites.end() ? std::nullopt : std::optional{*found};
}

}  // namespace

// The label and the value stand where the layout puts them, and an arrow on each side the value can step.
TEST(SelectorRow, DrawsItsLabelValueAndArrows) {
    const auto both = SelectorRow(kLayout, "mode", "knockout", true, true, false, kAtlas, kRamp);
    const auto label = kirpich::render::Glyphs("mode", 24, 48, 8, kAtlas, kRamp);
    const auto value = kirpich::render::Glyphs("knockout", 80, 48, 8, kAtlas, kRamp);
    for (const retropp::Sprite& glyph : label) {
        EXPECT_TRUE(named(both, glyph.key.value)) << glyph.key.value;
    }
    EXPECT_EQ(both.size(), label.size() + value.size() + 2);
    const auto left  = named(both, "mode-left");
    const auto right = named(both, "mode-right");
    ASSERT_TRUE(left && right);
    EXPECT_EQ(left->x, 72);
    EXPECT_EQ(right->x, 144);
    EXPECT_EQ(left->y, 48);
    EXPECT_EQ(right->z, 30);

    const auto first = SelectorRow(kLayout, "mode", "series", false, true, false, kAtlas, kRamp);
    EXPECT_FALSE(named(first, "mode-left")) << "nothing before the first value";
    EXPECT_TRUE(named(first, "mode-right"));
    const auto last = SelectorRow(kLayout, "mode", "endless", true, false, false, kAtlas, kRamp);
    EXPECT_TRUE(named(last, "mode-left"));
    EXPECT_FALSE(named(last, "mode-right")) << "nothing after the last value";
}

// A locked row draws dimmed, with no arrows.
TEST(SelectorRow, ALockedRowHasNoArrows) {
    const auto locked = SelectorRow(kLayout, "tint", "on", true, true, true, kAtlas, kRamp);
    EXPECT_FALSE(named(locked, "tint-left"));
    EXPECT_FALSE(named(locked, "tint-right"));
    kirpich::render::Sprites dimmed = kirpich::render::DimGlyphs("tint", 24, 48, 8, kAtlas, kRamp);
    const kirpich::render::Sprites value = kirpich::render::DimGlyphs("on", 80, 48, 8, kAtlas, kRamp);
    dimmed.insert(dimmed.end(), value.begin(), value.end());
    ASSERT_EQ(locked.size(), dimmed.size());
    for (std::size_t i = 0; i < locked.size(); ++i) {
        EXPECT_EQ(locked[i].key.value, dimmed[i].key.value);
        EXPECT_EQ(locked[i].palette, dimmed[i].palette) << "dimmed";
    }
}

// A click finds each arrow on its glyph, the row's margin above and below counting as on the line.
TEST(SelectorRow, AClickFindsItsArrows) {
    EXPECT_EQ(selectorArrowAt(kLayout, 72, 48), -1);
    EXPECT_EQ(selectorArrowAt(kLayout, 79, 55), -1);
    EXPECT_EQ(selectorArrowAt(kLayout, 144, 48), +1);
    EXPECT_EQ(selectorArrowAt(kLayout, 151, 55), +1);
    EXPECT_EQ(selectorArrowAt(kLayout, 80, 48), 0) << "the value";
    EXPECT_EQ(selectorArrowAt(kLayout, 152, 48), 0);
    EXPECT_EQ(selectorArrowAt(kLayout, 72, 47), 0) << "above the line, with no margin";
    EXPECT_EQ(selectorArrowAt(kLayout, 72, 44, 4), -1) << "inside a margin of four";
    EXPECT_EQ(selectorArrowAt(kLayout, 144, 59, 4), +1);
    EXPECT_EQ(selectorArrowAt(kLayout, 144, 60, 4), 0);
}
