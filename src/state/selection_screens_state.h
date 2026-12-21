#pragma once

// What the cartridge's one-player selection screens hold for the mouse: whether the mouse is over the picture.
//
// The screens - the config screen's game-type and music boxes and the difficulty screens' level, height and rise
// boxes - are the cartridge's, and their selections are the cartridge's bytes on GameFlowState. This is the
// port's own state beside them, with no cartridge counterpart: the back arrow and the forward arrow are drawn
// while the mouse is here (systems/menu_screens.h § The arrows).
//
// Nothing here persists. Opening the config screen or a difficulty screen sets it from where the mouse is.

namespace kirpich {

struct SelectionScreensState {
    // Whether the mouse is over the picture, which is when the two arrows are drawn (systems/back_button.h).
    bool mouseHere = false;

    friend constexpr bool operator==(const SelectionScreensState&, const SelectionScreensState&) = default;
};

}  // namespace kirpich
