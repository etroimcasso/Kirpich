#pragma once

// How the picture fills the screen: the player's display settings, and which picture is up, as the
// engine's fill and pixel shape.
//
// A window is sized to its picture, times the player's window size, so it is filled exactly and the
// scaling does not reach it. The Game Boy's picture is 160 x 144 with square pixels and 256 x 144 with
// wide ones; the two-player picture is 256 x 144 (render/picture.h). Fullscreen takes the player's
// scaling: INTEGER is the largest whole multiple that fits, with square pixels whatever the aspect
// says; FIT is the largest scale that fits, whole or not, with each Game Boy pixel square (SQUARE) or
// wide enough to make the picture 16:9 (WIDE). The two-player picture is 16:9 with square pixels, so it
// draws them whatever the aspect says. Every Game Boy pixel is drawn as a solid block, with no
// smoothing.
//
// Fullscreen is the one fullscreenInForce reads (state/settings.h): the player's setting, or a window
// that is the screen, as on Android, where the picture fills the screen at the player's scaling.
//
// The host applies it when a setting changes, when the window enters or leaves fullscreen and when the
// picture changes (src/main.cpp). It is a pure function of the settings and the picture, so every way
// either changes reaches the screen alike.

#include <retropp/geometry.h>  // PixelSize
#include <retropp/output.h>    // ScaleMode, PixelAspect
#include <retropp/viewport.h>  // ViewportResolution

#include "render/picture.h"  // viewportFor
#include "state/settings.h"
#include "systems/picture.h"  // Picture

namespace kirpich::render {

struct DisplayFill {
    retropp::ScaleMode   scale  = retropp::ScaleMode::Integer;
    retropp::PixelAspect aspect = retropp::PixelAspect::GameBoy;

    friend constexpr bool operator==(const DisplayFill&, const DisplayFill&) = default;
};

// The pixel that makes the Game Boy's 160 x 144 picture 16:9: 160 x 8 : 144 x 5 = 1280 : 720.
inline constexpr retropp::PixelAspect kWidePixelAspect{8, 5};
static_assert(retropp::ViewportResolution::GameBoy.width * kWidePixelAspect.width * 9 ==
                  retropp::ViewportResolution::GameBoy.height * kWidePixelAspect.height * 16,
              "the wide pixel makes the Game Boy's picture 16:9");

// Whether `picture` is drawn with the wide pixel: the aspect says WIDE and is not locked
// (kirpich::aspectLocked - fullscreen at INTEGER, and the two-player picture, every pixel is square).
// `windowIsScreen` is whether the window is the screen (kirpich::kWindowIsTheScreen).
[[nodiscard]] constexpr bool drawsWide(const kirpich::Settings& s,
                                       systems::Picture         picture        = systems::Picture::GAME_BOY,
                                       bool                     windowIsScreen = kirpich::kWindowIsTheScreen) noexcept {
    return s.aspect == kirpich::FullscreenAspect::WIDE &&
           !kirpich::aspectLocked(s, picture == systems::Picture::TWO_PLAYER, windowIsScreen);
}

// The fill the settings ask for while `picture` is up. Square pixels in a window, or fullscreen at
// INTEGER: whole multiples, with the Game Boy's own square pixel - the engine ignores the shape at
// whole multiples, so it is set to the one those multiples draw. Wide pixels in a window: the
// fractional fit with kWidePixelAspect, which fills a window sized by windowPictureFor exactly.
// Fullscreen at FIT: the fractional fit, with the Game Boy's pixel where pixels are square and
// kWidePixelAspect where they are wide. `windowIsScreen` is whether the window is the screen
// (kirpich::kWindowIsTheScreen), which is fullscreen whatever the setting holds.
[[nodiscard]] constexpr DisplayFill displayFillFor(const kirpich::Settings& s,
                                                   systems::Picture picture        = systems::Picture::GAME_BOY,
                                                   bool             windowIsScreen = kirpich::kWindowIsTheScreen) noexcept {
    if (drawsWide(s, picture, windowIsScreen)) {
        return DisplayFill{.scale = retropp::ScaleMode::Fractional, .aspect = kWidePixelAspect};
    }
    if (!kirpich::fullscreenInForce(s, windowIsScreen) || s.scaling == kirpich::FullscreenScaling::INTEGER) {
        return DisplayFill{};
    }
    return DisplayFill{.scale = retropp::ScaleMode::Fractional, .aspect = retropp::PixelAspect::GameBoy};
}

// What a window holds at a window size of 1x while `picture` is up: the picture's own size with square
// pixels - 160 x 144, or the two-player picture's 256 x 144 - and 256 x 144 for the Game Boy's with wide
// ones, the width stretched by the wide pixel's 8:5. The window is this times the player's window size.
[[nodiscard]] constexpr retropp::PixelSize windowPictureFor(
    const kirpich::Settings& s, systems::Picture picture = systems::Picture::GAME_BOY) noexcept {
    const retropp::ViewportResolution viewport = viewportFor(picture);
    if (!drawsWide(s, picture)) {
        return viewport.size();
    }
    return {viewport.width * kWidePixelAspect.width / kWidePixelAspect.height, viewport.height};
}
static_assert(retropp::ViewportResolution::GameBoy.width * kWidePixelAspect.width %
                      kWidePixelAspect.height ==
                  0,
              "a wide window's width is a whole number of screen pixels");

}  // namespace kirpich::render
