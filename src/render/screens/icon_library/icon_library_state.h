#pragma once

// What the icon library is currently showing: which of its two libraries the grid holds, whether the cursor is on
// the selector that chooses it or on an icon, and whether the screen is asking a question.
//
// This is the screen's own state, not the player's. The icon it replaces lives in state/player_profile.h, the
// icons a player has kept in state/custom_icons.h, and the game's own faces are the host's (IconLibrary,
// render/icon_library.h). It is a GameContext member of its own, because the screen owns its whole state space in
// one place.
//
// Nothing here persists. A cold boot and the reset chord both return it to the values below
// (GameContext::reset), and opening the library does the same.

#include <cstddef>
#include <cstdint>

namespace kirpich {

// Which library the grid shows: the game's own faces, or the icons the player has kept.
enum class IconLibraryChoice : std::uint8_t { BUILT_IN, CUSTOM };

inline constexpr int kIconLibraryChoiceCount = 2;

// Which question the screen is asking, if any: REPLACE before a pick replaces an icon the player drew that
// neither library holds, DELETE_ICON before a kept icon goes from the custom library.
enum class IconLibraryQuestion : std::uint8_t { NONE, REPLACE, DELETE_ICON };

struct IconLibraryState {
    // The library the grid shows.
    IconLibraryChoice library = IconLibraryChoice::BUILT_IN;

    // The cursor is on the selector's row, under the heading, rather than on an icon of the grid.
    bool onSelector = false;

    // The place in the grid the cursor is on, or returns to from the selector, counted from 0 along each row, from
    // the top one down. The pad and the mouse both move it, and only onto a place that holds an icon.
    std::size_t cursor = 0;

    // The mouse is over the picture, so the back arrow is drawn (mouseHereNow, systems/back_button.h).
    bool mouseHere = false;

    // The question the screen is asking, and the answer its cursor is on. A question opens on "no".
    IconLibraryQuestion question  = IconLibraryQuestion::NONE;
    bool                answerYes = false;

    void reset() { *this = IconLibraryState{}; }

    friend bool operator==(const IconLibraryState&, const IconLibraryState&) = default;
};

}  // namespace kirpich
