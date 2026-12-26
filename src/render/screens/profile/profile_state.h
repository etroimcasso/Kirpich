#pragma once

// What the profile screens are currently showing: whose profile the Profile screen shows and which of its pages
// is up, which row the edit profile menu's cursor is on, whether the name screen is up - over the menu or over the
// notice that a username is required - the username written on it so far, and whether the menu is asking to reset
// the icon.
//
// This is the screens' own state, not the player's. The profile they show and edit lives in
// state/player_profile.h and outlives a reset; where the cursor sits does not. It is a GameContext
// member of its own, because the screens own their whole state space in one place.
//
// Nothing here persists. A cold boot and the reset chord both return it to the values below
// (GameContext::reset), and opening the Profile screen or the notice does the same.

#include <cstdint>
#include <optional>

#include "systems/name_entry.h"

namespace kirpich {

// The edit profile menu's rows, top to bottom. ICON_EDITOR and ICON_LIBRARY stand under the heading `user icon`. HIDE_STATS is the setting that keeps the one-player figures from other players
// (Settings::hideSinglePlayerStats). EXIT is last: the last row of a menu is its way out.
enum class EditProfileRow : std::uint8_t { USERNAME, ICON_EDITOR, ICON_LIBRARY, HIDE_STATS, EXIT };

// How many rows the cursor walks. Tied to the last enumerator so the two cannot drift.
inline constexpr int kEditProfileRowCount = static_cast<int>(EditProfileRow::EXIT) + 1;

// The Profile screen's pages, left to right: the one-player figures, the whole game's, and the two-player
// ones. The screen opens on ALL_TIME.
enum class ProfilePage : std::uint8_t { SINGLE_PLAYER, ALL_TIME, MULTIPLAYER };

inline constexpr int kProfilePageCount = static_cast<int>(ProfilePage::MULTIPLAYER) + 1;

// Where a page stands among the pages there are, as the page row's selector reads it: `index` of `count`. With the
// one-player figures hidden (`singlePlayerShown` false) there is no SINGLE_PLAYER page, so ALL_TIME is the first
// and the count is two. The row's picture and its step both read it, so an arrow stands exactly where a press
// would move.
struct ProfilePagePlace {
    int index = 0;
    int count = kProfilePageCount;

    friend constexpr bool operator==(const ProfilePagePlace&, const ProfilePagePlace&) = default;
};

[[nodiscard]] constexpr int firstProfilePage(bool singlePlayerShown) noexcept {
    return singlePlayerShown ? 0 : static_cast<int>(ProfilePage::ALL_TIME);
}

// The place of `page`, which must be one of the pages there are.
[[nodiscard]] constexpr ProfilePagePlace profilePagePlace(ProfilePage page, bool singlePlayerShown) noexcept {
    const int first = firstProfilePage(singlePlayerShown);
    return {.index = static_cast<int>(page) - first, .count = kProfilePageCount - first};
}

// The page at place `index`, which must be inside the count.
[[nodiscard]] constexpr ProfilePage profilePageAt(int index, bool singlePlayerShown) noexcept {
    return static_cast<ProfilePage>(index + firstProfilePage(singlePlayerShown));
}

struct ProfileScreenState {
    // The Profile screen's page.
    ProfilePage page = ProfilePage::ALL_TIME;

    // The seat of the room's player whose profile the screen shows, opened from the Room menu
    // (openProfileOf, render/screens/profile/profile.h); nothing while it shows the player's own.
    std::optional<std::uint8_t> viewingSeat{};

    EditProfileRow editRow = EditProfileRow::USERNAME;

    // The name screen is up in the place of the menu or the notice, and the username written on it so far.
    bool               naming = false;
    systems::NameEntry name{};

    // The mouse is over the picture, so the back arrow of the screens that have one is drawn (mouseHereNow,
    // systems/back_button.h): the profile and the name screen.
    bool mouseHere = false;

    void reset() { *this = ProfileScreenState{}; }

    friend bool operator==(const ProfileScreenState&, const ProfileScreenState&) = default;
};

}  // namespace kirpich
