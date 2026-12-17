// The player's profile: the record, the document it persists in and the form another copy receives it in
// (src/state/player_profile.h), and the three figures read for it (src/systems/profile_figures.h).
//
// Device-free except the store cases, which run through a hermetic SaveStore rooted at a temporary
// directory. The profile is the port's own, so every asserted value comes from the surfaces' stated
// contracts.

#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <limits>
#include <optional>
#include <span>
#include <string>
#include <string_view>

#include <retropp/save_store.h>

#include "state/achievement_state.h"
#include "state/player_profile.h"
#include "state/settings.h"
#include "state/stats_state.h"
#include "systems/achievements.h"
#include "systems/game_context.h"
#include "systems/profile_figures.h"
#include "systems/stats.h"

namespace {

using kirpich::kProfileIconPixels;
using kirpich::kProfileImageBytes;
using kirpich::kUsernameLength;
using kirpich::PlayerProfile;
using kirpich::Username;
using kirpich::ProfileFigures;
using kirpich::systems::profileFigures;

Username nameOf(std::string_view text) {
    Username name;
    name.fill(' ');
    std::copy(text.begin(), text.end(), name.begin());
    return name;
}

// A profile with every field away from its default, and an icon no row or column of which repeats
// another's order, so a pixel written to the wrong place is seen.
PlayerProfile seeded() {
    PlayerProfile p{.name = nameOf("a1.b-2z"), .iconEdited = true};
    for (std::size_t i = 0; i < kProfileIconPixels; ++i) {
        p.icon[i] = static_cast<std::uint8_t>((i * 7 + i / 16) % 4);
    }
    return p;
}

// A store directory of the test's own, empty at the start and gone at the end.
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

TEST(PlayerProfile, ANewProfileHasNoNameAndNoIcon) {
    const PlayerProfile p;
    EXPECT_EQ(p.name, std::nullopt) << "not set, rather than set to nothing";
    EXPECT_FALSE(p.iconEdited);
    EXPECT_EQ(p.icon.size(), 256u);
    EXPECT_TRUE(std::all_of(p.icon.begin(), p.icon.end(), [](std::uint8_t s) { return s == 3; }))
        << "every pixel the lightest shade";
}

TEST(PlayerProfile, AUsernameReadsUpToItsLastCharacter) {
    EXPECT_EQ(kirpich::usernameText(nameOf("mario")), "mario");
    EXPECT_EQ(kirpich::usernameText(nameOf("a b")), "a b") << "a space inside a name is part of it";
    EXPECT_EQ(kirpich::usernameText(nameOf("abcdefgh")), "abcdefgh") << "all eight places";
}

// A name's places make a username unless every one is a space, so "not set" has one form.
TEST(PlayerProfile, EightSpacesAreNoUsername) {
    EXPECT_EQ(kirpich::usernameFrom(nameOf("")), std::nullopt);
    EXPECT_EQ(kirpich::usernameFrom(nameOf("a")), nameOf("a"));
    EXPECT_EQ(kirpich::usernameFrom(nameOf("       b")), nameOf("       b"));

    const auto image = kirpich::encodeProfile(PlayerProfile{});
    EXPECT_EQ(std::string(image.begin() + 1, image.begin() + 9), "        ");
    PlayerProfile loaded = seeded();
    ASSERT_TRUE(kirpich::decodeProfile(image, loaded));
    EXPECT_FALSE(loaded.name.has_value());

    // A name damaged past every character is a name not set.
    auto damaged = kirpich::encodeProfile(seeded());
    for (std::size_t i = 1; i <= kUsernameLength; ++i) damaged[i] = 0xFF;
    ASSERT_TRUE(kirpich::decodeProfile(damaged, loaded));
    EXPECT_FALSE(loaded.name.has_value());
}

// ── The document ────────────────────────────────────────────────────────────────────────────────

// The flag, the name, then the icon with a byte's first pixel in its low two bits. Asserted at named
// offsets, so a moved field or a reversed packing is caught.
TEST(PlayerProfile, TheImageIsTheFlagTheNameAndThePackedIcon) {
    PlayerProfile p{.name = nameOf("z-9"), .iconEdited = true};
    p.icon.fill(0);
    p.icon[0]   = 1;  // byte 9, bits 0-1
    p.icon[1]   = 2;  // byte 9, bits 2-3
    p.icon[3]   = 3;  // byte 9, bits 6-7
    p.icon[16]  = 2;  // the second row's first pixel: byte 13
    p.icon[255] = 1;  // the last pixel: byte 72, bits 6-7

    const auto image = kirpich::encodeProfile(p);
    ASSERT_EQ(image.size(), 73u);
    EXPECT_EQ(image[0], 1u);
    EXPECT_EQ(std::string(image.begin() + 1, image.begin() + 9), "z-9     ");
    EXPECT_EQ(image[9], 0b11'00'10'01u);
    EXPECT_EQ(image[10], 0u);
    EXPECT_EQ(image[13], 0b00'00'00'10u);
    EXPECT_EQ(image[72], 0b01'00'00'00u);

    p.iconEdited = false;
    EXPECT_EQ(kirpich::encodeProfile(p)[0], 0u);
}

TEST(PlayerProfile, DecodingReturnsWhatWasEncoded) {
    PlayerProfile loaded;
    ASSERT_TRUE(kirpich::decodeProfile(kirpich::encodeProfile(seeded()), loaded));
    EXPECT_EQ(loaded, seeded());
    ASSERT_TRUE(kirpich::decodeProfile(kirpich::encodeProfile(PlayerProfile{}), loaded));
    EXPECT_EQ(loaded, PlayerProfile{});
}

TEST(PlayerProfile, AnImageOfTheWrongLengthIsRefused) {
    const auto    image = kirpich::encodeProfile(PlayerProfile{});
    PlayerProfile p     = seeded();
    EXPECT_FALSE(kirpich::decodeProfile(std::span(image).first(kProfileImageBytes - 1), p));
    EXPECT_FALSE(kirpich::decodeProfile({}, p));
    EXPECT_EQ(p, seeded()) << "a refused image changes nothing";
}

TEST(PlayerProfile, ADamagedNameCostsOnlyItsCharacters) {
    auto image = kirpich::encodeProfile(seeded());
    image[0]   = 0xFD;  // every bit but the controls page's: an icon that has been drawn
    image[1]   = 'Q';   // an uppercase letter
    image[2]   = ':';   // a character the name's wheel lacks
    image[3]   = 0xFF;

    PlayerProfile p;
    ASSERT_TRUE(kirpich::decodeProfile(image, p));
    EXPECT_TRUE(p.iconEdited);
    EXPECT_FALSE(p.iconHelpSeen);
    EXPECT_EQ(p.name, nameOf("q  b-2z"));
    EXPECT_EQ(p.icon, seeded().icon);
}

// The profile shares its store with the settings, whose schema version differs: each loader declares its
// own version first, so either order reads both.
TEST(PlayerProfile, TheStoreKeepsTheProfileBesideTheSettings) {
    const StoreDir dir("kirpich_profile_store_roundtrip");
    auto           store = retropp::SaveStore::atPath(dir.path());

    PlayerProfile loaded;
    EXPECT_FALSE(kirpich::loadProfile(store, loaded)) << "no document on a first run";
    EXPECT_EQ(loaded, PlayerProfile{});

    const kirpich::Settings settings{.shadeRamp = 7};
    ASSERT_TRUE(kirpich::saveSettings(settings, store));
    ASSERT_TRUE(kirpich::saveProfile(seeded(), store));

    kirpich::Settings loadedSettings;
    ASSERT_TRUE(kirpich::loadProfile(store, loaded));
    EXPECT_EQ(loaded, seeded());
    ASSERT_TRUE(kirpich::loadSettings(store, loadedSettings));
    EXPECT_EQ(loadedSettings, settings);
}

TEST(PlayerProfile, ACorruptDocumentLeavesTheDefaultsAndTheFile) {
    const StoreDir dir("kirpich_profile_store_corrupt");
    auto           store = retropp::SaveStore::atPath(dir.path());
    ASSERT_TRUE(kirpich::saveProfile(seeded(), store));

    std::filesystem::path file;
    for (const auto& entry : std::filesystem::directory_iterator(store.basePath())) {
        if (entry.is_regular_file() && entry.path().filename().string().starts_with("profile")) {
            file = entry.path();
        }
    }
    ASSERT_FALSE(file.empty());
    std::ofstream(file, std::ios::binary | std::ios::trunc).put('\x01');

    PlayerProfile loaded;
    EXPECT_FALSE(kirpich::loadProfile(store, loaded));
    EXPECT_EQ(loaded, PlayerProfile{});
    EXPECT_TRUE(std::filesystem::exists(file));
}

// ── The packed icon, the name's bytes, and the profile as it is sent ────────────────────────────

// Four pixels a byte, the first in the low two bits.
TEST(PlayerProfile, AnIconPacksFourPixelsToAByteLowBitsFirst) {
    kirpich::ProfileIcon icon{};
    icon[0]   = 1;
    icon[1]   = 2;
    icon[3]   = 3;
    icon[16]  = 2;
    icon[255] = 1;
    std::array<std::uint8_t, 64> packed{};
    packed[0]  = 0b11'00'10'01;
    packed[4]  = 0b00'00'00'10;
    packed[63] = 0b01'00'00'00;
    EXPECT_EQ(kirpich::packIcon(icon), packed);
    EXPECT_EQ(kirpich::unpackIcon(packed), icon);
    EXPECT_EQ(kirpich::unpackIcon(kirpich::packIcon(seeded().icon)), seeded().icon);
}

TEST(PlayerProfile, AUsernameReadFromBytesIsOneTheGameCanDraw) {
    const auto read = [](std::string_view text) {
        std::array<std::uint8_t, kUsernameLength> bytes{};
        std::copy(text.begin(), text.end(), bytes.begin());
        return kirpich::usernameFromBytes(bytes);
    };
    EXPECT_EQ(read("Mario.64"), nameOf("mario.64"));
    EXPECT_EQ(read("a!b\xFF""c   "), nameOf("a b c"));
    EXPECT_EQ(read("        "), std::nullopt);
    EXPECT_EQ(read(""), std::nullopt) << "eight zeros";
}

TEST(PlayerProfile, TheSentProfileIsThePlayersWithTheFiguresGiven) {
    PlayerProfile mine = seeded();
    const ProfileFigures figures{.score = 9, .achievements = 8, .playSeconds = 7};
    const kirpich::LinkedProfile sent = kirpich::linkedProfile(mine, figures);
    EXPECT_EQ(sent.name, mine.name);
    EXPECT_TRUE(sent.iconEdited);
    EXPECT_EQ(sent.icon, mine.icon);
    EXPECT_EQ(sent.figures, figures);

    mine.iconHelpSeen = !mine.iconHelpSeen;
    EXPECT_EQ(kirpich::linkedProfile(mine, figures), sent) << "the editor's flag is the player's own";
    EXPECT_EQ(kirpich::linkedProfile({}, {}), kirpich::LinkedProfile{});
}

// ── The figures ─────────────────────────────────────────────────────────────────────────────────

// The score and the time played fold every table - each game type, heart and two-player - and the time
// is the rounds', never the program's.
TEST(PlayerProfile, TheFiguresReadTheWholeGame) {
    kirpich::StatsState stats;
    stats.typeA[0]                   = {.seconds = 1, .score = 100};
    stats.typeB[3][2]                = {.seconds = 20, .score = 2'000};
    stats.typeCHeart[9][5]           = {.seconds = 300, .score = 30'000};
    stats.twoPlayer[0][1].play       = {.seconds = 4'000, .score = 400'000};
    stats.twoPlayer[3][5].play       = {.seconds = 50'000, .score = 5'000'000};
    stats.applicationSeconds         = 999'999;

    kirpich::AchievementState achievements;
    achievements.unlocked[0].unlocked     = true;
    achievements.unlocked[17].unlocked    = true;
    achievements.unlocked.back().unlocked = true;

    EXPECT_EQ(profileFigures(stats, achievements),
              (ProfileFigures{.score = 5'432'100, .achievements = 3, .playSeconds = 54'321}));
    EXPECT_EQ(profileFigures({}, {}), ProfileFigures{});
}

// The figures are the ones the All Time pages show, so the two screens never disagree.
TEST(PlayerProfile, TheFiguresAreTheStatisticsPages) {
    kirpich::systems::GameContext game;
    game.stats.typeA[4] = {.seconds = 61, .score = std::numeric_limits<std::uint32_t>::max()};
    game.achievements.unlocked[5].unlocked = true;

    const ProfileFigures     figures = profileFigures(game.stats, game.achievements);
    const kirpich::StatSlice all     = kirpich::systems::lifetimeTotals(game.stats, {});
    EXPECT_EQ(figures.score, all.score);
    EXPECT_EQ(figures.playSeconds, all.seconds);
    EXPECT_EQ(figures.achievements, kirpich::systems::achievementsUnlocked(game));
}

// The first byte holds two flags that do not touch each other.
TEST(PlayerProfile, TheControlsPagesFlagHasItsOwnBit) {
    for (const bool edited : {false, true}) {
        for (const bool seen : {false, true}) {
            const PlayerProfile p{.iconEdited = edited, .iconHelpSeen = seen};
            const auto          image = kirpich::encodeProfile(p);
            EXPECT_EQ(image[0], (edited ? 1 : 0) + (seen ? 2 : 0));
            PlayerProfile back;
            ASSERT_TRUE(kirpich::decodeProfile(image, back));
            EXPECT_EQ(back, p);
        }
    }
}
