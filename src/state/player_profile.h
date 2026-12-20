#pragma once

// The player's profile: the name they go by and the icon they draw or choose. The two calls at the bottom
// keep it across launches, and LinkedProfile is the same profile as another copy of the game receives it.
//
// Like the settings and the custom palettes, the profile belongs to the player rather than to the
// machine's state image: it survives the reset chord and outlives a launch, so it lives outside
// GameContext. It persists in its own save document beside the settings and under the same identity.
//
// The three figures a profile shows - the score, the achievements and the time played - are no part of
// PlayerProfile. They are read from the records when a screen asks (profileFigures,
// systems/profile_figures.h). On a LinkedProfile they are a snapshot: what the records held when the two
// copies paired.
//
// The icon holds shades rather than colors, so it is drawn in the palette of whoever is looking at it.
// A shade is numbered as the tile sheets number theirs: 0 the darkest, 3 the lightest. A pixel can also be
// transparent, and then whatever the icon is drawn over shows through it.

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

#include <retropp/save_store.h>

namespace kirpich {

// How many characters a username holds.
inline constexpr std::size_t kUsernameLength = 8;

// The icon's side in pixels, and how many pixels that makes.
inline constexpr int         kProfileIconSide   = 16;
inline constexpr std::size_t kProfileIconPixels = std::size_t{kProfileIconSide} * kProfileIconSide;

// The lightest of the four shades.
inline constexpr std::uint8_t kLightestShade = 3;

// What a transparent pixel holds, one past the lightest shade. A pixel nothing is drawn on holds it.
inline constexpr std::uint8_t kTransparentPixel = kLightestShade + 1;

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

// The username eight stored bytes spell, or nothing when they spell none. An uppercase letter reads as its
// lowercase, and any byte that is not a lowercase letter, a digit, a period, a hyphen or a space reads as a
// space, so a damaged name costs its characters and nothing else.
[[nodiscard]] std::optional<Username> usernameFromBytes(
    std::span<const std::uint8_t, kUsernameLength> bytes) noexcept;

// What stands in a username's place for a player who has not set one.
inline constexpr std::string_view kUnnamedPlayer = "player";

// The icon: one pixel a byte, row by row from the top left, each a shade from 0 to 3 or kTransparentPixel.
using ProfileIcon = std::array<std::uint8_t, kProfileIconPixels>;

// An icon with nothing drawn on it: every pixel transparent.
[[nodiscard]] constexpr ProfileIcon blankProfileIcon() noexcept {
    ProfileIcon icon{};
    icon.fill(kTransparentPixel);
    return icon;
}

// How many bytes a packed icon takes: the shades, two bits a pixel, then which pixels are transparent, one
// bit a pixel.
inline constexpr std::size_t kProfileIconShadeBytes       = kProfileIconPixels / 4;
inline constexpr std::size_t kProfileIconTransparentBytes = kProfileIconPixels / 8;
inline constexpr std::size_t kProfileIconBytes = kProfileIconShadeBytes + kProfileIconTransparentBytes;

// The icon packed as the save document and the link both carry it, and read back. The shades come first, two
// bits a pixel and four pixels a byte, row by row from the top left, a byte's first pixel in its low two bits;
// a transparent pixel's two bits are clear. Then the transparent pixels, one bit a pixel and eight pixels a
// byte in the same order, a byte's first pixel in its low bit, set for a transparent pixel. A pixel past the
// lightest shade packs as transparent.
[[nodiscard]] std::array<std::uint8_t, kProfileIconBytes> packIcon(const ProfileIcon& icon) noexcept;
[[nodiscard]] ProfileIcon unpackIcon(const std::array<std::uint8_t, kProfileIconBytes>& packed) noexcept;

struct PlayerProfile {
    // The player's username, or nothing: they have not set one. What shows a player asks this before it
    // names them, and says who they are some other way when it is empty.
    std::optional<Username> name{};

    // Whether the player has an icon of their own, drawn in the icon editor or taken from the icon library.
    // Until then something else stands for it, and `icon` holds nothing to show.
    bool        iconEdited = false;
    ProfileIcon icon       = blankProfileIcon();

    // Whether the player has closed the icon editor's controls page, which the editor opens on until they
    // have.
    bool iconHelpSeen = false;

    friend constexpr bool operator==(const PlayerProfile&, const PlayerProfile&) = default;
};

// The figures a profile shows, on the Profile screen's three pages and on a player's card. All-Time: the whole
// game's score, how many achievements are earned, and the time played in rounds, in whole seconds with pauses
// left out - not the time the program has been open. Single Player: the rounds, score, lines and tetrises of the
// three game types, heart and not. Multiplayer: the two-player matches, those won and lost, and the rounds played;
// the won-lost record is the won and the lost.
struct ProfileFigures {
    std::uint32_t score        = 0;
    std::size_t   achievements = 0;
    std::uint32_t playSeconds  = 0;

    std::uint32_t onePlayerRounds   = 0;
    std::uint32_t onePlayerScore    = 0;
    std::uint32_t onePlayerLines    = 0;
    std::uint32_t onePlayerTetrises = 0;

    std::uint32_t matches         = 0;
    std::uint32_t matchesWon      = 0;
    std::uint32_t matchesLost     = 0;
    std::uint32_t twoPlayerRounds = 0;

    friend constexpr bool operator==(const ProfileFigures&, const ProfileFigures&) = default;
};

// A player's profile as another copy of the game receives it over the link: who they are and what they
// show, with the figures as they stood when the two copies paired. The icon editor's own flag
// (PlayerProfile::iconHelpSeen) is the player's and does not cross.
struct LinkedProfile {
    std::optional<Username> name{};
    bool                    iconEdited = false;
    ProfileIcon             icon       = blankProfileIcon();
    ProfileFigures          figures{};

    // Whether the one-player figures are shown: false when the player hides them (Settings::hideSinglePlayerStats),
    // and then they cross as zeros and another player sees no Single Player page.
    bool singlePlayerShown = true;

    friend constexpr bool operator==(const LinkedProfile&, const LinkedProfile&) = default;
};

// `profile` as it is sent to another copy, carrying `figures`. With `showSinglePlayer` false the one-player
// figures are zeros and `singlePlayerShown` is false.
[[nodiscard]] LinkedProfile linkedProfile(const PlayerProfile& profile, const ProfileFigures& figures,
                                          bool showSinglePlayer) noexcept;

// The save document: schema version and image size. The name is spelled as a literal at the call sites,
// as the other documents' are.
//
// 105 bytes:
//
//   0       two flags: bit 0, iconEdited; bit 1, the icon editor's controls page has been closed. The rest
//           are written clear and not read
//   1-8     the username, a character a byte; eight spaces when the player has not set one
//   9-104   the icon, as packIcon packs it
//
// The username is read back through usernameFromBytes, so eight spaces read as no username.
//
// A schema 1 document, from before icons had transparent pixels, is 73 bytes: the same, with the icon's shades
// alone. Loading one adds the transparent pixels: none on an icon of the player's own, so it looks as it did,
// and every pixel on one that is not, so the editor opens on a transparent canvas.
inline constexpr std::uint32_t kProfileSchemaVersion = 2;
inline constexpr std::size_t   kProfileImageBytes    = 1 + kUsernameLength + kProfileIconBytes;

// A schema 1 image raised to schema 2, as loadProfile does on reading one. An image of any other length is
// returned as it came, and decodeProfile then refuses it.
[[nodiscard]] std::vector<std::byte> migrateProfileV1ToV2(std::vector<std::byte> payload);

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
