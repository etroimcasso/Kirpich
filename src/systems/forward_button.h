#pragma once

// The forward arrow at the bottom right of a screen, for the mouse: where it is and what a click on it is.
//
// It is the back arrow's mirror (systems/back_button.h): the mouse's way to go on, drawn while the mouse is over
// the picture and kept in the same `mouseHere` field the back arrow is, and always there to click. It grows and
// shrinks in place so the player sees it. Its picture is the ForwardButton component
// (render/components/forward_button.h).

#include <cmath>
#include <cstdint>
#include <numbers>

#include "systems/back_button.h"  // the back arrow's size and spot, which this mirrors
#include "systems/input.h"        // PointerState

namespace kirpich::systems {

// The Game Boy's screen, which the arrow's corner is measured from.
inline constexpr int kForwardButtonScreenWidth  = 160;
inline constexpr int kForwardButtonScreenHeight = 144;

// The arrow's one tile, a glyph's eight pixels square.
inline constexpr int kForwardButtonSize = 8;

// The arrow's top-left corner, in pixels of the Game Boy's screen: as far in from the bottom-right corner as the
// back arrow is from the top-left.
inline constexpr int kForwardButtonX = kForwardButtonScreenWidth - kBackButtonX - kForwardButtonSize;
inline constexpr int kForwardButtonY = kForwardButtonScreenHeight - kBackButtonY - kForwardButtonSize;

// Whether a pixel of the screen is the arrow's to click: the screen's bottom-right corner, the back arrow's
// kBackButtonWidth by kBackButtonHeight.
[[nodiscard]] constexpr bool forwardButtonAt(int x, int y) noexcept {
    return x >= kForwardButtonScreenWidth - kBackButtonWidth && x < kForwardButtonScreenWidth &&
           y >= kForwardButtonScreenHeight - kBackButtonHeight && y < kForwardButtonScreenHeight;
}

// How the arrow grows and shrinks: one swell every kForwardButtonPulseTicks simulation ticks, from
// 1 - kForwardButtonPulseDepth of its size to 1 + kForwardButtonPulseDepth and back, about its middle. The period
// divides the 16-bit tick counter's range, so a wrap of the count is no jump.
inline constexpr std::uint32_t kForwardButtonPulseTicks = 64;
inline constexpr float         kForwardButtonPulseDepth = 0.25f;
static_assert(65536 % kForwardButtonPulseTicks == 0, "a wrap of a 16-bit tick count lands on the same phase");

// The arrow's scale at simulation tick `tick`: 1 at the start of a swell, largest a quarter through, smallest
// three quarters through.
[[nodiscard]] inline float forwardButtonScale(std::uint32_t tick) noexcept {
    const float phase = static_cast<float>(tick % kForwardButtonPulseTicks) /
                        static_cast<float>(kForwardButtonPulseTicks);
    return 1.0f + kForwardButtonPulseDepth * std::sin(2.0f * std::numbers::pi_v<float> * phase);
}

// Whether the left button was pressed on the arrow this frame.
[[nodiscard]] constexpr bool forwardButtonClicked(const PointerState& mouse) noexcept {
    return mouse.onScreen && mouse.clicked && forwardButtonAt(mouse.cursor.x, mouse.cursor.y);
}

static_assert(forwardButtonAt(kForwardButtonX, kForwardButtonY) &&
                  forwardButtonAt(kForwardButtonX + kForwardButtonSize - 1,
                                  kForwardButtonY + kForwardButtonSize - 1),
              "the arrow is inside its own corner");

}  // namespace kirpich::systems
