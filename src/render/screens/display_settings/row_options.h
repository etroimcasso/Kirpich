#pragma once

// Each of the Display screen's rows as a selector (systems/selector.h): which of its options it reads, and how
// many it has. The screen's logic changes a row through these, and its picture draws the row from them, so the
// two never disagree.
//
//   fullscreen  off, then on
//   wndw size   kMinWindowScale to kMaxWindowScale
//   scaling     fit, then integer
//   aspect      square, then wide
//
// A row is locked while it has nothing to choose (windowScaleLocked, scalingLocked, aspectLocked,
// state/settings.h): the size fullscreen, the scaling in a window, the aspect fullscreen at integer and in the
// two-player picture. Where the window is the screen (kWindowIsTheScreen, state/platform.h) the fullscreen row
// reads on and is locked too, since the picture is fullscreen there whatever it says (fullscreenInForce). A
// locked row takes no change.

#include <cstdint>

#include "state/display_settings_state.h"
#include "state/settings.h"

namespace kirpich {

struct DisplayRowOptions {
    int  index  = 0;
    int  count  = 0;
    bool locked = false;

    friend constexpr bool operator==(const DisplayRowOptions&, const DisplayRowOptions&) = default;
};

// The options `row` offers with the settings `s`; `twoPlayerPicture` is whether the two-player picture is up, and
// `windowIsScreen` whether the window is the screen.
[[nodiscard]] constexpr DisplayRowOptions displayRowOptions(const Settings& s, DisplaySettingsRow row,
                                                            bool twoPlayerPicture,
                                                            bool windowIsScreen = kWindowIsTheScreen) noexcept {
    switch (row) {
        case DisplaySettingsRow::FULLSCREEN:
            return {.index  = fullscreenInForce(s, windowIsScreen) ? 1 : 0,
                    .count  = 2,
                    .locked = windowIsScreen};
        case DisplaySettingsRow::WINDOW_SCALE:
            return {.index  = static_cast<int>(s.windowScale) - kMinWindowScale,
                    .count  = kMaxWindowScale - kMinWindowScale + 1,
                    .locked = windowScaleLocked(s, windowIsScreen)};
        case DisplaySettingsRow::SCALING:
            return {.index  = s.scaling == FullscreenScaling::FIT ? 0 : 1,
                    .count  = 2,
                    .locked = scalingLocked(s, windowIsScreen)};
        case DisplaySettingsRow::ASPECT:
            break;
    }
    return {.index  = s.aspect == FullscreenAspect::SQUARE ? 0 : 1,
            .count  = 2,
            .locked = aspectLocked(s, twoPlayerPicture, windowIsScreen)};
}

// The settings `s` with `row` reading its option at `index`.
[[nodiscard]] constexpr Settings withDisplayRowOption(Settings s, DisplaySettingsRow row, int index) noexcept {
    switch (row) {
        case DisplaySettingsRow::FULLSCREEN:
            s.fullscreen = index == 1;
            return s;
        case DisplaySettingsRow::WINDOW_SCALE:
            s.windowScale = static_cast<std::uint8_t>(kMinWindowScale + index);
            return s;
        case DisplaySettingsRow::SCALING:
            s.scaling = index == 0 ? FullscreenScaling::FIT : FullscreenScaling::INTEGER;
            return s;
        case DisplaySettingsRow::ASPECT:
            break;
    }
    s.aspect = index == 0 ? FullscreenAspect::SQUARE : FullscreenAspect::WIDE;
    return s;
}

}  // namespace kirpich
