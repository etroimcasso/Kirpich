// The selector: its picture (src/render/components/selector.h) and its logic (src/systems/selector.h).
//
// Device-free: the picture is a pure function returning sprites, so the atlas here is a plain value with
// distinguishable handles, and the logic is pure state over the game aggregate. The selector is the port's own, so
// every asserted value comes from its stated contract.

#include <gtest/gtest.h>

#include <algorithm>
#include <cstdint>
#include <optional>
#include <string_view>

#include "data/sfx.h"
#include "render/components/glyphs.h"
#include "render/components/selector.h"
#include "render/tile_atlas.h"
#include "systems/game_context.h"
#include "systems/selector.h"

namespace {

using kirpich::SquareSfxId;
using kirpich::render::Selector;
using kirpich::render::SelectorLayout;
using kirpich::render::TileAtlas;
using kirpich::systems::GameContext;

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

constexpr SelectorLayout kLayout{.labelX = 24, .leftArrowX = 72, .valueX = 80, .rightArrowX = 144, .y = 48, .arrowZ = 30};

std::optional<retropp::Sprite> named(const kirpich::render::Sprites& sprites, std::string_view key) {
    const auto found = std::ranges::find_if(sprites, [key](const retropp::Sprite& s) { return s.key.value == key; });
    return found == sprites.end() ? std::nullopt : std::optional{*found};
}

}  // namespace

// The label and the option stand where the layout puts them, with an arrow on each side there is an option that way:
// none before the first, none after the last, both between.
TEST(Selector, DrawsAnArrowTowardEachOptionThatWay) {
    const auto middle = Selector(kLayout, "mode", "knockout", 1, 3, false, kAtlas, kRamp);
    const auto label  = kirpich::render::Glyphs("mode", 24, 48, 8, kAtlas, kRamp);
    const auto option = kirpich::render::Glyphs("knockout", 80, 48, 8, kAtlas, kRamp);
    EXPECT_EQ(middle.size(), label.size() + option.size() + 2);
    for (const retropp::Sprite& glyph : option) {
        const auto got = named(middle, glyph.key.value);
        ASSERT_TRUE(got) << glyph.key.value;
        EXPECT_EQ(got->x, glyph.x);
        EXPECT_EQ(got->tile, glyph.tile);
    }
    const auto left  = named(middle, "mode-left");
    const auto right = named(middle, "mode-right");
    ASSERT_TRUE(left && right);
    EXPECT_EQ(left->x, 72);
    EXPECT_EQ(right->x, 144);
    EXPECT_EQ(right->y, 48);
    EXPECT_EQ(right->z, 30);

    const auto first = Selector(kLayout, "mode", "series", 0, 3, false, kAtlas, kRamp);
    EXPECT_FALSE(named(first, "mode-left"));
    EXPECT_TRUE(named(first, "mode-right"));
    const auto last = Selector(kLayout, "mode", "endless", 2, 3, false, kAtlas, kRamp);
    EXPECT_TRUE(named(last, "mode-left"));
    EXPECT_FALSE(named(last, "mode-right"));
    const auto ofEleven = Selector(kLayout, "contrast", "5", 5, 11, false, kAtlas, kRamp);
    EXPECT_TRUE(named(ofEleven, "contrast-left") && named(ofEleven, "contrast-right")) << "any number of options";
}

// A locked selector is dimmed, label and option alike, with no arrows.
TEST(Selector, ALockedSelectorIsDimmedWithNoArrows) {
    const auto locked = Selector(kLayout, "tint", "on", 1, 2, true, kAtlas, kRamp);
    EXPECT_FALSE(named(locked, "tint-left"));
    EXPECT_FALSE(named(locked, "tint-right"));
    const auto dimmed = kirpich::render::DimGlyphs("tint", 24, 48, 8, kAtlas, kRamp);
    for (const retropp::Sprite& glyph : dimmed) {
        const auto got = named(locked, glyph.key.value);
        ASSERT_TRUE(got);
        EXPECT_EQ(got->palette, glyph.palette) << "dimmed";
    }
}

// An option drawn dimmed on its own is dimmed while the label and the arrows are drawn as they are.
TEST(Selector, AnOptionCanBeDimmedOnItsOwn) {
    const auto row = Selector(kLayout, "preset", "5", 4, 9, false, kAtlas, kRamp, /*optionDimmed=*/true);
    EXPECT_TRUE(named(row, "preset-left") && named(row, "preset-right")) << "it still steps";
    for (const retropp::Sprite& glyph : kirpich::render::DimGlyphs("5", 80, 48, 8, kAtlas, kRamp)) {
        const auto got = named(row, glyph.key.value);
        ASSERT_TRUE(got);
        EXPECT_EQ(got->palette, glyph.palette) << "the option dimmed";
    }
    for (const retropp::Sprite& glyph : kirpich::render::Glyphs("preset", 24, 48, 8, kAtlas, kRamp)) {
        const auto got = named(row, glyph.key.value);
        ASSERT_TRUE(got);
        EXPECT_EQ(got->palette, glyph.palette) << "the label in ink";
    }
}

// Left and Right step through the options with an end stop at each end that does nothing and says nothing.
TEST(Selector, AStepStopsAtEitherEnd) {
    using kirpich::systems::changeSelector;
    using kirpich::systems::selectorPress;
    GameContext game;
    int         index = 0;
    EXPECT_FALSE(changeSelector(game, index, 3, selectorPress(-1)));
    EXPECT_EQ(index, 0);
    EXPECT_NE(game.audioCues.square, SquareSfxId::TINK);
    EXPECT_TRUE(changeSelector(game, index, 3, selectorPress(+1)));
    EXPECT_EQ(index, 1);
    EXPECT_EQ(game.audioCues.square, SquareSfxId::TINK);
    EXPECT_TRUE(changeSelector(game, index, 3, selectorPress(+1)));
    game.audioCues = {};
    EXPECT_FALSE(changeSelector(game, index, 3, selectorPress(+1)));
    EXPECT_EQ(index, 2);
    EXPECT_NE(game.audioCues.square, SquareSfxId::TINK);
}

// A click on the words cycles to the next option, from the last back to the first; a selector of two gives its
// other option, and a selector of one has nothing to cycle to.
TEST(Selector, AClickOnTheWordsCyclesThroughTheOptions) {
    using kirpich::systems::changeSelector;
    using kirpich::systems::selectorClick;
    constexpr SelectorLayout layout{.labelX = 24, .leftArrowX = 104, .valueX = 120, .rightArrowX = 152, .y = 48};
    GameContext game;
    int         index = 0;
    EXPECT_TRUE(changeSelector(game, index, 3, selectorClick(layout, 24)));  // the label
    EXPECT_EQ(index, 1);
    EXPECT_EQ(game.audioCues.square, SquareSfxId::TINK);
    EXPECT_TRUE(changeSelector(game, index, 3, selectorClick(layout, 120)));  // the option
    EXPECT_TRUE(changeSelector(game, index, 3, selectorClick(layout, 0)));    // the row's left margin
    EXPECT_EQ(index, 0) << "the first after the last";
    int two = 1;
    EXPECT_TRUE(changeSelector(game, two, 2, selectorClick(layout, 130)));
    EXPECT_EQ(two, 0);
    int one = 0;
    game.audioCues = {};
    EXPECT_FALSE(changeSelector(game, one, 1, selectorClick(layout, 24)));
    EXPECT_EQ(one, 0);
    EXPECT_NE(game.audioCues.square, SquareSfxId::TINK) << "nothing to cycle to";
}

// A click on an arrow steps that way, as Left and Right do: the left arrow back, the right arrow on, and either
// one's column where its arrow is not drawn is that end's stop, changing nothing and saying nothing. Each arrow
// is its glyph's width; the pixel past it is the row's words again.
TEST(Selector, AClickOnAnArrowStepsThatWay) {
    using kirpich::render::selectorClickStep;
    using kirpich::systems::changeSelector;
    using kirpich::systems::selectorClick;
    constexpr SelectorLayout layout{.labelX = 24, .leftArrowX = 104, .valueX = 120, .rightArrowX = 152, .y = 48};
    static_assert(selectorClickStep(layout, 104) == -1 && selectorClickStep(layout, 111) == -1);
    static_assert(selectorClickStep(layout, 103) == 0 && selectorClickStep(layout, 112) == 0);
    static_assert(selectorClickStep(layout, 152) == +1 && selectorClickStep(layout, 159) == +1);
    static_assert(selectorClickStep(layout, 151) == 0 && selectorClickStep(layout, 160) == 0);

    GameContext game;
    int         index = 1;
    EXPECT_TRUE(changeSelector(game, index, 3, selectorClick(layout, 155)));
    EXPECT_EQ(index, 2);
    EXPECT_EQ(game.audioCues.square, SquareSfxId::TINK);
    game.audioCues = {};
    EXPECT_FALSE(changeSelector(game, index, 3, selectorClick(layout, 155))) << "the right arrow's column at the end";
    EXPECT_EQ(index, 2) << "a click there does not wrap";
    EXPECT_NE(game.audioCues.square, SquareSfxId::TINK);
    EXPECT_TRUE(changeSelector(game, index, 3, selectorClick(layout, 106)));
    EXPECT_TRUE(changeSelector(game, index, 3, selectorClick(layout, 106)));
    EXPECT_EQ(index, 0);
    EXPECT_FALSE(changeSelector(game, index, 3, selectorClick(layout, 106))) << "the left arrow's column at the start";
    EXPECT_EQ(index, 0);
}
