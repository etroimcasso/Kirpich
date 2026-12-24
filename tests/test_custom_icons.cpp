// The icons a player keeps - behavioral tests over the record and its save document (src/state/custom_icons.h).
//
// Device-free except the store cases, which run through a hermetic SaveStore rooted at a temporary directory.

#include <gtest/gtest.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include <retropp/save_store.h>

#include "state/custom_icons.h"
#include "state/player_profile.h"

namespace {

using kirpich::CustomIcons;
using kirpich::ProfileIcon;

// An icon told from every other by its first pixels: `n` written across them in two bits each.
ProfileIcon iconNumbered(std::size_t n) {
    ProfileIcon icon = kirpich::blankProfileIcon();
    for (std::size_t i = 0; i < 4; ++i) icon[i] = static_cast<std::uint8_t>(n >> (2 * i) & 3);
    return icon;
}

CustomIcons keptOf(std::size_t count) {
    CustomIcons kept;
    for (std::size_t i = 0; i < count; ++i) kept.icons.push_back(iconNumbered(i));
    return kept;
}

class StoreDir {
public:
    explicit StoreDir(std::string_view name)
        : root_(std::filesystem::temp_directory_path() / std::string{name}) {
        std::filesystem::remove_all(root_);
    }
    ~StoreDir() { std::filesystem::remove_all(root_); }
    StoreDir(const StoreDir&)            = delete;
    StoreDir& operator=(const StoreDir&) = delete;

    [[nodiscard]] const std::filesystem::path& path() const { return root_; }

private:
    std::filesystem::path root_;
};

}  // namespace

// ── The record ──────────────────────────────────────────────────────────────────────────────────

TEST(CustomIcons, StartsEmptyAndHoldsTheGridsWorth) {
    EXPECT_TRUE(CustomIcons{}.icons.empty());
    EXPECT_EQ(kirpich::kCustomIconsCapacity, 24u);
}

TEST(CustomIcons, KeepsIconsOldestFirst) {
    CustomIcons kept;
    for (std::size_t i = 0; i < 3; ++i) {
        EXPECT_TRUE(kirpich::addCustomIcon(kept, iconNumbered(i)));
    }
    EXPECT_EQ(kept, keptOf(3));
}

TEST(CustomIcons, KeepsAnIconOnlyOnce) {
    CustomIcons kept = keptOf(3);
    EXPECT_FALSE(kirpich::addCustomIcon(kept, iconNumbered(1)));
    EXPECT_EQ(kept, keptOf(3)) << "nothing changed";
}

TEST(CustomIcons, ABlankIconIsNeverKept) {
    CustomIcons kept = keptOf(2);
    EXPECT_FALSE(kirpich::addCustomIcon(kept, kirpich::blankProfileIcon()));
    EXPECT_EQ(kept, keptOf(2)) << "nothing changed";
    CustomIcons none;
    EXPECT_FALSE(kirpich::addCustomIcon(none, kirpich::blankProfileIcon())) << "not even as the first";
    EXPECT_TRUE(none.icons.empty());
}

TEST(CustomIcons, AFullLibraryKeepsNoMore) {
    CustomIcons kept = keptOf(kirpich::kCustomIconsCapacity);
    EXPECT_FALSE(kirpich::addCustomIcon(kept, iconNumbered(200)));
    EXPECT_EQ(kept.icons.size(), kirpich::kCustomIconsCapacity);
    EXPECT_EQ(kept, keptOf(kirpich::kCustomIconsCapacity));
}

TEST(CustomIcons, ARemovalClosesUp) {
    CustomIcons kept = keptOf(4);
    EXPECT_TRUE(kirpich::removeCustomIcon(kept, 1));
    EXPECT_EQ(kept.icons, (std::vector<ProfileIcon>{iconNumbered(0), iconNumbered(2), iconNumbered(3)}));
    EXPECT_FALSE(kirpich::removeCustomIcon(kept, 3)) << "past the end";
    EXPECT_EQ(kept.icons.size(), 3u);
    EXPECT_TRUE(kirpich::removeCustomIcon(kept, 2));
    EXPECT_EQ(kept.icons, (std::vector<ProfileIcon>{iconNumbered(0), iconNumbered(2)}));
}

TEST(CustomIcons, HoldsAnIconPixelForPixel) {
    const CustomIcons kept = keptOf(3);
    EXPECT_TRUE(kirpich::customIconsHold(kept, iconNumbered(2)));
    ProfileIcon touched = iconNumbered(2);
    touched.back()      = 0;
    EXPECT_FALSE(kirpich::customIconsHold(kept, touched));
    EXPECT_FALSE(kirpich::customIconsHold({}, iconNumbered(0)));
}

// ── The image ───────────────────────────────────────────────────────────────────────────────────

// The count, then each icon as packIcon packs it, 96 bytes apiece.
TEST(CustomIcons, TheImageIsTheCountThenThePackedIcons) {
    const CustomIcons               kept  = keptOf(3);
    const std::vector<std::uint8_t> image = kirpich::encodeCustomIcons(kept);
    ASSERT_EQ(image.size(), 1u + 3u * 96u);
    EXPECT_EQ(image[0], 3);
    for (std::size_t k = 0; k < 3; ++k) {
        const auto packed = kirpich::packIcon(iconNumbered(k));
        EXPECT_TRUE(std::equal(packed.begin(), packed.end(), image.begin() + 1 + 96 * k)) << k;
    }
    EXPECT_EQ(kirpich::encodeCustomIcons({}), std::vector<std::uint8_t>{0}) << "none kept";
}

TEST(CustomIcons, TheImageReadsBack) {
    for (const std::size_t count : {std::size_t{0}, std::size_t{1}, kirpich::kCustomIconsCapacity}) {
        const CustomIcons kept = keptOf(count);
        CustomIcons       read;
        ASSERT_TRUE(kirpich::decodeCustomIcons(kirpich::encodeCustomIcons(kept), read)) << count;
        EXPECT_EQ(read, kept) << count;
    }
}

TEST(CustomIcons, AMalformedImageIsRefusedAndChangesNothing) {
    const CustomIcons         before = keptOf(2);
    std::vector<std::uint8_t> image  = kirpich::encodeCustomIcons(keptOf(3));

    CustomIcons read = before;
    EXPECT_FALSE(kirpich::decodeCustomIcons({}, read)) << "empty";
    image.pop_back();
    EXPECT_FALSE(kirpich::decodeCustomIcons(image, read)) << "a byte short";
    image.push_back(0);
    image.push_back(0);
    EXPECT_FALSE(kirpich::decodeCustomIcons(image, read)) << "a byte long";
    image.pop_back();
    image[0] = 2;
    EXPECT_FALSE(kirpich::decodeCustomIcons(image, read)) << "the count disagrees with the length";

    std::vector<std::uint8_t> tooMany(1 + 25 * 96, 0);
    tooMany[0] = 25;
    EXPECT_FALSE(kirpich::decodeCustomIcons(tooMany, read)) << "past the capacity";
    EXPECT_EQ(read, before);
}

// ── The store ───────────────────────────────────────────────────────────────────────────────────

// The kept icons share the store with the profile, whose schema version differs: each loader declares its own
// version first, so either order reads both.
TEST(CustomIcons, TheStoreKeepsThemBesideTheProfile) {
    const StoreDir dir("kirpich_custom_icons_store_roundtrip");
    auto           store = retropp::SaveStore::atPath(dir.path());

    CustomIcons loaded;
    EXPECT_FALSE(kirpich::loadCustomIcons(store, loaded)) << "nothing kept yet";
    EXPECT_TRUE(loaded.icons.empty());

    const kirpich::PlayerProfile profile{.iconEdited = true, .icon = iconNumbered(9)};
    ASSERT_TRUE(kirpich::saveProfile(profile, store));
    ASSERT_TRUE(kirpich::saveCustomIcons(keptOf(5), store));

    kirpich::PlayerProfile loadedProfile;
    ASSERT_TRUE(kirpich::loadProfile(store, loadedProfile));
    ASSERT_TRUE(kirpich::loadCustomIcons(store, loaded));
    EXPECT_EQ(loaded, keptOf(5));
    ASSERT_TRUE(kirpich::loadProfile(store, loadedProfile));
    EXPECT_EQ(loadedProfile, profile);
}

TEST(CustomIcons, ACorruptDocumentLoadsAsNoneAndKeepsTheFile) {
    const StoreDir dir("kirpich_custom_icons_store_corrupt");
    auto           store = retropp::SaveStore::atPath(dir.path());
    ASSERT_TRUE(kirpich::saveCustomIcons(keptOf(2), store));

    std::filesystem::path file;
    for (const auto& entry : std::filesystem::directory_iterator(store.basePath())) {
        if (entry.is_regular_file() && entry.path().filename().string().starts_with("custom-icons")) {
            file = entry.path();
        }
    }
    ASSERT_FALSE(file.empty());
    std::ofstream(file, std::ios::binary | std::ios::trunc).put('\x01');

    CustomIcons loaded;
    EXPECT_FALSE(kirpich::loadCustomIcons(store, loaded));
    EXPECT_TRUE(loaded.icons.empty());
    EXPECT_TRUE(std::filesystem::exists(file));
}

// A document the store reads whole but whose bytes are not a count and that many icons.
TEST(CustomIcons, AMalformedDocumentLoadsAsNone) {
    const StoreDir dir("kirpich_custom_icons_store_malformed");
    auto           store = retropp::SaveStore::atPath(dir.path());
    const std::vector<std::uint8_t> image{3, 0, 0};
    ASSERT_TRUE(store.write("custom-icons", kirpich::kCustomIconsSchemaVersion,
                            std::as_bytes(std::span<const std::uint8_t>(image))));
    CustomIcons loaded;
    EXPECT_FALSE(kirpich::loadCustomIcons(store, loaded));
    EXPECT_TRUE(loaded.icons.empty());
}
