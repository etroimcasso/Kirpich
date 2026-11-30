#pragma once

// How the picture fills the screen: the player's display settings as the engine's fill and pixel
// shape.
//
// A window is sized to its picture - the Game Boy's 160 x 144 with square pixels, 256 x 144 with wide
// ones, times the player's window size - so it is filled exactly, and the scaling does not reach it.
// Fullscreen takes the player's scaling: INTEGER is the largest whole multiple that fits, with square
// pixels whatever the aspect says; FIT is the largest scale that fits, whole or not, with each Game
// Boy pixel square (SQUARE) or wide enough to make the picture 16:9 (WIDE). Either way every Game Boy
// pixel is drawn as a solid block, with no smoothing.
//
// The host reads it once a frame, before anything is drawn, and hands the two values to the renderer
// (src/main.cpp). It is a pure function of the settings, so every way the settings change - the
// Display screen's rows, the fullscreen shortcut, leaving fullscreen through the system - reaches the
// picture the same way, on the next frame.

#include <retropp/geometry.h>  // PixelSize
#include <retropp/output.h>    // ScaleMode, PixelAspect
#include <retropp/viewport.h>  // ViewportResolution

#include "state/settings.h"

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

// Whether the picture is drawn with the wide pixel: the aspect says WIDE and is not locked
// (kirpich::aspectLocked - fullscreen at INTEGER every pixel is square; a window is never locked).
[[nodiscard]] constexpr bool drawsWide(const kirpich::Settings& s) noexcept {
    return s.aspect == kirpich::FullscreenAspect::WIDE && !kirpich::aspectLocked(s);
}

// The fill the settings ask for. Square pixels in a window at any scaling, or fullscreen at INTEGER:
// whole multiples,
// with the Game Boy's own square pixel - the engine ignores the shape at whole multiples, so it is set
// to the one those multiples draw. Wide pixels in a window: the fractional fit with kWidePixelAspect,
// which fills a window sized by windowPictureFor exactly. Fullscreen at FIT: the fractional fit, with
// the Game Boy's pixel for SQUARE and kWidePixelAspect for WIDE.
[[nodiscard]] constexpr DisplayFill displayFillFor(const kirpich::Settings& s) noexcept {
    if (drawsWide(s)) {
        return DisplayFill{.scale = retropp::ScaleMode::Fractional, .aspect = kWidePixelAspect};
    }
    if (!s.fullscreen || s.scaling == kirpich::FullscreenScaling::INTEGER) {
        return DisplayFill{};
    }
    return DisplayFill{.scale = retropp::ScaleMode::Fractional, .aspect = retropp::PixelAspect::GameBoy};
}

// The picture a window holds at a window size of 1x: the Game Boy's 160 x 144 with square pixels, and
// 256 x 144 with wide ones - the same height, the width stretched by the wide pixel's 8:5. The window
// is this times the player's window size.
[[nodiscard]] constexpr retropp::PixelSize windowPictureFor(const kirpich::Settings& s) noexcept {
    const retropp::ViewportResolution gb = retropp::ViewportResolution::GameBoy;
    if (!drawsWide(s)) {
        return gb.size();
    }
    return {gb.width * kWidePixelAspect.width / kWidePixelAspect.height, gb.height};
}
static_assert(retropp::ViewportResolution::GameBoy.width * kWidePixelAspect.width %
                      kWidePixelAspect.height ==
                  0,
              "a wide window's width is a whole number of screen pixels");

}  // namespace kirpich::render
