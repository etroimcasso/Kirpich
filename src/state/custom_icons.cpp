#include "state/custom_icons.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <limits>
#include <optional>
#include <utility>

#include <spdlog/spdlog.h>

namespace kirpich {

namespace {

// Where the first icon starts in the image, after the count.
constexpr std::size_t kIconsOffset = 1;

static_assert(kCustomIconsCapacity <= std::numeric_limits<std::uint8_t>::max(), "the count fits its one byte");
static_assert(kProfileIconBytes == 96);

}  // namespace

bool customIconsHold(const CustomIcons& icons, const ProfileIcon& icon) noexcept {
    return std::find(icons.icons.begin(), icons.icons.end(), icon) != icons.icons.end();
}

bool addCustomIcon(CustomIcons& icons, const ProfileIcon& icon) {
    if (icon == blankProfileIcon() || icons.icons.size() >= kCustomIconsCapacity || customIconsHold(icons, icon)) {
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

std::vector<std::uint8_t> encodeCustomIcons(const CustomIcons& icons) {
    std::vector<std::uint8_t> image;
    image.reserve(kIconsOffset + icons.icons.size() * kProfileIconBytes);
    image.push_back(static_cast<std::uint8_t>(icons.icons.size()));
    for (const ProfileIcon& icon : icons.icons) {
        const auto packed = packIcon(icon);
        image.insert(image.end(), packed.begin(), packed.end());
    }
    return image;
}

bool decodeCustomIcons(std::span<const std::uint8_t> image, CustomIcons& icons) {
    if (image.empty()) return false;
    const std::size_t count = image[0];
    if (count > kCustomIconsCapacity || image.size() != kIconsOffset + count * kProfileIconBytes) return false;

    CustomIcons decoded;
    decoded.icons.reserve(count);
    for (std::size_t i = 0; i < count; ++i) {
        std::array<std::uint8_t, kProfileIconBytes> packed{};
        std::ranges::copy(image.subspan(kIconsOffset + i * kProfileIconBytes, kProfileIconBytes), packed.begin());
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
