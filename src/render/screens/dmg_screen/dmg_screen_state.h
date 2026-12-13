#pragma once

// What the DMG screen is currently showing: which row the cursor is on, and where the preview's
// sliding piece stands on its track.
//
// This is the screen's own state, not the player's. What it edits - the look's selection, its five
// custom parts and its contrast - lives in state/settings.h and outlives a reset; where the cursor
// sits and where the sliding piece has got to do not. It is a GameContext member of its own, because
// the screen owns its whole state space in one place.
//
// Nothing here persists. A cold boot and the reset chord both return it to the values below, and
// opening the screen does the same.

#include <cstddef>
#include <cstdint>

namespace kirpich {

// The screen's rows, top to bottom: the look's selection, its five parts, then its contrast.
enum class DmgScreenRow : std::uint8_t { ENABLED, TINT, GHOST, GRID, SHADOW, TEXTURE, CONTRAST };

// How many rows the cursor walks. Tied to the last enumerator so the two cannot drift.
inline constexpr std::size_t kDmgScreenRowCount =
    static_cast<std::size_t>(DmgScreenRow::CONTRAST) + 1;

// How far the preview's sliding piece travels, in viewport pixels, from its leftmost place to its
// rightmost. The law that moves it lives with the screen's logic; where the track starts on the
// screen is the layout's (render/screens/dmg_screen/layout.h), which checks the travel fits.
inline constexpr std::uint8_t kDmgSlideSpan = 128;

struct DmgScreenState {
    DmgScreenRow row = DmgScreenRow::ENABLED;

    // Where the preview's sliding piece is along its track, 0 to kDmgSlideSpan, and which way it is
    // going. It moves one pixel every tick the screen is up, so a trail has something to follow.
    std::uint8_t slideOffset    = 0;
    bool         slideRightward = true;

    void reset() { *this = DmgScreenState{}; }

    friend constexpr bool operator==(const DmgScreenState&, const DmgScreenState&) = default;
};

}  // namespace kirpich
