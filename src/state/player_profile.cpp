#include "state/player_profile.h"

#include <algorithm>
#include <optional>

#include <spdlog/spdlog.h>

namespace kirpich {

namespace {

// The first byte's flags.
constexpr std::uint8_t kIconEditedFlag   = 0x01;
constexpr std::uint8_t kIconHelpSeenFlag = 0x02;

// Where the username and the icon start in the image.
constexpr std::size_t kNameOffset = 1;
constexpr std::size_t kIconOffset = kNameOffset + kUsernameLength;

// The icon's packing: the shades two bits a pixel, the first pixel of a byte in its low two, then the
// transparent pixels a bit each, the first pixel of a byte in its low bit.
constexpr std::size_t  kBitsPerPixel  = 2;
constexpr std::size_t  kPixelsPerByte = 8 / kBitsPerPixel;
constexpr std::uint8_t kPixelMask     = 0x03;
constexpr std::size_t  kPixelsPerTransparentByte = 8;

// A schema 1 image: the flags, the username and the shades alone.
constexpr std::size_t kProfileV1ImageBytes = 1 + kUsernameLength + kProfileIconShadeBytes;

static_assert(kProfileImageBytes == 105);
static_assert(kProfileV1ImageBytes == 73);
static_assert(kProfileIconPixels % kPixelsPerTransparentByte == 0, "the icon ends on a whole byte");
static_assert(kLightestShade == kPixelMask, "two bits hold every shade");

constexpr std::size_t shiftOf(std::size_t pixel) noexcept {
    return (pixel % kPixelsPerByte) * kBitsPerPixel;
}

constexpr std::size_t transparentByteOf(std::size_t pixel) noexcept {
    return kProfileIconShadeBytes + pixel / kPixelsPerTransparentByte;
}

constexpr std::uint8_t transparentBitOf(std::size_t pixel) noexcept {
    return static_cast<std::uint8_t>(1U << (pixel % kPixelsPerTransparentByte));
}

// A stored username byte as a character: a lowercase letter, a digit, a period, a hyphen or a space as
// itself, an uppercase letter as its lowercase, and anything else as a space.
char nameCharOf(std::uint8_t byte) noexcept {
    const char c = static_cast<char>(byte);
    if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '.' || c == '-' || c == ' ') {
        return c;
    }
    if (c >= 'A' && c <= 'Z') {
        return static_cast<char>(c - 'A' + 'a');
    }
    return ' ';
}

}  // namespace

std::string_view usernameText(const Username& name) noexcept {
    const std::string_view all{name.data(), name.size()};
    const std::size_t      last = all.find_last_not_of(' ');
    return last == std::string_view::npos ? std::string_view{} : all.substr(0, last + 1);
}

std::optional<Username> usernameFromBytes(
    std::span<const std::uint8_t, kUsernameLength> bytes) noexcept {
    Username written{};
    std::transform(bytes.begin(), bytes.end(), written.begin(), nameCharOf);
    return usernameFrom(written);
}

std::array<std::uint8_t, kProfileIconBytes> packIcon(const ProfileIcon& icon) noexcept {
    std::array<std::uint8_t, kProfileIconBytes> packed{};
    for (std::size_t i = 0; i < icon.size(); ++i) {
        if (icon[i] > kLightestShade) {
            packed[transparentByteOf(i)] = static_cast<std::uint8_t>(packed[transparentByteOf(i)] | transparentBitOf(i));
            continue;
        }
        std::uint8_t& byte = packed[i / kPixelsPerByte];
        byte = static_cast<std::uint8_t>(byte | (icon[i] << shiftOf(i)));
    }
    return packed;
}

ProfileIcon unpackIcon(const std::array<std::uint8_t, kProfileIconBytes>& packed) noexcept {
    ProfileIcon icon{};
    for (std::size_t i = 0; i < icon.size(); ++i) {
        icon[i] = (packed[transparentByteOf(i)] & transparentBitOf(i)) != 0
                      ? kTransparentPixel
                      : static_cast<std::uint8_t>((packed[i / kPixelsPerByte] >> shiftOf(i)) & kPixelMask);
    }
    return icon;
}

std::vector<std::byte> migrateProfileV1ToV2(std::vector<std::byte> payload) {
    if (payload.size() != kProfileV1ImageBytes) {
        return payload;
    }
    // An icon that is not the player's own was never shown, so it becomes the blank one; one that is keeps
    // every pixel it had.
    const bool ownIcon = (std::to_integer<std::uint8_t>(payload[0]) & kIconEditedFlag) != 0;
    if (!ownIcon) {
        const auto blank = packIcon(blankProfileIcon());
        payload.resize(kIconOffset);
        for (const std::uint8_t byte : blank) {
            payload.push_back(static_cast<std::byte>(byte));
        }
        return payload;
    }
    payload.resize(kProfileImageBytes, std::byte{0});
    return payload;
}

LinkedProfile linkedProfile(const PlayerProfile& profile, const ProfileFigures& figures,
                            bool showSinglePlayer) noexcept {
    LinkedProfile linked{.name              = profile.name,
                         .iconEdited        = profile.iconEdited,
                         .icon              = profile.icon,
                         .figures           = figures,
                         .singlePlayerShown = showSinglePlayer};
    if (!showSinglePlayer) {
        linked.figures.onePlayerRounds   = 0;
        linked.figures.onePlayerScore    = 0;
        linked.figures.onePlayerLines    = 0;
        linked.figures.onePlayerTetrises = 0;
    }
    return linked;
}

std::array<std::uint8_t, kProfileImageBytes> encodeProfile(const PlayerProfile& profile) {
    std::array<std::uint8_t, kProfileImageBytes> image{};
    image[0] = static_cast<std::uint8_t>((profile.iconEdited ? kIconEditedFlag : 0) |
                                         (profile.iconHelpSeen ? kIconHelpSeenFlag : 0));
    for (std::size_t i = 0; i < kUsernameLength; ++i) {
        image[kNameOffset + i] = static_cast<std::uint8_t>(profile.name ? (*profile.name)[i] : ' ');
    }
    std::ranges::copy(packIcon(profile.icon), image.begin() + kIconOffset);
    return image;
}

bool decodeProfile(std::span<const std::uint8_t> image, PlayerProfile& profile) {
    if (image.size() != kProfileImageBytes) return false;

    PlayerProfile decoded;
    decoded.iconEdited   = (image[0] & kIconEditedFlag) != 0;
    decoded.iconHelpSeen = (image[0] & kIconHelpSeenFlag) != 0;
    decoded.name         = usernameFromBytes(image.subspan<kNameOffset, kUsernameLength>());

    std::array<std::uint8_t, kProfileIconBytes> packed{};
    std::ranges::copy(image.subspan<kIconOffset, kProfileIconBytes>(), packed.begin());
    decoded.icon = unpackIcon(packed);

    profile = decoded;
    return true;
}

bool saveProfile(const PlayerProfile& profile, retropp::SaveStore& store) {
    const auto image = encodeProfile(profile);
    return store.write("profile", kProfileSchemaVersion,
                       std::as_bytes(std::span<const std::uint8_t>(image)));
}

bool loadProfile(retropp::SaveStore& store, PlayerProfile& profile) {
    store.setCurrentVersion(kProfileSchemaVersion);
    store.registerMigration(1, migrateProfileV1ToV2);

    std::optional<retropp::SaveStore::Document> doc;
    try {
        doc = store.read("profile");
    } catch (const retropp::SaveStoreError& error) {
        spdlog::error("profile save is corrupt, running with the defaults: {}", error.what());
        return false;
    }
    if (!doc) return false;  // absent - ordinary first run; leave the defaults

    const std::span<const std::uint8_t> image(
        reinterpret_cast<const std::uint8_t*>(doc->payload.data()), doc->payload.size());
    if (!decodeProfile(image, profile)) {
        spdlog::error("profile save has wrong length {} (expected {}), running with the defaults",
                      doc->payload.size(), kProfileImageBytes);
        return false;
    }
    return true;
}

}  // namespace kirpich
