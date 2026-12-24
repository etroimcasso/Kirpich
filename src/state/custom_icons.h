#pragma once

// The icons a player has kept, saved from the icon editor's canvas. They are the player's rather than the
// machine's, like the profile: they survive the reset chord and a launch, live outside GameContext, and persist
// in a document of their own beside the profile's. The icon library offers them under `custom`, beside the
// game's own faces (render/screens/icon_library/icon_library.h).
//
// An icon is held here at most once: keeping one the library holds already, pixel for pixel, keeps nothing. A blank
// icon, every pixel transparent, is never kept.

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

#include <retropp/save_store.h>

#include "state/player_profile.h"  // ProfileIcon, kProfileIconBytes

namespace kirpich {

// How many icons the custom library holds: as many as the icon library's grid shows.
inline constexpr std::size_t kCustomIconsCapacity = 24;

struct CustomIcons {
    std::vector<ProfileIcon> icons;  // in the order they were kept, oldest first; never more than the capacity

    friend bool operator==(const CustomIcons&, const CustomIcons&) = default;
};

// Whether `icons` holds `icon`, pixel for pixel.
[[nodiscard]] bool customIconsHold(const CustomIcons& icons, const ProfileIcon& icon) noexcept;

// Keep `icon`: appended last. Answers false, changing nothing, when it is blank (blankProfileIcon), held already, or
// the library is full.
bool addCustomIcon(CustomIcons& icons, const ProfileIcon& icon);

// Let the icon at `index` go; the ones after it close up. Answers false, changing nothing, past the end.
bool removeCustomIcon(CustomIcons& icons, std::size_t index);

// The save document: "custom-icons", version 1. The name is spelled as a literal at the call sites, as the other
// documents' are. 1 + 96 x N bytes, for N icons:
//
//   0      N, how many icons follow, at most kCustomIconsCapacity
//   1-     each icon as packIcon packs it, kProfileIconBytes each, oldest first
inline constexpr std::uint32_t kCustomIconsSchemaVersion = 1;

[[nodiscard]] std::vector<std::uint8_t> encodeCustomIcons(const CustomIcons& icons);

// Decode an image into `icons`. Returns false and leaves `icons` untouched unless the image is a count within the
// capacity followed by exactly that many packed icons.
[[nodiscard]] bool decodeCustomIcons(std::span<const std::uint8_t> image, CustomIcons& icons);

// Persist as document "custom-icons" at the current schema version. Returns whatever the atomic write reports.
bool saveCustomIcons(const CustomIcons& icons, retropp::SaveStore& store);

// Load from the store. Absent (nothing kept yet) -> leave `icons` as it is, return false. Present and valid ->
// decode, return true. Corrupt or malformed -> log an error, leave `icons` as it is, leave the file in place,
// return false.
//
// Declares this document's schema version on the store immediately before reading, because the version is the
// store's rather than the document's (src/state/settings.h says the same).
bool loadCustomIcons(retropp::SaveStore& store, CustomIcons& icons);

}  // namespace kirpich
