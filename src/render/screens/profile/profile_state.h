#pragma once

// What the profile screens are currently showing: which row the edit profile menu's cursor is on, whether
// the name screen is up - over the menu or over the notice that a username is required - the username
// written on it so far, and whether the menu is asking to reset the icon.
//
// This is the screens' own state, not the player's. The profile they show and edit lives in
// state/player_profile.h and outlives a reset; where the cursor sits does not. It is a GameContext
// member of its own, because the screens own their whole state space in one place.
//
// Nothing here persists. A cold boot and the reset chord both return it to the values below
// (GameContext::reset), and opening the Profile screen or the notice does the same.

#include <cstdint>

#include "systems/text_field.h"

namespace kirpich {

// The edit profile menu's rows, top to bottom. ICON_EDITOR, ICON_LIBRARY and RESET_ICON stand under the
// heading `user icon`. EXIT is last: the last row of a menu is its way out.
enum class EditProfileRow : std::uint8_t { USERNAME, ICON_EDITOR, ICON_LIBRARY, RESET_ICON, EXIT };

// How many rows the cursor walks. Tied to the last enumerator so the two cannot drift.
inline constexpr int kEditProfileRowCount = static_cast<int>(EditProfileRow::EXIT) + 1;

struct ProfileScreenState {
    EditProfileRow editRow = EditProfileRow::USERNAME;

    // The name screen is up in the place of the menu or the notice, and the username written on it so far.
    bool               naming = false;
    systems::TextField name{};

    // The mouse is over the picture, so the back arrow of the screens that have one is drawn (mouseHereNow,
    // systems/back_button.h): the profile and the name screen.
    bool mouseHere = false;

    // The menu is asking whether to reset the icon, and the answer the cursor is on. It opens on "no".
    bool askingReset = false;
    bool answerYes   = false;

    void reset() { *this = ProfileScreenState{}; }

    friend bool operator==(const ProfileScreenState&, const ProfileScreenState&) = default;
};

}  // namespace kirpich
