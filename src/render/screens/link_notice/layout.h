#pragma once

// What the dropped-link notice and the removed player's notice say, and the layer they draw in. Where the icon and
// the words stand is the warning notice's (WarningNotice, render/components/warning_notice.h).
//
// The icon on the left, as the end-of-round notice puts its badge, and the words beside it on two
// lines - CONNECTION over DROPPED, or GAME ENDED over BY HOST when a room's host closed the room - because
// the words on one line at the font's pitch are wider than the room beside the icon. The removed player's notice
// has the same icon in the same place and its words on three lines - YOU HAVE BEEN, REMOVED BY, THE HOST - from
// the same column, the first starting half a line above the icon's top, so the three stand around it.

#include <array>
#include <cstdint>
#include <string_view>

#include "render/components/warning_notice.h"

namespace kirpich::render {

// The notice's sprite layer draws above its backdrop.
inline constexpr std::int32_t kLinkNoticeZ = 10;

// The dropped-link notice's two lines, and the same notice's when the room's host closed the room.
inline constexpr std::array<std::string_view, 2> kDroppedNoticeLines{"connection", "dropped"};
inline constexpr std::array<std::string_view, 2> kRoomClosedNoticeLines{"game ended", "by host"};

// The removed player's notice's three lines.
inline constexpr std::array<std::string_view, 3> kRemovedNoticeLines{"you have been", "removed by", "the host"};

// The screen the notice stands in: the Game Boy's, in pixels.
inline constexpr int kLinkNoticeScreenWidth  = 160;
inline constexpr int kLinkNoticeScreenHeight = 144;

static_assert(kWarningNoticeTextX + static_cast<int>(kRemovedNoticeLines[0].size()) * kWarningNoticeGlyphPitch <=
                  kLinkNoticeScreenWidth,
              "the removed notice's longest line ends inside the screen");
static_assert(kWarningNoticeTextX + static_cast<int>(kRoomClosedNoticeLines[0].size()) * kWarningNoticeGlyphPitch <=
                  kLinkNoticeScreenWidth,
              "the closed room's notice ends inside the screen");
static_assert(warningNoticeFirstY(static_cast<int>(kRemovedNoticeLines.size())) +
                      2 * kWarningNoticeLineStep + kWarningNoticeGlyphPitch <=
                  kLinkNoticeScreenHeight,
              "the removed notice's third line stands inside the screen");

}  // namespace kirpich::render
