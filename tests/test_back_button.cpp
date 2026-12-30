// The shared back arrow - behavioral tests over when it is there and what a click on it is
// (src/systems/back_button.h), and its picture (src/render/components/back_button.h).
//
// Device-free: the mouse is a plain value, and the atlas one with distinguishable handles.

#include <gtest/gtest.h>

#include "render/components/back_button.h"
#include "render/glyph_extras.h"
#include "render/tile_atlas.h"
#include "systems/back_button.h"
#include "systems/input.h"
#include "state/platform.h"

namespace {

using kirpich::systems::PointerState;

}  // namespace

// A mouse that has never moved is reported over the picture at the corner, and is not here until it moves.
// Where the pointer is a finger, the mouse is here whatever the pointer says.
TEST(BackButton, TheMouseIsHereFromItsFirstMoveUntilItLeaves) {
    using kirpich::systems::mouseHereNow;
    const PointerState corner{.onScreen = true};
    EXPECT_EQ(mouseHereNow(false, corner), kirpich::kFingerIsThePointer);
    EXPECT_TRUE(mouseHereNow(false, {.cursor = {50, 50}, .onScreen = true, .moved = true}));
    EXPECT_TRUE(mouseHereNow(true, corner)) << "lying still, wherever it is";
    EXPECT_EQ(mouseHereNow(true, {}), kirpich::kFingerIsThePointer);
    EXPECT_EQ(mouseHereNow(true, {.moved = true}), kirpich::kFingerIsThePointer) << "moving somewhere else";

    using kirpich::systems::mouseHereOnOpening;
    EXPECT_EQ(mouseHereOnOpening(corner), kirpich::kFingerIsThePointer);
    EXPECT_TRUE(mouseHereOnOpening({.cursor = {50, 50}, .onScreen = true}));
    EXPECT_EQ(mouseHereOnOpening({.cursor = {50, 50}}), kirpich::kFingerIsThePointer);
}

// Where the pointer is a finger, the mouse is here as a screen opens wherever the cursor was left, even off the
// picture and at the corner, and before any tap.
TEST(BackButton, WhereTheFingerIsThePointerTheMouseIsHereOnOpening) {
    using kirpich::systems::mouseHereOnOpening;
    EXPECT_TRUE(mouseHereOnOpening({.onScreen = true}, /*fingerIsThePointer=*/true));
    EXPECT_TRUE(mouseHereOnOpening({}, /*fingerIsThePointer=*/true));
    EXPECT_TRUE(mouseHereOnOpening({.cursor = {50, 50}, .onScreen = true}, /*fingerIsThePointer=*/true));
    EXPECT_FALSE(mouseHereOnOpening({}, /*fingerIsThePointer=*/false));
}

// Where the pointer is a finger, the mouse stays here every frame, whether or not it moved or is over the picture.
TEST(BackButton, WhereTheFingerIsThePointerTheMouseStaysHere) {
    using kirpich::systems::mouseHereNow;
    for (const bool wasHere : {false, true}) {
        EXPECT_TRUE(mouseHereNow(wasHere, {}, /*fingerIsThePointer=*/true)) << "was here " << wasHere;
        EXPECT_TRUE(mouseHereNow(wasHere, {.onScreen = true}, /*fingerIsThePointer=*/true));
        EXPECT_TRUE(mouseHereNow(wasHere, {.moved = true}, /*fingerIsThePointer=*/true));
    }
    EXPECT_FALSE(mouseHereNow(true, {}, /*fingerIsThePointer=*/false));
}

TEST(BackButton, AClickInTheCornerIsItsOwn) {
    using kirpich::systems::backButtonClicked;
    for (const retropp::Vec2i at : {retropp::Vec2i{0, 0}, {4, 4}, {19, 15}}) {
        EXPECT_TRUE(backButtonClicked({.cursor = at, .onScreen = true, .clicked = true})) << at.x << "," << at.y;
        EXPECT_FALSE(backButtonClicked({.cursor = at, .onScreen = true, .moved = true})) << "no button";
        EXPECT_FALSE(backButtonClicked({.cursor = at, .onScreen = true, .rightClicked = true}));
        EXPECT_FALSE(backButtonClicked({.cursor = at, .clicked = true})) << "off the picture";
    }
    for (const retropp::Vec2i at : {retropp::Vec2i{20, 4}, {4, 16}, {-1, 4}, {4, -1}}) {
        EXPECT_FALSE(backButtonClicked({.cursor = at, .onScreen = true, .clicked = true})) << at.x << "," << at.y;
    }
}

// The right button goes back from anywhere over the picture, as a click on the arrow does.
TEST(BackButton, TheRightButtonGoesBackToo) {
    using kirpich::systems::mouseGoesBack;
    EXPECT_TRUE(mouseGoesBack({.cursor = {8, 8}, .onScreen = true, .clicked = true}));
    EXPECT_TRUE(mouseGoesBack({.cursor = {120, 100}, .onScreen = true, .rightClicked = true}));
    EXPECT_FALSE(mouseGoesBack({.cursor = {120, 100}, .onScreen = true, .clicked = true}));
    EXPECT_FALSE(mouseGoesBack({.cursor = {120, 100}, .rightClicked = true})) << "off the picture";
}

TEST(BackButton, IsOneArrowWhileTheMouseIsHere) {
    kirpich::render::TileAtlas atlas;
    atlas.glyphExtras                  = static_cast<retropp::AtlasId>(55);
    atlas.palettes[3].fontSprite       = static_cast<retropp::PaletteId>(4003);
    const kirpich::render::Sprites back = kirpich::render::BackButton(true, atlas, 3);
    ASSERT_EQ(back.size(), 1u);
    EXPECT_EQ(back[0].key.value, "back-button");
    EXPECT_EQ(back[0].x, 4);
    EXPECT_EQ(back[0].y, 4);
    EXPECT_EQ(back[0].atlas, atlas.glyphExtras);
    EXPECT_EQ(back[0].tile, kirpich::render::kBackArrowCell);
    EXPECT_EQ(back[0].palette, atlas.palettes[3].fontSprite);
    EXPECT_TRUE(kirpich::render::BackButton(false, atlas, 3).empty());
}
