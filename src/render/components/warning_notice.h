#pragma once

// A notice with the warning icon: the icon at the left, and the words beside it on two or three lines, the block
// of lines centered on the icon. The dropped-link notice, the notice a player removed from a room sees
// (render/screens/link_notice/) and the icon editor's notice that a file could not be read
// (render/screens/icon_editor/) all draw through it.

#include <cstdint>
#include <span>
#include <string_view>

#include "render/components/warning_icon.h"
#include "render/glyph_extras.h"  // kWarningIconSide
#include "render/tile_atlas.h"
#include "render/types.h"

namespace kirpich::render {

// The icon's top-left corner, in viewport pixels.
inline constexpr int kWarningNoticeIconX = 16;
inline constexpr int kWarningNoticeIconY = 56;

// The air between the icon and the words, one character to the next, and one line to the next.
inline constexpr int kWarningNoticeTextGap    = 8;
inline constexpr int kWarningNoticeGlyphPitch = 8;
inline constexpr int kWarningNoticeLineStep   = 12;

// Where the words start: past the icon and the air beside it.
inline constexpr int kWarningNoticeTextX = kWarningNoticeIconX + kWarningIconSide + kWarningNoticeTextGap;

// The first line's top for `lines` lines: the block centered on the icon's middle, so two lines start at the
// icon's top and three half a line above it.
[[nodiscard]] constexpr int warningNoticeFirstY(int lines) noexcept {
    return kWarningNoticeIconY - (lines - 2) * kWarningNoticeLineStep / 2;
}

// The icon and `lines` as sprites, the icon's first: each line a Glyphs run from kWarningNoticeTextX, the first at
// warningNoticeFirstY and each a kWarningNoticeLineStep below the last.
[[nodiscard]] Sprites WarningNotice(std::span<const std::string_view> lines, const TileAtlas& atlas,
                                    std::uint8_t ramp);

}  // namespace kirpich::render
