#pragma once

// The back arrow at the top left of a screen, for the mouse: what its click does and when it is there.
//
// It is the mouse's way to do what B does, so it is there only while the mouse is over the picture. A screen
// keeps whether it is in one field of its own state. It sets the field when it opens (mouseHereOnOpening),
// brings it up to date every frame (mouseHereNow), and goes back when the mouse asks it to (mouseGoesBack), which
// is a click on the arrow or the right button anywhere. Where the pointer is a finger (kFingerIsThePointer,
// state/platform.h) the mouse is here from the frame a screen opens and stays, so a touchscreen shows the arrow,
// and everything else drawn while the mouse is over the picture, before the first tap:
//
//     ui.mouseHere = mouseHereNow(ui.mouseHere, game.joypad.pointer);
//     if (mouseGoesBack(game.joypad.pointer)) leave(game);
//
// It draws nothing and names no drawing type; its picture is the BackButton component
// (render/components/back_button.h), handed the same field. The port's screens outside play that take the mouse and
// have a way back draw one, and so does the cartridge's one-player config screen; the DMG screen, whose way back is
// its up arrow, does not. Its mirror for going on is the forward arrow (systems/forward_button.h).

#include <retropp/geometry.h>  // Vec2i

#include "state/platform.h"  // kFingerIsThePointer
#include "systems/input.h"   // PointerState

namespace kirpich::systems {

// The arrow's top-left corner, in pixels of the Game Boy's screen: the same spot on every screen that has one.
inline constexpr int kBackButtonX = 4;
inline constexpr int kBackButtonY = 4;

// Whether a pixel of the screen is the arrow's to click. It is easier to hit than it is big: it has the screen's
// top-left corner, kBackButtonWidth by kBackButtonHeight.
inline constexpr int kBackButtonWidth  = 20;
inline constexpr int kBackButtonHeight = 16;
[[nodiscard]] constexpr bool backButtonAt(int x, int y) noexcept {
    return x >= 0 && x < kBackButtonWidth && y >= 0 && y < kBackButtonHeight;
}

// Whether the mouse is here as a screen opens: over the picture, and anywhere but the corner (0, 0), which is
// where a mouse that has never moved is reported. Always, when the pointer is a finger (`fingerIsThePointer`).
[[nodiscard]] constexpr bool mouseHereOnOpening(const PointerState& mouse,
                                                bool fingerIsThePointer = kFingerIsThePointer) noexcept {
    return fingerIsThePointer || (mouse.onScreen && mouse.cursor != retropp::Vec2i{});
}

// Whether it is here this frame, given whether it was on the last: from its first move over the picture until it
// leaves it. Always, when the pointer is a finger (`fingerIsThePointer`).
[[nodiscard]] constexpr bool mouseHereNow(bool wasHere, const PointerState& mouse,
                                          bool fingerIsThePointer = kFingerIsThePointer) noexcept {
    return fingerIsThePointer || (mouse.onScreen && (wasHere || mouse.moved));
}

// Whether the left button was pressed on the arrow this frame.
[[nodiscard]] constexpr bool backButtonClicked(const PointerState& mouse) noexcept {
    return mouse.onScreen && mouse.clicked && backButtonAt(mouse.cursor.x, mouse.cursor.y);
}

// Whether the mouse asked the screen to go back this frame: a click on the arrow, or the right button anywhere over
// the picture.
[[nodiscard]] constexpr bool mouseGoesBack(const PointerState& mouse) noexcept {
    return mouse.onScreen && (mouse.rightClicked || backButtonClicked(mouse));
}

}  // namespace kirpich::systems
