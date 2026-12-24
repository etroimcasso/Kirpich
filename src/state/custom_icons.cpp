#include "state/custom_icons.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <optional>
#include <utility>

#include <spdlog/spdlog.h>

namespace kirpich {

namespace {

// A version 1 image's count byte, ahead of its icons.
constexpr std::size_t kV1CountBytes = 1;

static_assert(kProfileIconBytes == 96);

}  // namespace

bool customIconsHold(const CustomIcons& icons, const ProfileIcon& icon) noexcept {
    return std::find(icons.icons.begin(), icons.icons.end(), icon) != icons.icons.end();
}

bool addCustomIcon(CustomIcons& icons, const ProfileIcon& icon) {
    if (icon == blankProfileIcon() || customIconsHold(icons, icon)) {
        return false;
    }
    icons.icons.push_back(icon);
    return true;
}

bool removeCustomIcon(CustomIcons& icons, std::size_t index) {
    if (index >= icons.icons.size()) {
        return false;
    }
    icons.icons.erase(icons.icons.begin() + static_cast<std::ptrdiff_t>(index));
    return true;
}

std::vector<std::byte> migrateCustomIconsV1ToV2(std::vector<std::byte> payload) {
    if (payload.empty() ||
        payload.size() != kV1CountBytes + std::to_integer<std::size_t>(payload[0]) * kProfileIconBytes) {
        return payload;
    }
    payload.erase(payload.begin());
    return payload;
}

std::vector<std::uint8_t> encodeCustomIcons(const CustomIcons& icons) {
    std::vector<std::uint8_t> image;
    image.reserve(icons.icons.size() * kProfileIconBytes);
    for (const ProfileIcon& icon : icons.icons) {
        const auto packed = packIcon(icon);
        image.insert(image.end(), packed.begin(), packed.end());
    }
    return image;
}

bool decodeCustomIcons(std::span<const std::uint8_t> image, CustomIcons& icons) {
    if (image.size() % kProfileIconBytes != 0) return false;
    const std::size_t count = image.size() / kProfileIconBytes;

    CustomIcons decoded;
    decoded.icons.reserve(count);
    for (std::size_t i = 0; i < count; ++i) {
        std::array<std::uint8_t, kProfileIconBytes> packed{};
        std::ranges::copy(image.subspan(i * kProfileIconBytes, kProfileIconBytes), packed.begin());
        decoded.icons.push_back(unpackIcon(packed));
    }

    icons = std::move(decoded);
    return true;
}

bool saveCustomIcons(const CustomIcons& icons, retropp::SaveStore& store) {
    const std::vector<std::uint8_t> image = encodeCustomIcons(icons);
    return store.write("custom-icons", kCustomIconsSchemaVersion,
                       std::as_bytes(std::span<const std::uint8_t>(image)));
}

bool loadCustomIcons(retropp::SaveStore& store, CustomIcons& icons) {
    store.setCurrentVersion(kCustomIconsSchemaVersion);
    store.registerMigration(1, migrateCustomIconsV1ToV2);

    std::optional<retropp::SaveStore::Document> doc;
    try {
        doc = store.read("custom-icons");
    } catch (const retropp::SaveStoreError& error) {
        spdlog::error("custom icons save is corrupt, running with none: {}", error.what());
        return false;
    }
    if (!doc) return false;  // absent - nothing kept yet

    const std::span<const std::uint8_t> image(
        reinterpret_cast<const std::uint8_t*>(doc->payload.data()), doc->payload.size());
    if (!decodeCustomIcons(image, icons)) {
        spdlog::error("custom icons save is malformed ({} bytes), running with none", doc->payload.size());
        return false;
    }
    return true;
}

}  // namespace kirpich
