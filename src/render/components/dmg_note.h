#pragma once

// The words that say the picture takes the original handheld's look: "(dmg mode)", through the ramp's
// dim font palette. Drawn while the look is ALL or CUSTOM (DmgEnabled, src/state/settings.h); the
// settings screen places it under its display row (SettingsScreen, render/screens/settings/screen.h).

#include <cstdint>
#include <string_view>

#include "render/components/glyphs.h"  // DimGlyphs
#include "render/tile_atlas.h"
#include "render/types.h"
#include "state/settings.h"

namespace kirpich::render {

inline constexpr std::string_view kDmgNote = "(dmg mode)";

// Whether the note is drawn: while the DMG look is not OFF.
[[nodiscard]] constexpr bool dmgNoteShown(const kirpich::Settings& s) noexcept {
    return s.dmg.enabled != kirpich::DmgEnabled::OFF;
}

// The note with its first glyph's top-left at (x, y), one glyph every `pitch` pixels, named as
// DimGlyphs names them; nothing while the mode is off.
[[nodiscard]] inline Sprites DmgNote(const kirpich::Settings& s, int x, int y, int pitch,
                                     const TileAtlas& atlas, std::uint8_t ramp) {
    return dmgNoteShown(s) ? DimGlyphs(kDmgNote, x, y, pitch, atlas, ramp) : Sprites{};
}

}  // namespace kirpich::render
