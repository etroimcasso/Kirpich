#pragma once

// What the first-launch screen is showing: which preset the cursor is on.
//
// This is the screen's own state, not the player's. What a preset sets is written into the player's
// settings (state/settings_preset.h) and nothing remembers which preset that was. It is a GameContext member
// of its own, and a cold boot and the reset chord both return it to the value below (GameContext::reset), as
// opening the screen does.

#include "state/settings_preset.h"

namespace kirpich {

struct FirstLaunchState {
    // The cursor opens on ORIGINAL, the middle choice, so a player who presses A or Start without reading
    // gets the game as the cartridge plays it.
    SettingsPreset choice = SettingsPreset::ORIGINAL;

    void reset() { *this = FirstLaunchState{}; }

    friend constexpr bool operator==(const FirstLaunchState&, const FirstLaunchState&) = default;
};

}  // namespace kirpich
