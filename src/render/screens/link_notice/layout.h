#pragma once

// Where the dropped-link notice and the removed player's notice put their icon and their words, in viewport
// pixels.
//
// The icon on the left, as the end-of-round notice puts its badge, and the words beside it on two
// lines - CONNECTION over DROPPED, or GAME ENDED over BY HOST when a room's host closed the room - because
// the words on one line at the font's pitch are wider than the room beside the icon. The removed player's notice has the same icon in the same place and its
// words on three lines - YOU HAVE BEEN, REMOVED BY, THE HOST - from the same column, the first starting half
// a line above the icon's top, so the three stand around it.

#include <array>
#include <cstdint>
#include <string_view>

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

// The dropped-link notice's two lines, and the same notice's when the room's host closed the room.
inline constexpr std::array<std::string_view, 2> kDroppedNoticeLines{"connection", "dropped"};
inline constexpr std::array<std::string_view, 2> kRoomClosedNoticeLines{"game ended", "by host"};

// The removed player's notice: its three lines, and the first line's top, half a line above the icon's.
inline constexpr std::array<std::string_view, 3> kRemovedNoticeLines{"you have been", "removed by", "the host"};
inline constexpr int kRemovedNoticeFirstY = kLinkNoticeIconY - 6;

// The screen the notice stands in: the Game Boy's, in pixels.
inline constexpr int kLinkNoticeScreenWidth  = 160;
inline constexpr int kLinkNoticeScreenHeight = 144;

static_assert(kLinkNoticeTextX + static_cast<int>(kRemovedNoticeLines[0].size()) * kLinkNoticeGlyphPitch <=
                  kLinkNoticeScreenWidth,
              "the removed notice's longest line ends inside the screen");
static_assert(kLinkNoticeTextX + static_cast<int>(kRoomClosedNoticeLines[0].size()) * kLinkNoticeGlyphPitch <=
                  kLinkNoticeScreenWidth,
              "the closed room's notice ends inside the screen");
static_assert(kRemovedNoticeFirstY + 2 * kLinkNoticeLineStep + kLinkNoticeGlyphPitch <= kLinkNoticeScreenHeight,
              "the removed notice's third line stands inside the screen");

}  // namespace kirpich::render
