#pragma once

// The player's profile: the name they go by and the icon they draw. The two calls at the bottom keep it
// across launches.
//
// Like the settings and the custom palettes, the profile belongs to the player rather than to the
// machine's state image: it survives the reset chord and outlives a launch, so it lives outside
// GameContext. It persists in its own save document beside the settings and under the same identity.
//
// The three figures a profile shows - the score, the achievements and the time played - are not here.
// They are read from the records when a screen asks (profileFigures, systems/profile_figures.h).
//
// The icon holds shades rather than colors, so it is drawn in the palette of whoever is looking at it.
// A shade is numbered as the tile sheets number theirs: 0 the darkest, 3 the lightest.

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>

#include <retropp/save_store.h>

namespace kirpich {

// How many characters a username holds.
inline constexpr std::size_t kUsernameLength = 8;

// The icon's side in pixels, and how many pixels that makes.
inline constexpr int         kProfileIconSide   = 16;
inline constexpr std::size_t kProfileIconPixels = std::size_t{kProfileIconSide} * kProfileIconSide;

// The lightest of the four shades, which a pixel nothing is drawn on holds.
inline constexpr std::uint8_t kLightestShade = 3;

// A username: eight characters, each a lowercase letter, a digit, a period, a hyphen or a space, padded
// on the right with spaces, and never all spaces. A player with none has no Username at all
// (PlayerProfile::name).
using Username = std::array<char, kUsernameLength>;

// The username `written` spells, or nothing when every place is a space: what a name's eight places make,
// whether a player wrote them or a document held them.
[[nodiscard]] constexpr std::optional<Username> usernameFrom(const Username& written) noexcept {
    for (const char c : written) {
        if (c != ' ') return written;
    }
    return std::nullopt;
}

// A username as the text a screen reads: its characters up to the last that is not a space. The view
// points into `name` and is valid while it is unchanged.
[[nodiscard]] std::string_view usernameText(const Username& name) noexcept;

// What stands in a username's place for a player who has not set one.
inline constexpr std::string_view kUnnamedPlayer = "player";

// The icon: one shade a pixel, 0 to 3, row by row from the top left.
using ProfileIcon = std::array<std::uint8_t, kProfileIconPixels>;

// An icon with nothing drawn on it: every pixel the lightest shade.
[[nodiscard]] constexpr ProfileIcon blankProfileIcon() noexcept {
    ProfileIcon icon{};
    icon.fill(kLightestShade);
    return icon;
}

struct PlayerProfile {
    // The player's username, or nothing: they have not set one. What shows a player asks this before it
    // names them, and says who they are some other way when it is empty.
    std::optional<Username> name{};

    // Whether the player has drawn the icon. Until then something else stands for it, and `icon` holds
    // nothing to show.
    bool        iconEdited = false;
    ProfileIcon icon       = blankProfileIcon();

    // Whether the player has closed the icon editor's controls page, which the editor opens on until they have.
    bool iconHelpSeen = false;

    friend constexpr bool operator==(const PlayerProfile&, const PlayerProfile&) = default;
};

// The save document: schema version and image size. The name is spelled as a literal at the call sites,
// as the other documents' are.
//
// 73 bytes:
//
//   0      two flags: bit 0, the icon has been drawn; bit 1, the icon editor's controls page has been closed.
//          The rest are written clear and not read
//   1-8    the username, a character a byte; eight spaces when the player has not set one
//   9-72   the icon, two bits a pixel and four pixels a byte, row by row from the top left; a byte's
//          first pixel is in its low two bits
//
// On the way in an uppercase letter of the username reads as its lowercase, and any other byte that is
// not a lowercase letter, a digit, a period, a hyphen or a space reads as a space, so a damaged name
// costs its characters and nothing else. Eight spaces read as no username.
inline constexpr std::uint32_t kProfileSchemaVersion = 1;
inline constexpr std::size_t   kProfileIconBytes     = kProfileIconPixels / 4;
inline constexpr std::size_t   kProfileImageBytes    = 1 + kUsernameLength + kProfileIconBytes;

[[nodiscard]] std::array<std::uint8_t, kProfileImageBytes> encodeProfile(const PlayerProfile& profile);

// Decode an image into `profile`. Returns false and leaves `profile` untouched unless the image is
// exactly the length this build writes.
[[nodiscard]] bool decodeProfile(std::span<const std::uint8_t> image, PlayerProfile& profile);

// Persist the profile as document "profile" at the current schema version. Returns whatever the atomic
// write reports.
bool saveProfile(const PlayerProfile& profile, retropp::SaveStore& store);

// Load the profile from the store. Absent document (ordinary first run) -> leave the defaults, return
// false. Present and valid -> decode, return true. Corrupt or wrong length -> log an error, leave the
// defaults, leave the file in place, return false.
//
// Declares this document's schema version on the store immediately before reading, because the version
// is the store's rather than the document's (src/state/settings.h says the same).
bool loadProfile(retropp::SaveStore& store, PlayerProfile& profile);

}  // namespace kirpich
