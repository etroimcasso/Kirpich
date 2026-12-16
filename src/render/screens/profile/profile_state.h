#pragma once

// What the profile screens are currently showing: which row the edit profile menu's cursor is on,
// whether the name screen is up, the username written on it so far, and whether the menu is asking to reset the
// icon.
//
// This is the screens' own state, not the player's. The profile they show and edit lives in
// state/player_profile.h and outlives a reset; where the cursor sits does not. It is a GameContext
// member of its own, because the screens own their whole state space in one place.
//
// Nothing here persists. A cold boot and the reset chord both return it to the values below
// (GameContext::reset), and opening the Profile screen does the same.

#include <cstdint>

#include "systems/text_field.h"

namespace kirpich {

// The edit profile menu's rows, top to bottom. RESET_ICON stands apart from the rest, under the heading `tools`.
enum class EditProfileRow : std::uint8_t { USERNAME, USER_ICON, EXIT, RESET_ICON };

// How many rows the cursor walks. Tied to the last enumerator so the two cannot drift.
inline constexpr int kEditProfileRowCount = static_cast<int>(EditProfileRow::RESET_ICON) + 1;

struct ProfileScreenState {
    EditProfileRow editRow = EditProfileRow::USERNAME;

    // The name screen is up in the edit profile menu's place, and the username written on it so far.
    bool               naming = false;
    systems::TextField name{};

    // The menu is asking whether to reset the icon, and the answer the cursor is on. It opens on "no".
    bool askingReset = false;
    bool answerYes   = false;

    void reset() { *this = ProfileScreenState{}; }

    friend bool operator==(const ProfileScreenState&, const ProfileScreenState&) = default;
};

}  // namespace kirpich
