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
using kirpich::render::SelectorInk;
using kirpich::render::SelectorLayout;
using kirpich::render::SelectorLook;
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
    const auto middle = Selector(kLayout, "mode", "knockout", 1, 3, {}, kAtlas, kRamp);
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

    const auto first = Selector(kLayout, "mode", "series", 0, 3, {}, kAtlas, kRamp);
    EXPECT_FALSE(named(first, "mode-left"));
    EXPECT_TRUE(named(first, "mode-right"));
    const auto last = Selector(kLayout, "mode", "endless", 2, 3, {}, kAtlas, kRamp);
    EXPECT_TRUE(named(last, "mode-left"));
    EXPECT_FALSE(named(last, "mode-right"));
    const auto ofEleven = Selector(kLayout, "contrast", "5", 5, 11, {}, kAtlas, kRamp);
    EXPECT_TRUE(named(ofEleven, "contrast-left") && named(ofEleven, "contrast-right")) << "any number of options";
}

// A locked selector is dimmed, label and option alike, with no arrows.
TEST(Selector, ALockedSelectorIsDimmedWithNoArrows) {
    const auto locked = Selector(kLayout, "tint", "on", 1, 2, {.locked = true}, kAtlas, kRamp);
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
    const auto row = Selector(kLayout, "preset", "5", 4, 9, {.option = SelectorInk::DIM}, kAtlas, kRamp);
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

// The option takes the ink the look names - the font's, dimmed or selected - and the label stays in ink; locked,
// the option is dimmed whatever the look names.
TEST(Selector, TheOptionTakesTheInkTheLookNames) {
    struct Case {
        SelectorLook          look;
        kirpich::render::Sprites expected;
    };
    for (const Case& c : {Case{{}, kirpich::render::Glyphs("on", 80, 48, 8, kAtlas, kRamp)},
                          Case{{.option = SelectorInk::DIM}, kirpich::render::DimGlyphs("on", 80, 48, 8, kAtlas, kRamp)},
                          Case{{.option = SelectorInk::SELECTED},
                               kirpich::render::SelectedGlyphs("on", 80, 48, 8, kAtlas, kRamp)},
                          Case{{.locked = true, .option = SelectorInk::SELECTED},
                               kirpich::render::DimGlyphs("on", 80, 48, 8, kAtlas, kRamp)}}) {
        const auto row = Selector(kLayout, "tint", "on", 0, 2, c.look, kAtlas, kRamp);
        for (const retropp::Sprite& glyph : c.expected) {
            const auto got = named(row, glyph.key.value);
            ASSERT_TRUE(got);
            EXPECT_EQ(got->palette, glyph.palette) << static_cast<int>(c.look.option) << " locked " << c.look.locked;
        }
    }
    const auto selected = Selector(kLayout, "tint", "on", 0, 2, {.option = SelectorInk::SELECTED}, kAtlas, kRamp);
    for (const retropp::Sprite& glyph : kirpich::render::Glyphs("tint", 24, 48, 8, kAtlas, kRamp)) {
        const auto got = named(selected, glyph.key.value);
        ASSERT_TRUE(got);
        EXPECT_EQ(got->palette, glyph.palette) << "the label in ink";
    }
}

// The label stands on its own line when the layout gives it one; the option and the arrows stay on the option's.
TEST(Selector, TheLabelCanStandOnALineOfItsOwn) {
    constexpr SelectorLayout twoLines{
        .labelX = 24, .leftArrowX = 72, .valueX = 80, .rightArrowX = 144, .y = 92, .arrowZ = 30, .labelY = 80};
    static_assert(kLayout.labelY == kLayout.y, "the label is on the option's line unless given");
    const auto row = Selector(twoLines, "hide my 1p stats", "on", 1, 2, {}, kAtlas, kRamp);
    for (const retropp::Sprite& glyph : kirpich::render::Glyphs("hide my 1p stats", 24, 80, 8, kAtlas, kRamp)) {
        const auto got = named(row, glyph.key.value);
        ASSERT_TRUE(got) << glyph.key.value;
        EXPECT_EQ(got->y, 80);
    }
    for (const retropp::Sprite& glyph : kirpich::render::Glyphs("on", 80, 92, 8, kAtlas, kRamp)) {
        const auto got = named(row, glyph.key.value);
        ASSERT_TRUE(got) << glyph.key.value;
        EXPECT_EQ(got->y, 92);
    }
    const auto left = named(row, "hide my 1p stats-left");
    ASSERT_TRUE(left);
    EXPECT_EQ(left->y, 92);
}

// The look's key names the arrows in the label's place, and a selector with no label draws the option and its
// arrows alone.
TEST(Selector, TheKeyNamesTheArrows) {
    const auto keyed = Selector(kLayout, "mode", "knockout", 1, 3, {.key = "room-mode"}, kAtlas, kRamp);
    EXPECT_TRUE(named(keyed, "room-mode-left") && named(keyed, "room-mode-right"));
    EXPECT_FALSE(named(keyed, "mode-left") || named(keyed, "mode-right"));

    const auto bare   = Selector(kLayout, "", "knockout", 1, 3, {.key = "page"}, kAtlas, kRamp);
    const auto option = kirpich::render::Glyphs("knockout", 80, 48, 8, kAtlas, kRamp);
    EXPECT_EQ(bare.size(), option.size() + 2) << "the option and the two arrows, no label";
    EXPECT_TRUE(named(bare, "page-left") && named(bare, "page-right"));
}

// The look's underline is drawn under the option, as Glyphs draws one, and never under the label.
TEST(Selector, TheOptionCanBeUnderlined) {
    const kirpich::render::GlyphUnderline line{.offset = {.y = 1}};
    const auto row      = Selector(kLayout, "mode", "series", 0, 3, {.underline = line}, kAtlas, kRamp);
    const auto expected = kirpich::render::Glyphs("series", 80, 48, 8, kAtlas, kRamp, line);
    for (const retropp::Sprite& sprite : expected) {
        const auto got = named(row, sprite.key.value);
        ASSERT_TRUE(got) << sprite.key.value;
        EXPECT_EQ(got->x, sprite.x);
        EXPECT_EQ(got->y, sprite.y);
    }
    const auto plain = Selector(kLayout, "mode", "series", 0, 3, {}, kAtlas, kRamp);
    EXPECT_EQ(row.size(), plain.size() + (expected.size() - kirpich::render::Glyphs("series", 80, 48, 8, kAtlas, kRamp).size()))
        << "the underline's tiles and nothing else";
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

// A layout's up arrow is drawn exactly when the right arrow is and its down arrow exactly when the left arrow is, at
// the places the layout gives them, turned up and down, named by the key; a layout with neither draws neither.
TEST(Selector, TheUpAndDownArrowsStandWithTheirTwins) {
    using kirpich::render::SelectorArrowSpot;
    constexpr SelectorLayout fourWays{.labelX      = 48,
                                      .leftArrowX  = 88,
                                      .valueX      = 96,
                                      .rightArrowX = 104,
                                      .y           = 128,
                                      .arrowZ      = 30,
                                      .upArrow     = SelectorArrowSpot{.x = 96, .y = 120},
                                      .downArrow   = SelectorArrowSpot{.x = 96, .y = 136}};
    for (int index = 0; index < 10; ++index) {
        const auto row  = Selector(fourWays, "level", "5", index, 10, {.key = "item"}, kAtlas, kRamp);
        const auto up   = named(row, "item-up");
        const auto down = named(row, "item-down");
        EXPECT_EQ(up.has_value(), named(row, "item-right").has_value()) << index;
        EXPECT_EQ(down.has_value(), named(row, "item-left").has_value()) << index;
        EXPECT_EQ(up.has_value(), index < 9) << index;
        EXPECT_EQ(down.has_value(), index > 0) << index;
        if (up) {
            EXPECT_EQ(up->x, 96);
            EXPECT_EQ(up->y, 120);
            EXPECT_EQ(up->z, 30);
            EXPECT_EQ(up->rotation, retropp::Rotation::Rot270);
        }
        if (down) {
            EXPECT_EQ(down->x, 96);
            EXPECT_EQ(down->y, 136);
            EXPECT_EQ(down->rotation, retropp::Rotation::Rot90);
        }
    }
    const auto locked = Selector(fourWays, "level", "5", 5, 10, {.locked = true, .key = "item"}, kAtlas, kRamp);
    EXPECT_FALSE(named(locked, "item-up") || named(locked, "item-down")) << "a locked selector draws no arrows";
    const auto plain = Selector(kLayout, "level", "5", 5, 10, {.key = "item"}, kAtlas, kRamp);
    EXPECT_FALSE(named(plain, "item-up") || named(plain, "item-down")) << "a layout with neither";
}

// selectorArrowAt finds the up arrow's glyph square as +1 and the down arrow's as -1, whether or not the arrow is
// drawn, and answers 0 off them and on a layout with neither.
TEST(Selector, TheMouseFindsTheUpAndDownArrowsOnTheirSquares) {
    using kirpich::render::SelectorArrowSpot;
    using kirpich::render::selectorArrowAt;
    constexpr SelectorLayout fourWays{.labelX      = 16,
                                      .leftArrowX  = 32,
                                      .valueX      = 40,
                                      .rightArrowX = 64,
                                      .y           = 68,
                                      .upArrow     = SelectorArrowSpot{.x = 48, .y = 60},
                                      .downArrow   = SelectorArrowSpot{.x = 48, .y = 75}};
    static_assert(selectorArrowAt(fourWays, 48, 60) == +1 && selectorArrowAt(fourWays, 55, 67) == +1);
    static_assert(selectorArrowAt(fourWays, 47, 60) == 0 && selectorArrowAt(fourWays, 56, 60) == 0);
    static_assert(selectorArrowAt(fourWays, 48, 59) == 0);
    static_assert(selectorArrowAt(fourWays, 48, 75) == -1 && selectorArrowAt(fourWays, 55, 82) == -1);
    static_assert(selectorArrowAt(fourWays, 48, 83) == 0);
    static_assert(selectorArrowAt(fourWays, 40, 68) == 0, "the option is no arrow");
    static_assert(selectorArrowAt(kLayout, 80, 40) == 0 && selectorArrowAt(kLayout, 80, 56) == 0,
                  "a layout with neither");
    EXPECT_EQ(selectorArrowAt(fourWays, 50, 62), +1);
}

// A step of several options goes as far as there are options that way and stops at the end; it is an end stop -
// nothing changes and nothing is said - only when the index already stands at that end. A step of one is the step
// Left and Right make.
TEST(Selector, AStepOfSeveralClampsAtTheEnd) {
    using kirpich::systems::changeSelector;
    using kirpich::systems::selectorPress;
    static_assert(selectorPress(+10).step == +10 && selectorPress(-1).step == -1);
    GameContext game;
    int         index = 3;
    EXPECT_TRUE(changeSelector(game, index, 20, selectorPress(+10)));
    EXPECT_EQ(index, 13);
    EXPECT_EQ(game.audioCues.square, SquareSfxId::TINK);
    EXPECT_TRUE(changeSelector(game, index, 20, selectorPress(+10)));
    EXPECT_EQ(index, 19) << "as far as there is to go";
    game.audioCues = {};
    EXPECT_FALSE(changeSelector(game, index, 20, selectorPress(+10)));
    EXPECT_EQ(index, 19);
    EXPECT_NE(game.audioCues.square, SquareSfxId::TINK) << "an end stop says nothing";
    EXPECT_TRUE(changeSelector(game, index, 20, selectorPress(-10)));
    EXPECT_EQ(index, 9);
    EXPECT_TRUE(changeSelector(game, index, 20, selectorPress(-10)));
    EXPECT_EQ(index, 0) << "back as far as the first";
    EXPECT_FALSE(changeSelector(game, index, 20, selectorPress(-10)));
    EXPECT_EQ(index, 0);
    int beyond = 25;
    EXPECT_FALSE(changeSelector(game, beyond, 20, selectorPress(+1))) << "a step never turns around";
    EXPECT_EQ(beyond, 25);
}

// A click on a layout's up or down arrow steps the screen's vertical step on or back; anywhere else it is what a
// click at that column is on the row: a step on the left or right arrow's column, a cycle elsewhere.
TEST(Selector, AClickOnAnUpOrDownArrowStepsTheVerticalStep) {
    using kirpich::render::SelectorArrowSpot;
    using kirpich::systems::changeSelector;
    using kirpich::systems::selectorClick;
    using kirpich::systems::SelectorInput;
    constexpr SelectorLayout fourWays{.labelX      = 16,
                                      .leftArrowX  = 32,
                                      .valueX      = 40,
                                      .rightArrowX = 64,
                                      .y           = 68,
                                      .upArrow     = SelectorArrowSpot{.x = 48, .y = 60},
                                      .downArrow   = SelectorArrowSpot{.x = 48, .y = 75}};
    static_assert(selectorClick(fourWays, 50, 62, 10) == SelectorInput{.step = +10});
    static_assert(selectorClick(fourWays, 50, 80, 10) == SelectorInput{.step = -10});
    static_assert(selectorClick(fourWays, 34, 70, 10) == SelectorInput{.step = -1});
    static_assert(selectorClick(fourWays, 66, 70, 10) == SelectorInput{.step = +1});
    static_assert(selectorClick(fourWays, 20, 70, 10) == SelectorInput{.step = 0}, "the label cycles");

    GameContext game;
    int         index = 5;
    EXPECT_TRUE(changeSelector(game, index, 12, selectorClick(fourWays, 50, 62, 10)));
    EXPECT_EQ(index, 11) << "ten on, clamped at the last";
    EXPECT_TRUE(changeSelector(game, index, 12, selectorClick(fourWays, 50, 80, 10)));
    EXPECT_EQ(index, 1);
}
