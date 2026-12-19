#pragma once

// Each of the DMG screen's rows as a selector (systems/selector.h): which of its options it reads, and how many
// it has. The screen's logic changes a row through these, and its picture draws the row from them, so the two
// never disagree.
//
//   enabled   off, all, then custom - custom only while it is offered (dmgCustomOffered, state/settings.h)
//   a part    off, then on, read from what the look draws (dmgPartsSelected)
//   contrast  kDmgContrastMin to kDmgContrastMax
//
// While the look is off the parts and the contrast are locked (dmgPartsLocked): they take no change.

#include <cstdint>

#include "render/screens/dmg_screen/dmg_screen_state.h"
#include "state/settings.h"

namespace kirpich {

struct DmgRowOptions {
    int  index  = 0;
    int  count  = 0;
    bool locked = false;

    friend constexpr bool operator==(const DmgRowOptions&, const DmgRowOptions&) = default;
};

// The part a part row turns off and on, in `parts`; the grid for a row that is no part's.
[[nodiscard]] constexpr bool& dmgRowPart(DmgParts& parts, DmgScreenRow row) noexcept {
    switch (row) {
        case DmgScreenRow::TINT:
            return parts.tint;
        case DmgScreenRow::GHOST:
            return parts.ghost;
        case DmgScreenRow::SHADOW:
            return parts.shadow;
        case DmgScreenRow::TEXTURE:
            return parts.texture;
        case DmgScreenRow::GRID:
        case DmgScreenRow::ENABLED:
        case DmgScreenRow::CONTRAST:
            break;
    }
    return parts.grid;
}

// The options `row` offers with the settings `s`.
[[nodiscard]] constexpr DmgRowOptions dmgRowOptions(const Settings& s, DmgScreenRow row) noexcept {
    switch (row) {
        case DmgScreenRow::ENABLED:
            return {.index = static_cast<int>(s.dmg.enabled), .count = dmgCustomOffered(s) ? 3 : 2};
        case DmgScreenRow::CONTRAST:
            return {.index  = static_cast<int>(s.dmg.contrast) - kDmgContrastMin,
                    .count  = kDmgContrastMax - kDmgContrastMin + 1,
                    .locked = dmgPartsLocked(s)};
        case DmgScreenRow::TINT:
        case DmgScreenRow::GHOST:
        case DmgScreenRow::GRID:
        case DmgScreenRow::SHADOW:
        case DmgScreenRow::TEXTURE:
            break;
    }
    DmgParts parts = dmgPartsSelected(s);
    return {.index = dmgRowPart(parts, row) ? 1 : 0, .count = 2, .locked = dmgPartsLocked(s)};
}

// The settings `s` with `row` reading its option at `index`. A part's change makes the custom parts what the rows
// read with that one changed, and the selection custom - or all, when that leaves every part on. The contrast's
// leaves the selection as it is.
[[nodiscard]] constexpr Settings withDmgRowOption(Settings s, DmgScreenRow row, int index) noexcept {
    switch (row) {
        case DmgScreenRow::ENABLED:
            s.dmg.enabled = static_cast<DmgEnabled>(index);
            return s;
        case DmgScreenRow::CONTRAST:
            s.dmg.contrast = static_cast<std::uint8_t>(kDmgContrastMin + index);
            return s;
        case DmgScreenRow::TINT:
        case DmgScreenRow::GHOST:
        case DmgScreenRow::GRID:
        case DmgScreenRow::SHADOW:
        case DmgScreenRow::TEXTURE:
            break;
    }
    DmgParts parts         = dmgPartsSelected(s);
    dmgRowPart(parts, row) = index == 1;
    s.dmg.custom           = parts;
    s.dmg.enabled          = parts == DmgParts{} ? DmgEnabled::ALL : DmgEnabled::CUSTOM;
    return s;
}

}  // namespace kirpich
