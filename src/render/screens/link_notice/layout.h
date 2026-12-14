#pragma once

// Where the dropped-link notice puts its icon and its words, in viewport pixels.
//
// The icon on the left, as the end-of-round notice puts its badge, and the words beside it on two
// lines - CONNECTION over DROPPED - because the two words on one line at the font's pitch are wider
// than the room beside the icon.

#include <cstdint>

namespace kirpich::render {

// The notice's sprite layer draws above its backdrop, and within it the icon's sprites sit beneath the
// words' (Glyphs draws at 20), though the two never overlap.
inline constexpr std::int32_t kLinkNoticeZ           = 10;
inline constexpr int          kLinkNoticeIconSpriteZ = 10;

// The icon's top-left corner and its side.
inline constexpr int kLinkNoticeIconX    = 16;
inline constexpr int kLinkNoticeIconY    = 56;
inline constexpr int kLinkNoticeIconSide = 16;

// The air between the icon and the words, one character to the next, and one line to the next.
inline constexpr int kLinkNoticeTextGap    = 8;
inline constexpr int kLinkNoticeGlyphPitch = 8;
inline constexpr int kLinkNoticeLineStep   = 12;

// Where the words start: past the icon and the air beside it.
inline constexpr int kLinkNoticeTextX = kLinkNoticeIconX + kLinkNoticeIconSide + kLinkNoticeTextGap;

}  // namespace kirpich::render
