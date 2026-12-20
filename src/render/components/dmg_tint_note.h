#pragma once

// The words that say the palette is held by the DMG look's tint: "(dmg tint)", through the ramp's dim
// font palette. Drawn while the palette is locked (paletteLocked, src/state/settings.h); the settings
// screen places it under its palette row, where the rotation note otherwise stands
// (SettingsScreen, render/screens/settings/screen.h).

#include <cstdint>
#include <string_view>

#include "render/components/glyphs.h"  // DimGlyphs
#include "render/tile_atlas.h"
#include "render/types.h"
#include "state/settings.h"

namespace kirpich::render {

inline constexpr std::string_view kDmgTintNote = "(dmg tint)";

// Whether the note is drawn: while the DMG look draws its tint and so holds the palette.
[[nodiscard]] constexpr bool dmgTintNoteShown(const kirpich::Settings& s) noexcept {
    return kirpich::paletteLocked(s);
}

// The note with its first glyph's top-left at (x, y), one glyph every `pitch` pixels, named as
// DimGlyphs names them; nothing while the palette is not locked.
[[nodiscard]] inline Sprites DmgTintNote(const kirpich::Settings& s, int x, int y, int pitch,
                                         const TileAtlas& atlas, std::uint8_t ramp) {
    return dmgTintNoteShown(s) ? DimGlyphs(kDmgTintNote, x, y, pitch, atlas, ramp) : Sprites{};
}

}  // namespace kirpich::render
