#pragma once

// What the icon library is currently showing: the sets screen, where the player chooses `built-in` or `custom`, or
// the grid of one set's icons, a page at a time; which set; where the cursor is; and whether the screen is asking a
// question.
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

// The two sets of icons: the game's own faces, or the icons the player has kept.
enum class IconLibraryChoice : std::uint8_t { BUILT_IN, CUSTOM };

inline constexpr int kIconLibraryChoiceCount = 2;

// Which screen of the library is up: the sets screen, or the grid of the chosen set's icons.
enum class IconLibraryView : std::uint8_t { SETS, GRID };

// Which question the screen is asking, if any: REPLACE before a pick replaces an icon the player drew that
// neither set holds, DELETE_ICON before a kept icon goes from the custom set.
enum class IconLibraryQuestion : std::uint8_t { NONE, REPLACE, DELETE_ICON };

struct IconLibraryState {
    // The sets screen or the grid.
    IconLibraryView view = IconLibraryView::SETS;

    // The set: the row the sets screen's cursor is on, and the set the grid shows.
    IconLibraryChoice library = IconLibraryChoice::BUILT_IN;

    // The icon of the set the grid's cursor is on, counted from 0 across every page; the page shown is the one that
    // holds it. The pad and the mouse both move it, and only onto an icon.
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
