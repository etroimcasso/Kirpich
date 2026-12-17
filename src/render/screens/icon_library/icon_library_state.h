#pragma once

// What the icon library is currently showing: which icon the cursor is on, and whether the screen is asking
// to replace an icon the player drew.
//
// This is the screen's own state, not the player's. The icon it replaces lives in state/player_profile.h,
// and the icons it offers are the host's (IconLibrary, render/icon_library.h). It is a GameContext member of
// its own, because the screen owns its whole state space in one place.
//
// Nothing here persists. A cold boot and the reset chord both return it to the values below
// (GameContext::reset), and opening the library does the same.

#include <cstddef>

namespace kirpich {

struct IconLibraryState {
    // The place in the grid the cursor is on, counted from 0 along each row, from the top one down. The pad
    // and the mouse both move it, and only onto a place that holds an icon.
    std::size_t cursor = 0;

    // The mouse is over the picture, so the back arrow is drawn (mouseHereNow, systems/back_button.h).
    bool mouseHere = false;

    // The screen is asking whether to replace an icon drawn in the editor, and the answer the cursor is on.
    // It opens on "no".
    bool asking    = false;
    bool answerYes = false;

    void reset() { *this = IconLibraryState{}; }

    friend bool operator==(const IconLibraryState&, const IconLibraryState&) = default;
};

}  // namespace kirpich
