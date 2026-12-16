#pragma once

// The two pictures as the engine's viewports, and how a Game Boy screen is placed in the wider one.
//
// Every screen is composed for the Game Boy's 160 x 144. In two-player play the picture is 256 x 144,
// and placeInPicture puts the composed frame into it: at the left for a round, with the opponent's
// side beside it, or centered, with the margins black. The host calls it for every frame (src/main.cpp), so no
// screen knows which picture it is in.

#include <retropp/draw_state.h>  // FrameDrawState
#include <retropp/viewport.h>    // ViewportResolution

#include "systems/input.h"  // PointerState
#include "systems/picture.h"

namespace kirpich::render {

// The two-player picture: the Game Boy's 160 pixels and 96 more, the width of a field in its frame.
inline constexpr retropp::ViewportResolution kTwoPlayerPicture{256, 144};
static_assert(kTwoPlayerPicture.width * 9 == kTwoPlayerPicture.height * 16,
              "the two-player picture is 16:9 at square pixels");

[[nodiscard]] constexpr retropp::ViewportResolution viewportFor(systems::Picture picture) noexcept {
    return picture == systems::Picture::TWO_PLAYER ? kTwoPlayerPicture
                                                   : retropp::ViewportResolution::GameBoy;
}

// Where a Game Boy screen starts when it is centered in the two-player picture: 48 pixels in.
inline constexpr int kCenteredOffsetX =
    (kTwoPlayerPicture.width - retropp::ViewportResolution::GameBoy.width) / 2;
static_assert(kCenteredOffsetX * 2 + retropp::ViewportResolution::GameBoy.width ==
                  kTwoPlayerPicture.width,
              "a centered screen has the same margin on each side");

// How far from the left of `picture` the screen that is up is drawn: 0 in the Game Boy's picture, and
// in the two-player one while a round is on screen (systems::twoPlayerRoundOnScreen); kCenteredOffsetX
// otherwise.
[[nodiscard]] constexpr int screenOffsetX(retropp::ViewportResolution picture,
                                          bool roundOnScreen) noexcept {
    return picture == kTwoPlayerPicture && !roundOnScreen ? kCenteredOffsetX : 0;
}

// Place a frame composed for the Game Boy's picture into `picture`, `offsetX` pixels from its left.
//
// Every layer is sized to `picture`, so nothing drawn in the added width is cut off. With an offset,
// three things move, and an offset of 0 changes none of them:
//
// - each layer's scroll, by -offsetX, which lands its content offsetX pixels to the right;
// - the points of every region, the layers' and the frame's, by +offsetX. Regions are in the
//   picture's pixels and a scroll does not move them. A region's points are all that is moved: a
//   transform that only translates comes out right, and a region with a curve, a curve mask or a
//   transform that turns or scales would need a move of its own;
// - each layer's key, which gains ":centered". The renderer eases a layer it saw last tick toward its
//   new scroll, and a new key is a new layer, so a screen that changes place cuts to it.
void placeInPicture(retropp::FrameDrawState& frame, retropp::ViewportResolution picture, int offsetX);

// The mouse as the screen that is up sees it: `pointer`, in the picture's pixels, moved into the pixels of a screen
// drawn `offsetX` from its left (screenOffsetX). Over a margin, or over the opponent's field, it is not on the
// screen.
[[nodiscard]] constexpr systems::PointerState pointerInScreen(systems::PointerState pointer,
                                                              int offsetX) noexcept {
    pointer.cursor.x -= offsetX;
    pointer.onScreen = pointer.onScreen && pointer.cursor.x >= 0 &&
                       pointer.cursor.x < retropp::ViewportResolution::GameBoy.width;
    return pointer;
}

}  // namespace kirpich::render
