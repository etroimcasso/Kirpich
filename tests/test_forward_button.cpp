// The shared forward arrow - behavioral tests over where it is and what a click on it is
// (src/systems/forward_button.h), and its picture (src/render/components/forward_button.h).
//
// Device-free: the mouse is a plain value, and the atlas one with distinguishable handles.

#include <gtest/gtest.h>

#include <cstdint>

#include "render/components/forward_button.h"
#include "render/glyph_extras.h"
#include "render/tile_atlas.h"
#include "systems/forward_button.h"

// The back arrow's corner, mirrored: the bottom right of the 160 x 144 screen, 20 pixels wide and 16 high.
TEST(ForwardButton, AClickInTheBottomRightCornerIsItsOwn) {
    using kirpich::systems::forwardButtonClicked;
    for (const retropp::Vec2i at : {retropp::Vec2i{159, 143}, {148, 132}, {140, 128}}) {
        EXPECT_TRUE(forwardButtonClicked({.cursor = at, .onScreen = true, .clicked = true})) << at.x << "," << at.y;
        EXPECT_FALSE(forwardButtonClicked({.cursor = at, .onScreen = true, .moved = true})) << "no button";
        EXPECT_FALSE(forwardButtonClicked({.cursor = at, .onScreen = true, .rightClicked = true}));
        EXPECT_FALSE(forwardButtonClicked({.cursor = at, .clicked = true})) << "off the picture";
    }
    for (const retropp::Vec2i at : {retropp::Vec2i{139, 140}, {150, 127}, {160, 140}, {150, 144}}) {
        EXPECT_FALSE(forwardButtonClicked({.cursor = at, .onScreen = true, .clicked = true})) << at.x << "," << at.y;
    }
}

// One arrow while the mouse is here: the back arrow's glyph flipped, four pixels in from the bottom-right corner,
// in ink, scaled about its middle by the tick's swell.
TEST(ForwardButton, IsTheBackArrowMirroredWhileTheMouseIsHere) {
    kirpich::render::TileAtlas atlas;
    atlas.glyphExtras            = static_cast<retropp::AtlasId>(55);
    atlas.palettes[3].fontSprite = static_cast<retropp::PaletteId>(4003);

    constexpr std::uint32_t kTick = kirpich::systems::kForwardButtonPulseTicks / 4;
    const kirpich::render::Sprites arrow = kirpich::render::ForwardButton(true, kTick, atlas, 3);
    ASSERT_EQ(arrow.size(), 1u);
    EXPECT_EQ(arrow[0].key.value, "forward-button");
    EXPECT_EQ(arrow[0].x, 148);
    EXPECT_EQ(arrow[0].y, 132);
    EXPECT_EQ(arrow[0].atlas, atlas.glyphExtras);
    EXPECT_EQ(arrow[0].tile, kirpich::render::kBackArrowCell);
    EXPECT_TRUE(arrow[0].flipX);
    EXPECT_EQ(arrow[0].palette, atlas.palettes[3].fontSprite);
    EXPECT_EQ(arrow[0].pivot, (retropp::Point{.x = 4.0f, .y = 4.0f})) << "it grows about its middle";
    EXPECT_EQ(arrow[0].transform, retropp::Transform::scale(1.25f, 1.25f));

    EXPECT_EQ(kirpich::render::ForwardButton(true, 0, atlas, 3)[0].transform, retropp::Transform::identity());
    EXPECT_TRUE(kirpich::render::ForwardButton(false, kTick, atlas, 3).empty());
}

// The arrow grows and shrinks about its size: 1 at the start of each swell, a quarter larger a quarter through, a
// quarter smaller three quarters through, and the same again after a whole swell or a wrap of the tick count.
TEST(ForwardButton, GrowsAndShrinksInPlace) {
    using kirpich::systems::forwardButtonScale;
    using kirpich::systems::kForwardButtonPulseTicks;
    EXPECT_FLOAT_EQ(forwardButtonScale(0), 1.0f);
    EXPECT_FLOAT_EQ(forwardButtonScale(kForwardButtonPulseTicks / 4), 1.25f);
    EXPECT_NEAR(forwardButtonScale(kForwardButtonPulseTicks / 2), 1.0f, 1e-6f);
    EXPECT_FLOAT_EQ(forwardButtonScale(3 * kForwardButtonPulseTicks / 4), 0.75f);
    for (std::uint32_t tick = 0; tick < kForwardButtonPulseTicks; ++tick) {
        EXPECT_FLOAT_EQ(forwardButtonScale(tick + kForwardButtonPulseTicks), forwardButtonScale(tick)) << tick;
        EXPECT_FLOAT_EQ(forwardButtonScale(tick + 65536), forwardButtonScale(tick)) << tick;
    }
}
