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
#include <vector>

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
// another's order, so a pixel written to the wrong place is seen. Its pixels take all four shades and
// transparent.
PlayerProfile seeded() {
    PlayerProfile p{.name = nameOf("a1.b-2z"), .iconEdited = true};
    for (std::size_t i = 0; i < kProfileIconPixels; ++i) {
        p.icon[i] = static_cast<std::uint8_t>((i * 7 + i / 16) % 5);
    }
    return p;
}

// `image` as the store holds a payload.
std::vector<std::byte> bytesOf(std::span<const std::uint8_t> image) {
    std::vector<std::byte> out;
    for (const std::uint8_t b : image) out.push_back(static_cast<std::byte>(b));
    return out;
}

// A schema 1 image: the flags, the name, and the shades two bits a pixel with nothing transparent.
std::vector<std::byte> versionOneImage(const PlayerProfile& p) {
    const auto image = kirpich::encodeProfile(p);
    return bytesOf(std::span(image).first(73));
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
    EXPECT_TRUE(std::all_of(p.icon.begin(), p.icon.end(), [](std::uint8_t s) { return s == 4; }))
        << "every pixel transparent";
    EXPECT_EQ(kirpich::kTransparentPixel, 4u) << "one past the lightest shade";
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

// The flag, the name, then the icon's shades with a byte's first pixel in its low two bits, then its transparent
// pixels with a byte's first pixel in its low bit. Asserted at named offsets, so a moved field or a reversed
// packing is caught.
TEST(PlayerProfile, TheImageIsTheFlagTheNameAndThePackedIcon) {
    PlayerProfile p{.name = nameOf("z-9"), .iconEdited = true};
    p.icon.fill(0);
    p.icon[0]   = 1;  // byte 9, bits 0-1
    p.icon[1]   = 2;  // byte 9, bits 2-3
    p.icon[2]   = 4;  // transparent: byte 9, bits 4-5 clear, and byte 73, bit 2
    p.icon[3]   = 3;  // byte 9, bits 6-7
    p.icon[16]  = 2;  // the second row's first pixel: byte 13
    p.icon[255] = 1;  // the last pixel: byte 72, bits 6-7
    p.icon[254] = 4;  // byte 104, bit 6

    const auto image = kirpich::encodeProfile(p);
    ASSERT_EQ(image.size(), 105u);
    EXPECT_EQ(image[0], 1u);
    EXPECT_EQ(std::string(image.begin() + 1, image.begin() + 9), "z-9     ");
    EXPECT_EQ(image[9], 0b11'00'10'01u);
    EXPECT_EQ(image[10], 0u);
    EXPECT_EQ(image[13], 0b00'00'00'10u);
    EXPECT_EQ(image[72], 0b01'00'00'00u);
    EXPECT_EQ(image[73], 0b0000'0100u);
    EXPECT_EQ(image[74], 0u);
    EXPECT_EQ(image[104], 0b0100'0000u);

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

// Four shades a byte, the first in the low two bits; then eight transparent pixels a byte, the first in the low
// bit.
TEST(PlayerProfile, AnIconPacksFourPixelsToAByteLowBitsFirst) {
    kirpich::ProfileIcon icon{};
    icon[0]   = 1;
    icon[1]   = 2;
    icon[3]   = 3;
    icon[9]   = 4;
    icon[16]  = 2;
    icon[255] = 1;
    std::array<std::uint8_t, 96> packed{};
    packed[0]  = 0b11'00'10'01;
    packed[4]  = 0b00'00'00'10;
    packed[63] = 0b01'00'00'00;
    packed[65] = 0b0000'0010;  // pixel 9: the second byte of the transparent pixels, bit 1
    EXPECT_EQ(kirpich::packIcon(icon), packed);
    EXPECT_EQ(kirpich::unpackIcon(packed), icon);
    EXPECT_EQ(kirpich::unpackIcon(kirpich::packIcon(seeded().icon)), seeded().icon);
    EXPECT_EQ(kirpich::unpackIcon(kirpich::packIcon(kirpich::blankProfileIcon())), kirpich::blankProfileIcon());
}

// A pixel past the lightest shade has no shade to keep, so it is transparent once packed.
TEST(PlayerProfile, APixelPastTheShadesPacksAsTransparent) {
    kirpich::ProfileIcon icon{};
    icon[5] = 9;
    EXPECT_EQ(kirpich::unpackIcon(kirpich::packIcon(icon))[5], kirpich::kTransparentPixel);
}

// ── A document from before transparent pixels ──────────────────────────────────────────────────

// An icon of the player's own keeps every pixel it had, and has none transparent.
TEST(PlayerProfile, AnOldDocumentsOwnIconKeepsItsPixels) {
    PlayerProfile old{.name = nameOf("luigi"), .iconEdited = true, .iconHelpSeen = true};
    for (std::size_t i = 0; i < kProfileIconPixels; ++i) {
        old.icon[i] = static_cast<std::uint8_t>((i * 3 + i / 16) % 4);
    }
    const std::vector<std::byte> raised = kirpich::migrateProfileV1ToV2(versionOneImage(old));
    ASSERT_EQ(raised.size(), kProfileImageBytes);

    std::vector<std::uint8_t> image;
    for (const std::byte b : raised) image.push_back(std::to_integer<std::uint8_t>(b));
    PlayerProfile loaded;
    ASSERT_TRUE(kirpich::decodeProfile(image, loaded));
    EXPECT_EQ(loaded, old);
}

// An icon that was not the player's own was never shown; it becomes the blank one, so the editor opens on a
// transparent canvas. The name and the flags are kept.
TEST(PlayerProfile, AnOldDocumentsUnusedIconBecomesTransparent) {
    PlayerProfile old{.name = nameOf("dana"), .iconEdited = false, .iconHelpSeen = true};
    old.icon.fill(kirpich::kLightestShade);
    const std::vector<std::byte> raised = kirpich::migrateProfileV1ToV2(versionOneImage(old));
    ASSERT_EQ(raised.size(), kProfileImageBytes);

    std::vector<std::uint8_t> image;
    for (const std::byte b : raised) image.push_back(std::to_integer<std::uint8_t>(b));
    PlayerProfile loaded;
    ASSERT_TRUE(kirpich::decodeProfile(image, loaded));
    EXPECT_EQ(loaded.name, old.name);
    EXPECT_FALSE(loaded.iconEdited);
    EXPECT_TRUE(loaded.iconHelpSeen);
    EXPECT_EQ(loaded.icon, kirpich::blankProfileIcon());
}

// The step is for a schema 1 image alone; anything else passes through for the decoder to refuse.
TEST(PlayerProfile, TheOldDocumentStepLeavesOtherLengthsAlone) {
    const std::vector<std::byte> odd(40, std::byte{7});
    EXPECT_EQ(kirpich::migrateProfileV1ToV2(odd), odd);
}

// A schema 1 document in the store loads at schema 2.
TEST(PlayerProfile, TheStoreRaisesAnOldDocument) {
    const StoreDir dir("kirpich_profile_store_v1");
    auto           store = retropp::SaveStore::atPath(dir.path());
    PlayerProfile  old{.name = nameOf("old"), .iconEdited = true};
    old.icon.fill(2);
    const std::vector<std::byte> v1 = versionOneImage(old);
    store.setCurrentVersion(1);
    ASSERT_TRUE(store.write("profile", 1, v1));

    PlayerProfile loaded;
    ASSERT_TRUE(kirpich::loadProfile(store, loaded));
    EXPECT_EQ(loaded, old);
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
    const kirpich::LinkedProfile sent = kirpich::linkedProfile(mine, figures, true);
    EXPECT_EQ(sent.name, mine.name);
    EXPECT_TRUE(sent.iconEdited);
    EXPECT_EQ(sent.icon, mine.icon);
    EXPECT_EQ(sent.figures, figures);
    EXPECT_TRUE(sent.singlePlayerShown);

    mine.iconHelpSeen = !mine.iconHelpSeen;
    EXPECT_EQ(kirpich::linkedProfile(mine, figures, true), sent) << "the editor's flag is the player's own";
    EXPECT_EQ(kirpich::linkedProfile({}, {}, true), kirpich::LinkedProfile{});
}

// A player who hides their one-player figures sends them as zeros, says so, and sends every other figure as it is.
TEST(PlayerProfile, HiddenOnePlayerFiguresAreSentAsZeros) {
    const ProfileFigures figures{.score             = 9,
                                 .achievements      = 8,
                                 .playSeconds       = 7,
                                 .onePlayerRounds   = 6,
                                 .onePlayerScore    = 5,
                                 .onePlayerLines    = 4,
                                 .onePlayerTetrises = 3,
                                 .matches           = 12,
                                 .matchesWon        = 7,
                                 .matchesLost       = 5,
                                 .twoPlayerRounds   = 40};
    const kirpich::LinkedProfile hidden = kirpich::linkedProfile(seeded(), figures, false);
    EXPECT_FALSE(hidden.singlePlayerShown);
    EXPECT_EQ(hidden.figures, (ProfileFigures{.score           = 9,
                                              .achievements    = 8,
                                              .playSeconds     = 7,
                                              .matches         = 12,
                                              .matchesWon      = 7,
                                              .matchesLost     = 5,
                                              .twoPlayerRounds = 40}));

    const kirpich::LinkedProfile shown = kirpich::linkedProfile(seeded(), figures, true);
    EXPECT_TRUE(shown.singlePlayerShown);
    EXPECT_EQ(shown.figures, figures);
}

// ── The figures ─────────────────────────────────────────────────────────────────────────────────

// The score and the time played fold every table - each game type, heart and two-player - and the time
// is the rounds', never the program's. The one-player figures fold the three game types, heart and not, and
// the two-player ones every two-player table.
TEST(PlayerProfile, TheFiguresReadTheWholeGame) {
    kirpich::StatsState stats;
    stats.typeA[0]             = {.rounds = 1, .seconds = 1, .score = 100, .lines = 10, .tetrises = 1};
    stats.typeB[3][2]          = {.rounds = 2, .seconds = 20, .score = 2'000, .lines = 20, .tetrises = 2};
    stats.typeCHeart[9][5]     = {.rounds = 4, .seconds = 300, .score = 30'000, .lines = 40, .tetrises = 4};
    stats.twoPlayer[0][1].play = {.rounds = 8, .seconds = 4'000, .score = 400'000, .lines = 80, .tetrises = 8};
    stats.twoPlayer[3][5].play = {.rounds = 16, .seconds = 50'000, .score = 5'000'000, .lines = 160};
    stats.twoPlayer[0][1].match.matches     = 3;
    stats.twoPlayer[0][1].match.matchesWon  = 2;
    stats.twoPlayer[0][1].match.matchesLost = 1;
    stats.twoPlayer[3][5].match.matches     = 5;
    stats.twoPlayer[3][5].match.matchesWon  = 1;
    stats.twoPlayer[3][5].match.matchesLost = 3;
    stats.applicationSeconds   = 999'999;

    kirpich::AchievementState achievements;
    achievements.unlocked[0].unlocked     = true;
    achievements.unlocked[17].unlocked    = true;
    achievements.unlocked.back().unlocked = true;

    EXPECT_EQ(profileFigures(stats, achievements), (ProfileFigures{.score             = 5'432'100,
                                                                   .achievements      = 3,
                                                                   .playSeconds       = 54'321,
                                                                   .onePlayerRounds   = 7,
                                                                   .onePlayerScore    = 32'100,
                                                                   .onePlayerLines    = 70,
                                                                   .onePlayerTetrises = 7,
                                                                   .matches           = 8,
                                                                   .matchesWon        = 3,
                                                                   .matchesLost       = 4,
                                                                   .twoPlayerRounds   = 24}));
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
