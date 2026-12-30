// How the picture fills the screen — behavioral tests over src/render/display_fill.h.
//
// Device-free: the derivation is a pure function of the settings, and the engine's fit is a pure
// function of the sizes, so both are asked directly. The settings are the port's own, so every
// asserted value comes from the surface's stated contract rather than from tetris.asm.

#include <gtest/gtest.h>

#include <retropp/geometry.h>  // fractionalScaleToFitRect, IntRect, PixelSize
#include <retropp/output.h>    // ScaleMode, PixelAspect

#include "render/display_fill.h"
#include "state/settings.h"
#include "systems/picture.h"
#include "state/platform.h"

namespace {

using kirpich::FullscreenAspect;
using kirpich::FullscreenScaling;
using kirpich::Settings;
using kirpich::render::DisplayFill;
using kirpich::render::displayFillFor;
using kirpich::render::kWidePixelAspect;
using kirpich::systems::Picture;
using retropp::IntRect;
using retropp::PixelAspect;
using retropp::PixelSize;
using retropp::ScaleMode;

// The Game Boy's screen, in its own pixels.
constexpr PixelSize kGameBoy{160, 144};

// (1) The table. A window is whole multiples with the Game Boy's pixel when square, and the
// fractional fit with the 8:5 pixel when wide, whatever the scaling holds - the scaling never reaches a
// window. Fullscreen at integer is whole multiples whatever the aspect says;
// fullscreen at fit is the fractional fit, with the Game Boy's pixel for square and the 8:5 pixel for
// wide. A window holds 160 x 144 per step, or 256 x 144 wide. Where the window is the screen, a document
// that asks for a window is drawn fullscreen.
TEST(DisplayFill, TheSettingsChooseTheFill) {
    const DisplayFill whole{.scale = ScaleMode::Integer, .aspect = PixelAspect::GameBoy};
    const DisplayFill wide{.scale = ScaleMode::Fractional, .aspect = PixelAspect{8, 5}};
    const DisplayFill fitSquareFill{.scale = ScaleMode::Fractional, .aspect = PixelAspect::GameBoy};
    constexpr bool    screen = kirpich::kWindowIsTheScreen;

    for (const FullscreenScaling scaling : {FullscreenScaling::FIT, FullscreenScaling::INTEGER}) {
        const Settings square{
            .fullscreen = false, .scaling = scaling, .aspect = FullscreenAspect::SQUARE};
        EXPECT_EQ(displayFillFor(square), screen && scaling == FullscreenScaling::FIT ? fitSquareFill : whole)
            << "a square window is whole multiples: scaling " << static_cast<int>(scaling);
        EXPECT_EQ(kirpich::render::windowPictureFor(square), (PixelSize{160, 144}));
    }

    const Settings wideWindow{
        .fullscreen = false, .scaling = FullscreenScaling::FIT, .aspect = FullscreenAspect::WIDE};
    EXPECT_EQ(displayFillFor(wideWindow), wide) << "a wide window at fit draws the wide pixel";
    EXPECT_EQ(kirpich::render::windowPictureFor(wideWindow), (PixelSize{256, 144}));

    const Settings integerWindow{
        .fullscreen = false, .scaling = FullscreenScaling::INTEGER, .aspect = FullscreenAspect::WIDE};
    EXPECT_EQ(displayFillFor(integerWindow), screen ? whole : wide)
        << "the scaling never reaches a window, so integer does not lock its aspect";
    EXPECT_EQ(kirpich::render::windowPictureFor(integerWindow), screen ? (PixelSize{160, 144}) : (PixelSize{256, 144}));

    for (const FullscreenAspect aspect : {FullscreenAspect::SQUARE, FullscreenAspect::WIDE}) {
        const Settings integer{
            .fullscreen = true, .scaling = FullscreenScaling::INTEGER, .aspect = aspect};
        EXPECT_EQ(displayFillFor(integer), whole)
            << "integer draws square pixels whatever the aspect: " << static_cast<int>(aspect);
    }

    const Settings fitSquare{
        .fullscreen = true, .scaling = FullscreenScaling::FIT, .aspect = FullscreenAspect::SQUARE};
    EXPECT_EQ(displayFillFor(fitSquare),
              (DisplayFill{.scale = ScaleMode::Fractional, .aspect = PixelAspect::GameBoy}));

    const Settings fitWide{
        .fullscreen = true, .scaling = FullscreenScaling::FIT, .aspect = FullscreenAspect::WIDE};
    EXPECT_EQ(displayFillFor(fitWide),
              (DisplayFill{.scale = ScaleMode::Fractional, .aspect = PixelAspect{8, 5}}));

    EXPECT_EQ(displayFillFor(Settings{}), screen ? fitSquareFill : whole)
        << "the defaults open a window, or fit the screen where the window is the screen";
}

// (2) Wide is a 16:9 picture, through the engine's own fit: no bars on a 16:9 screen, bars above and
// below on a 16:10 one, bars at the sides on an ultrawide one.
TEST(DisplayFill, WideFillsASixteenByNineScreen) {
    EXPECT_EQ(retropp::fractionalScaleToFitRect({1920, 1080}, kGameBoy, kWidePixelAspect),
              (IntRect{0, 0, 1920, 1080}));
    EXPECT_EQ(retropp::fractionalScaleToFitRect({3840, 2160}, kGameBoy, kWidePixelAspect),
              (IntRect{0, 0, 3840, 2160}));
    EXPECT_EQ(retropp::fractionalScaleToFitRect({2560, 1600}, kGameBoy, kWidePixelAspect),
              (IntRect{0, 80, 2560, 1440}));
    EXPECT_EQ(retropp::fractionalScaleToFitRect({3440, 1440}, kGameBoy, kWidePixelAspect),
              (IntRect{440, 0, 2560, 1440}));
}

// (3) Square at fit is the Game Boy's own shape: on a 1920 x 1080 screen, 7.5 times over with bars of
// 360 pixels at each side and none above or below.
TEST(DisplayFill, SquareAtFitKeepsTheGameBoysShape) {
    EXPECT_EQ(retropp::fractionalScaleToFitRect({1920, 1080}, kGameBoy, PixelAspect::GameBoy),
              (IntRect{360, 0, 1200, 1080}));
}

// (4) The two-player picture in a window: 256 x 144 per step of square pixels, whatever the aspect and
// the scaling hold. Where the window is the screen it is drawn as fullscreen is: at fit, the fractional fill.
TEST(DisplayFill, ATwoPlayerWindowHoldsTheWiderPicture) {
    for (const FullscreenAspect aspect : {FullscreenAspect::SQUARE, FullscreenAspect::WIDE}) {
        for (const FullscreenScaling scaling : {FullscreenScaling::FIT, FullscreenScaling::INTEGER}) {
            const Settings window{.fullscreen = false, .scaling = scaling, .aspect = aspect};
            EXPECT_FALSE(kirpich::render::drawsWide(window, Picture::TWO_PLAYER));
            EXPECT_EQ(kirpich::render::windowPictureFor(window, Picture::TWO_PLAYER),
                      (PixelSize{256, 144}));
            const ScaleMode fill = kirpich::kWindowIsTheScreen && scaling == FullscreenScaling::FIT
                                       ? ScaleMode::Fractional
                                       : ScaleMode::Integer;
            EXPECT_EQ(displayFillFor(window, Picture::TWO_PLAYER),
                      (DisplayFill{.scale = fill, .aspect = PixelAspect::GameBoy}));
        }
    }
}

// (5) The two-player picture fullscreen: the scaling chooses as it does for the Game Boy's, the pixel is
// square whatever the aspect says, and at fit that fills a 16:9 screen.
TEST(DisplayFill, ATwoPlayerPictureFullscreenDrawsSquarePixels) {
    for (const FullscreenAspect aspect : {FullscreenAspect::SQUARE, FullscreenAspect::WIDE}) {
        const Settings fit{.fullscreen = true, .scaling = FullscreenScaling::FIT, .aspect = aspect};
        EXPECT_EQ(displayFillFor(fit, Picture::TWO_PLAYER),
                  (DisplayFill{.scale = ScaleMode::Fractional, .aspect = PixelAspect::GameBoy}));
        const Settings integer{
            .fullscreen = true, .scaling = FullscreenScaling::INTEGER, .aspect = aspect};
        EXPECT_EQ(displayFillFor(integer, Picture::TWO_PLAYER),
                  (DisplayFill{.scale = ScaleMode::Integer, .aspect = PixelAspect::GameBoy}));
    }
    EXPECT_EQ(retropp::fractionalScaleToFitRect({1920, 1080}, {256, 144}, PixelAspect::GameBoy),
              (IntRect{0, 0, 1920, 1080}));
}

// (6) Where the window is the screen, the picture is fullscreen whatever the setting holds: the defaults, and a
// stored fullscreen of off, fill the screen at fit with the Game Boy's pixel.
TEST(DisplayFill, WhereTheWindowIsTheScreenTheDefaultsFillItAtFit) {
    const DisplayFill fitSquare{.scale = ScaleMode::Fractional, .aspect = PixelAspect::GameBoy};
    EXPECT_EQ(displayFillFor(Settings{}, Picture::GAME_BOY, /*windowIsScreen=*/true), fitSquare);
    const Settings windowed{
        .fullscreen = false, .scaling = FullscreenScaling::FIT, .aspect = FullscreenAspect::SQUARE};
    EXPECT_EQ(displayFillFor(windowed, Picture::GAME_BOY, /*windowIsScreen=*/true), fitSquare);
    EXPECT_TRUE(kirpich::fullscreenInForce(windowed, /*windowIsScreen=*/true));
    EXPECT_FALSE(kirpich::fullscreenInForce(windowed, /*windowIsScreen=*/false));
}

// (7) Where the window is the screen, integer is whole multiples with square pixels whatever the aspect says, as
// fullscreen is.
TEST(DisplayFill, WhereTheWindowIsTheScreenIntegerIsWholeMultiples) {
    for (const FullscreenAspect aspect : {FullscreenAspect::SQUARE, FullscreenAspect::WIDE}) {
        const Settings integer{.fullscreen = false, .scaling = FullscreenScaling::INTEGER, .aspect = aspect};
        EXPECT_EQ(displayFillFor(integer, Picture::GAME_BOY, /*windowIsScreen=*/true),
                  (DisplayFill{.scale = ScaleMode::Integer, .aspect = PixelAspect::GameBoy}))
            << "aspect " << static_cast<int>(aspect);
        EXPECT_FALSE(kirpich::render::drawsWide(integer, Picture::GAME_BOY, /*windowIsScreen=*/true));
    }
}

// (8) Where the window is the screen, wide at fit draws the wide pixel, and the two-player picture draws square
// pixels whatever the aspect says.
TEST(DisplayFill, WhereTheWindowIsTheScreenWideAtFitDrawsTheWidePixel) {
    const Settings wide{.fullscreen = false, .scaling = FullscreenScaling::FIT, .aspect = FullscreenAspect::WIDE};
    EXPECT_EQ(displayFillFor(wide, Picture::GAME_BOY, /*windowIsScreen=*/true),
              (DisplayFill{.scale = ScaleMode::Fractional, .aspect = kWidePixelAspect}));
    EXPECT_EQ(displayFillFor(wide, Picture::TWO_PLAYER, /*windowIsScreen=*/true),
              (DisplayFill{.scale = ScaleMode::Fractional, .aspect = PixelAspect::GameBoy}));
}

}  // namespace
