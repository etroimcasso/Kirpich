#pragma once

// What the Palette settings screen is currently showing: whether the mouse is over the picture.
//
// This is the screen's own state, not the player's. The palette it chooses is the player's setting and lives in
// state/settings.h; the screen has one row, so the cursor needs no place of its own. It is a GameContext member of
// its own, because the screen owns its whole state space in one place.
//
// Nothing here persists. A cold boot and the reset chord both return it to the values below, and opening the screen
// finds the mouse again.

#include <optional>

namespace kirpich {

struct PaletteSettingsState {
    // Whether the mouse is over the picture, which is when the back arrow is drawn (systems/back_button.h).
    bool mouseHere = false;

    // The selector's place on the palette walk since it last moved: the stop it landed on, a slot by its number, so
    // of two slots holding the same colors it is the one stepped onto. Nothing until it moves; the place is then
    // read from the settings (systems::paletteWalkPlace).
    std::optional<int> place;

    void reset() { *this = PaletteSettingsState{}; }

    friend constexpr bool operator==(const PaletteSettingsState&, const PaletteSettingsState&) = default;
};

}  // namespace kirpich
