// Statistics: the table, its wire codec, the folds that read it back, and the duration text.
//
// The tables are the port's own - no cartridge address, no fixture to check against - so these cases
// are written against the contract the header states: what a slice holds, what the image looks like,
// how a rollup is computed from the slices, and which slice a longest round names.

#include <filesystem>
#include <fstream>
#include <span>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include <retropp/save_store.h>

#include "state/high_score_persistence.h"
#include "state/stats_persistence.h"
#include "state/stats_state.h"
#include "systems/stats.h"

using kirpich::GameType;
using kirpich::StatSlice;
using kirpich::StatsState;

namespace {

// The whole-game folds' filters with the players row at `all`: one per heart choice.
constexpr kirpich::StatFilter kCartridgeTables{.heart = kirpich::StatScope::NORMAL};
constexpr kirpich::StatFilter kHeartTables{.heart = kirpich::StatScope::HEART};
constexpr kirpich::StatFilter kEveryTable{.heart = kirpich::StatScope::ALL};

// A slice whose every field is distinct and derived from its position, so a codec that transposes two
// indices or two fields cannot round-trip by accident.
StatSlice sliceAt(std::uint32_t seed) {
    StatSlice slice{.rounds              = seed + 1,
                    .seconds             = seed + 2,
                    .longestRoundSeconds = seed + 3,
                    .drops               = seed + 4,
                    .score               = seed + 5,
                    .lines               = seed + 6,
                    .singles             = seed + 7,
                    .doubles             = seed + 8,
                    .triples             = seed + 9,
                    .tetrises            = seed + 10};
    for (std::size_t kind = 0; kind < kirpich::kPieceKindCount; ++kind) {
        slice.pieces[kind] = seed + 11 + static_cast<std::uint32_t>(kind);
    }
    return slice;
}

StatsState populated() {
    StatsState stats;
    std::uint32_t seed = 100;
    for (std::size_t level = 0; level < kirpich::kStatLevels; ++level) {
        stats.typeA[level] = sliceAt(seed);
        seed += 100;
        for (std::size_t variant = 0; variant < kirpich::kStatVariants; ++variant) {
            stats.typeB[level][variant] = sliceAt(seed);
            seed += 100;
            stats.typeC[level][variant] = sliceAt(seed);
            seed += 100;
        }
    }
    stats.applicationSeconds = 987654;
    for (std::size_t music = 0; music < kirpich::kMusicTypeCount; ++music) {
        stats.musicRounds[music] = 4000 + static_cast<std::uint32_t>(music);
    }
    return stats;
}

}  // namespace

// (1) A default StatsState is empty, and reset() returns a populated one to that.
TEST(Stats, BootStateIsEmptyAndResetReturnsToIt) {
    StatsState boot;
    for (const auto& slice : boot.typeA) EXPECT_TRUE(slice == StatSlice{});
    for (const auto& level : boot.typeB) {
        for (const auto& slice : level) EXPECT_TRUE(slice == StatSlice{});
    }
    for (const auto& level : boot.typeC) {
        for (const auto& slice : level) EXPECT_TRUE(slice == StatSlice{});
    }
    EXPECT_EQ(boot.applicationSeconds, 0u);
    EXPECT_FALSE(boot.round.active);

    StatsState live = populated();
    live.round.active = true;
    live.reset();
    EXPECT_TRUE(live == StatsState{});
}

// (2) The codec round-trips every field of every slice, and the application total with them.
TEST(Stats, CodecRoundTripsEveryField) {
    const StatsState saved = populated();

    const auto image = kirpich::encodeStats(saved);
    StatsState loaded;
    ASSERT_TRUE(kirpich::decodeStats(image, loaded));

    EXPECT_TRUE(loaded.typeA == saved.typeA);
    EXPECT_TRUE(loaded.typeB == saved.typeB);
    EXPECT_TRUE(loaded.typeC == saved.typeC);
    EXPECT_EQ(loaded.applicationSeconds, saved.applicationSeconds);
    EXPECT_EQ(loaded.musicRounds, saved.musicRounds);
}

// (2b) A version 1 document - the format that shipped before the piece counts existed - is migrated
// on the way in rather than read short. Every figure it carried survives in the slice it was in, and
// the counts it predates arrive at zero.
//
// The step is exercised on its own AND through the store, because the two can disagree: a step that
// produced the right bytes but was never registered would pass the first and fail the second.
TEST(Stats, AVersionOneDocumentMigratesForward) {
    // A version 1 image, laid out the way version 1 laid it out: ten counts to a slice, no music
    // block. Written by hand here rather than by an old encoder, because there is no old encoder any
    // more and the bytes are the contract.
    std::vector<std::byte> v1(kirpich::kStatsImageBytesV1, std::byte{0});
    const auto putU32 = [&v1](std::size_t at, std::uint32_t value) {
        for (std::size_t i = 0; i < 4; ++i) {
            v1[at + i] = static_cast<std::byte>((value >> (8 * i)) & 0xFFu);
        }
    };
    // The first Type B slice's rounds, the first Type A slice's rounds, and the application total -
    // one figure from each block, so a migration that lost a block's alignment shows up.
    constexpr std::size_t kTypeBBytesV1 =
        kirpich::kStatLevels * kirpich::kStatVariants * kirpich::kStatSliceBytesV1;
    constexpr std::size_t kTypeABytesV1 = kirpich::kStatLevels * kirpich::kStatSliceBytesV1;
    putU32(0, 111u);
    putU32(kTypeBBytesV1, 222u);
    putU32(kTypeBBytesV1 + kTypeABytesV1, 333u);
    putU32(kirpich::kStatsImageBytesV1 - 4, 444u);

    const std::vector<std::byte> v2 = kirpich::migrateStatsV1ToV2(v1);
    ASSERT_EQ(v2.size(), kirpich::kStatsImageBytes);

    StatsState migrated;
    const std::span<const std::uint8_t> image(
        reinterpret_cast<const std::uint8_t*>(v2.data()), v2.size());
    ASSERT_TRUE(kirpich::decodeStats(image, migrated));

    EXPECT_EQ(migrated.typeB[0][0].rounds, 111u);
    EXPECT_EQ(migrated.typeA[0].rounds, 222u);
    EXPECT_EQ(migrated.typeC[0][0].rounds, 333u);
    EXPECT_EQ(migrated.applicationSeconds, 444u);

    // And everything the format predates is zero, not garbage read out of the bytes beside it.
    for (const std::uint32_t count : migrated.typeB[0][0].pieces) EXPECT_EQ(count, 0u);
    for (const std::uint32_t count : migrated.typeA[0].pieces) EXPECT_EQ(count, 0u);
    for (const std::uint32_t count : migrated.musicRounds) EXPECT_EQ(count, 0u);

    // An image that is not version 1's length is not this step's to correct.
    const std::vector<std::byte> wrong(7, std::byte{0xAB});
    EXPECT_EQ(kirpich::migrateStatsV1ToV2(wrong), wrong);

    // Through the store, which is where the registration is proved.
    const std::filesystem::path root =
        std::filesystem::temp_directory_path() / "kirpich_stats_v1_migration";
    std::filesystem::remove_all(root);
    {
        auto store = retropp::SaveStore::atPath(root);
        ASSERT_TRUE(store.write("stats", 1, v1));
    }
    {
        auto       store = retropp::SaveStore::atPath(root);
        StatsState loaded;
        ASSERT_TRUE(kirpich::loadStats(store, loaded))
            << "a document from before the piece counts must still load";
        EXPECT_EQ(loaded.typeB[0][0].rounds, 111u);
        EXPECT_EQ(loaded.applicationSeconds, 444u);

        const auto doc = store.read("stats");
        ASSERT_TRUE(doc.has_value());
        EXPECT_EQ(doc->schemaVersion, kirpich::kStatsSchemaVersion);
        EXPECT_EQ(doc->payload.size(), kirpich::kStatsImageBytes)
            << "a version 1 document must reach the decoder at version 2's length";
    }
    std::filesystem::remove_all(root);
}

// (3) The image is the size the header states, and its blocks are in the top-score document's order:
// Type B, then Type A, then Type C, then the application total.
TEST(Stats, WireImageSizeAndBlockOrder) {
    // Seventeen counts to a slice: the ten it started with and the seven per-kind piece counts.
    EXPECT_EQ(kirpich::kStatSliceBytes, 68u);
    EXPECT_EQ(kirpich::kStatsImageBytes, 8860u);
    EXPECT_EQ(kirpich::kStatsImageBytes, kirpich::kStatsTypeBBytes + kirpich::kStatsTypeABytes +
                                             kirpich::kStatsTypeCBytes +
                                             kirpich::kStatsApplicationBytes +
                                             kirpich::kStatsMusicBytes);
    EXPECT_EQ(kirpich::kStatsImageBytesV1, 5204u) << "what the first version wrote";

    StatsState stats;
    stats.typeB[0][0].rounds  = 0x11223344;
    stats.typeA[0].rounds     = 0x55667788;
    stats.typeC[0][0].rounds  = 0x99AABBCC;
    stats.applicationSeconds  = 0x0D0C0B0A;
    stats.musicRounds[kirpich::kMusicTypeCount - 1] = 0x1E1D1C1B;

    const auto image = kirpich::encodeStats(stats);

    // Each block's first slice starts where the block does, little-endian.
    const auto readAt = [&image](std::size_t at) {
        return static_cast<std::uint32_t>(image[at]) |
               (static_cast<std::uint32_t>(image[at + 1]) << 8) |
               (static_cast<std::uint32_t>(image[at + 2]) << 16) |
               (static_cast<std::uint32_t>(image[at + 3]) << 24);
    };
    EXPECT_EQ(readAt(0), 0x11223344u) << "the Type B block comes first";
    EXPECT_EQ(readAt(kirpich::kStatsTypeBBytes), 0x55667788u) << "then Type A";
    EXPECT_EQ(readAt(kirpich::kStatsTypeBBytes + kirpich::kStatsTypeABytes), 0x99AABBCCu)
        << "then Type C";
    EXPECT_EQ(readAt(kirpich::kStatsImageBytes - kirpich::kStatsMusicBytes - 4), 0x0D0C0B0Au)
        << "then the application total";
    EXPECT_EQ(readAt(kirpich::kStatsImageBytes - 4), 0x1E1D1C1Bu)
        << "and the music counts last, in selection order";
}

// (4) An image of any other length is refused, and the state it was handed is left alone.
TEST(Stats, WrongLengthImageIsRefusedAndLeavesTheStateAlone) {
    const StatsState before = populated();

    for (const std::size_t size : {std::size_t{0}, std::size_t{1},
                                   kirpich::kStatsImageBytes - 1, kirpich::kStatsImageBytes + 1}) {
        std::vector<std::uint8_t> image(size, 0xFF);
        StatsState state = before;
        EXPECT_FALSE(kirpich::decodeStats(image, state)) << "accepted an image of " << size;
        EXPECT_TRUE(state == before) << "wrote into the state while refusing, at " << size;
    }
}

// (5) Through a hermetic store: absent leaves the boot zeros, a save round-trips, and a corrupt
// document leaves the zeros with the damaged file still on disk.
TEST(Stats, StoreRoundTripAbsentAndCorrupt) {
    const std::filesystem::path root =
        std::filesystem::temp_directory_path() / "kirpich_stats_store_roundtrip";
    std::filesystem::remove_all(root);

    {
        auto       store = retropp::SaveStore::atPath(root);
        StatsState state;
        EXPECT_FALSE(kirpich::loadStats(store, state));
        EXPECT_TRUE(state == StatsState{});
    }

    {
        auto             store = retropp::SaveStore::atPath(root);
        const StatsState saved = populated();
        ASSERT_TRUE(kirpich::saveStats(saved, store));

        StatsState loaded;
        ASSERT_TRUE(kirpich::loadStats(store, loaded));
        EXPECT_TRUE(loaded.typeA == saved.typeA);
        EXPECT_TRUE(loaded.typeB == saved.typeB);
        EXPECT_TRUE(loaded.typeC == saved.typeC);
        EXPECT_EQ(loaded.applicationSeconds, saved.applicationSeconds);
    }

    {
        auto store      = retropp::SaveStore::atPath(root);
        bool corrupted = false;
        for (const auto& entry : std::filesystem::directory_iterator(store.basePath())) {
            if (!entry.is_regular_file()) continue;
            std::ofstream(entry.path(), std::ios::binary | std::ios::trunc).put('\x01');
            corrupted = true;
        }
        ASSERT_TRUE(corrupted) << "no save document on disk to corrupt";

        StatsState state;
        EXPECT_FALSE(kirpich::loadStats(store, state));
        EXPECT_TRUE(state == StatsState{});

        bool stillPresent = false;
        for (const auto& entry : std::filesystem::directory_iterator(store.basePath())) {
            if (entry.is_regular_file()) stillPresent = true;
        }
        EXPECT_TRUE(stillPresent) << "the damaged file was removed";
    }
}

// (6) The schema version is the store's, not the document's, so two documents in one store each have
// to name their own before their own read. Written together and read back together: if either loader
// left the other's version standing, one of these comes back wrong.
TEST(Stats, TwoDocumentsInOneStoreKeepTheirOwnVersions) {
    const std::filesystem::path root =
        std::filesystem::temp_directory_path() / "kirpich_stats_two_documents";
    std::filesystem::remove_all(root);

    auto store = retropp::SaveStore::atPath(root);

    const StatsState savedStats = populated();
    kirpich::HighScoreState savedScores;
    savedScores.typeA[3][0].score = 123456;

    ASSERT_TRUE(kirpich::saveStats(savedStats, store));
    ASSERT_TRUE(kirpich::saveTopScores(savedScores, store));

    // Read in the opposite order to the writes, so a version left standing by one loader would be the
    // one in place when the other reads.
    kirpich::HighScoreState loadedScores;
    ASSERT_TRUE(kirpich::loadTopScores(store, loadedScores));
    StatsState loadedStats;
    ASSERT_TRUE(kirpich::loadStats(store, loadedStats));

    EXPECT_EQ(loadedScores.typeA[3][0].score, 123456u);
    EXPECT_TRUE(loadedStats.typeB == savedStats.typeB);
    EXPECT_EQ(loadedStats.applicationSeconds, savedStats.applicationSeconds);
}

// (7) A game type's totals add the nine running counts and take the LARGER longest round. Summing
// that one would report a length no round ever had.
TEST(Stats, TypeTotalsSumTheCountsAndMaxTheLongestRound) {
    StatsState stats;
    stats.typeA[0] = StatSlice{.rounds = 2, .seconds = 30, .longestRoundSeconds = 20, .drops = 7,
                               .score = 100, .lines = 5, .singles = 3, .doubles = 1,
                               .triples = 0, .tetrises = 1};
    stats.typeA[4] = StatSlice{.rounds = 1, .seconds = 90, .longestRoundSeconds = 90, .drops = 11,
                               .score = 250, .lines = 9, .singles = 1, .doubles = 2,
                               .triples = 1, .tetrises = 0};

    const StatSlice total = kirpich::systems::totalsFor(stats, GameType::TYPE_A, kirpich::StatScope::NORMAL);

    EXPECT_EQ(total.rounds, 3u);
    EXPECT_EQ(total.seconds, 120u);
    EXPECT_EQ(total.drops, 18u);
    EXPECT_EQ(total.score, 350u);
    EXPECT_EQ(total.lines, 14u);
    EXPECT_EQ(total.singles, 4u);
    EXPECT_EQ(total.doubles, 3u);
    EXPECT_EQ(total.triples, 1u);
    EXPECT_EQ(total.tetrises, 1u);
    EXPECT_EQ(total.longestRoundSeconds, 90u) << "the longest is the largest, never the sum";
}

// (8) The lifetime totals cover all three tables.
TEST(Stats, LifetimeTotalsCoverAllThreeTypes) {
    StatsState stats;
    stats.typeA[1].rounds              = 1;
    stats.typeA[1].longestRoundSeconds = 10;
    stats.typeB[2][3].rounds              = 2;
    stats.typeB[2][3].longestRoundSeconds = 40;
    stats.typeC[4][5].rounds              = 4;
    stats.typeC[4][5].longestRoundSeconds = 25;

    const StatSlice total = kirpich::systems::lifetimeTotals(stats, kCartridgeTables);
    EXPECT_EQ(total.rounds, 7u);
    EXPECT_EQ(total.longestRoundSeconds, 40u);
}

// (9) The longest round names the slice it was played in, Type A carries no second value, and a tie
// keeps the first slice in the walk.
TEST(Stats, LongestRoundNamesTheSliceItWasPlayedIn) {
    EXPECT_FALSE(kirpich::systems::longestRound(StatsState{}, kCartridgeTables).any)
        << "nothing has been played, so there is no longest round";

    StatsState stats;
    stats.typeA[7].rounds              = 1;
    stats.typeA[7].longestRoundSeconds = 60;
    stats.typeB[2][3].rounds              = 1;
    stats.typeB[2][3].longestRoundSeconds = 120;
    stats.typeC[5][1].rounds              = 1;
    stats.typeC[5][1].longestRoundSeconds = 90;

    const auto best = kirpich::systems::longestRound(stats, kCartridgeTables);
    ASSERT_TRUE(best.any);
    EXPECT_EQ(best.seconds, 120u);
    EXPECT_EQ(best.at.type, GameType::TYPE_B);
    EXPECT_EQ(best.at.level, 2);
    EXPECT_EQ(best.at.variant, 3);
    EXPECT_TRUE(best.at.hasVariant);

    // Type A's label is the level alone.
    StatsState typeAOnly;
    typeAOnly.typeA[9].rounds              = 1;
    typeAOnly.typeA[9].longestRoundSeconds = 15;
    const auto typeABest = kirpich::systems::longestRound(typeAOnly, kCartridgeTables);
    ASSERT_TRUE(typeABest.any);
    EXPECT_EQ(typeABest.at.type, GameType::TYPE_A);
    EXPECT_EQ(typeABest.at.level, 9);
    EXPECT_FALSE(typeABest.at.hasVariant);

    // A tie keeps the first slice the walk reaches: Type A by level, then Type B, then Type C.
    StatsState tied;
    tied.typeB[1][1].rounds              = 1;
    tied.typeB[1][1].longestRoundSeconds = 50;
    tied.typeC[0][0].rounds              = 1;
    tied.typeC[0][0].longestRoundSeconds = 50;
    const auto tiedBest = kirpich::systems::longestRound(tied, kCartridgeTables);
    ASSERT_TRUE(tiedBest.any);
    EXPECT_EQ(tiedBest.at.type, GameType::TYPE_B) << "a tie goes to the earlier slice in the walk";
}

// (10) A duration reads in hours and minutes from an hour up, and in minutes and seconds below one.
TEST(Stats, DurationTextReadsInHoursOrMinutes) {
    const auto text = [](std::uint32_t seconds) {
        return std::string(kirpich::systems::formatDuration(seconds).view());
    };

    EXPECT_EQ(text(0), "0m 00s");
    EXPECT_EQ(text(3), "0m 03s");
    EXPECT_EQ(text(63), "1m 03s");
    EXPECT_EQ(text(3599), "59m 59s");
    EXPECT_EQ(text(3600), "1h 00m");
    EXPECT_EQ(text(7500), "2h 05m");
    EXPECT_EQ(text(360000), "100h 00m");
}

// (11) The favorite game type is the one more rounds have been played in than any other, counted
// over the whole of that type's table, and a tie keeps the earlier type in the walk.
TEST(Stats, FavoriteModeIsAnArgmaxOverRoundsWithTiesToTypeA) {
    StatsState stats;
    stats.typeA[0].rounds    = 3;
    stats.typeB[2][1].rounds = 4;
    stats.typeB[5][0].rounds = 1;
    stats.typeC[9][5].rounds = 2;

    EXPECT_EQ(kirpich::systems::roundsFor(stats, GameType::TYPE_A, kirpich::StatScope::NORMAL), 3u);
    EXPECT_EQ(kirpich::systems::roundsFor(stats, GameType::TYPE_B, kirpich::StatScope::NORMAL), 5u)
        << "a type's rounds are the sum over its whole table";
    EXPECT_EQ(kirpich::systems::roundsFor(stats, GameType::TYPE_C, kirpich::StatScope::NORMAL), 2u);

    const auto best = kirpich::systems::favoriteMode(stats, kCartridgeTables);
    ASSERT_TRUE(best.any);
    EXPECT_EQ(best.type, GameType::TYPE_B);
    EXPECT_EQ(best.rounds, 5u);

    // A tie keeps the first type the walk reaches.
    StatsState tied;
    tied.typeA[0].rounds    = 6;
    tied.typeC[0][0].rounds = 6;
    const auto tiedBest = kirpich::systems::favoriteMode(tied, kCartridgeTables);
    ASSERT_TRUE(tiedBest.any);
    EXPECT_EQ(tiedBest.type, GameType::TYPE_A) << "a tie goes to the earlier type in the walk";
}

// (12) The favorite music is an argmax over the per-selection round counts, which sit outside the
// slice table because a song is not part of a combination. The byte the flow holds before a
// selection has been made has no slot at all, so it can never win.
TEST(Stats, FavoriteMusicIsAnArgmaxOverTheSelectionCounts) {
    StatsState stats;
    stats.musicRounds[kirpich::musicTypeIndex(kirpich::MusicType::MUSIC_A)] = 2;
    stats.musicRounds[kirpich::musicTypeIndex(kirpich::MusicType::MUSIC_C)] = 9;
    stats.musicRounds[kirpich::musicTypeIndex(kirpich::MusicType::OFF)]     = 4;

    const auto best = kirpich::systems::favoriteMusic(stats);
    ASSERT_TRUE(best.any);
    EXPECT_EQ(best.type, kirpich::MusicType::MUSIC_C);
    EXPECT_EQ(best.rounds, 9u);

    // Every count is reachable, and the unset byte has no slot to be counted in.
    EXPECT_EQ(kirpich::musicTypeIndex(static_cast<kirpich::MusicType>(0x00)),
              kirpich::kMusicTypeCount);

    StatsState tied;
    tied.musicRounds[kirpich::musicTypeIndex(kirpich::MusicType::MUSIC_B)] = 7;
    tied.musicRounds[kirpich::musicTypeIndex(kirpich::MusicType::OFF)]     = 7;
    const auto tiedBest = kirpich::systems::favoriteMusic(tied);
    ASSERT_TRUE(tiedBest.any);
    EXPECT_EQ(tiedBest.type, kirpich::MusicType::MUSIC_B)
        << "a tie goes to the earlier selection in the walk";
}

// (13) The preferred starting level counts a level across all three game types, since a level is
// picked in every one of them, and a tie keeps the lower level.
TEST(Stats, PreferredLevelCountsALevelAcrossEveryGameType) {
    StatsState stats;
    stats.typeA[6].rounds    = 2;
    stats.typeB[6][3].rounds = 3;
    stats.typeC[6][0].rounds = 1;
    stats.typeA[2].rounds    = 5;

    const auto best = kirpich::systems::preferredLevel(stats, kCartridgeTables);
    ASSERT_TRUE(best.any);
    EXPECT_EQ(best.level, 6) << "a level is the rounds played at it in every type";
    EXPECT_EQ(best.rounds, 6u);

    StatsState tied;
    tied.typeA[3].rounds    = 4;
    tied.typeC[8][2].rounds = 4;
    const auto tiedBest = kirpich::systems::preferredLevel(tied, kCartridgeTables);
    ASSERT_TRUE(tiedBest.any);
    EXPECT_EQ(tiedBest.level, 3) << "a tie goes to the lower level";
}

// (14) Over a table where nothing has been played, all four folds report that rather than a first
// slot that reads as a real answer - and a selection with both axes folded is the game type's own
// total, which is the equality the picker's own aggregate rests on.
TEST(Stats, TheFoldsReportNothingPlayedAndFoldBothAxesToTheTypeTotal) {
    const StatsState empty;

    EXPECT_FALSE(kirpich::systems::favoriteMode(empty, kCartridgeTables).any);
    EXPECT_FALSE(kirpich::systems::favoriteMusic(empty).any);
    EXPECT_FALSE(kirpich::systems::preferredLevel(empty, kCartridgeTables).any);
    EXPECT_FALSE(kirpich::systems::longestRound(empty, kCartridgeTables).any);
    EXPECT_EQ(kirpich::systems::roundsFor(empty, GameType::TYPE_B, kirpich::StatScope::NORMAL), 0u);

    const StatsState stats = populated();
    for (const GameType type : {GameType::TYPE_A, GameType::TYPE_B, GameType::TYPE_C}) {
        // The selection's level axis is folded away (kStatAxisAll), which the per-mode pages read as
        // the combined scope - so it equals the game type's ALL total.
        const kirpich::systems::StatSelection everything{.type    = type,
                                                         .level   = kirpich::kStatAxisAll,
                                                         .variant = kirpich::kStatAxisAll};
        EXPECT_EQ(kirpich::systems::totalsForSelection(stats, everything),
                  kirpich::systems::totalsFor(stats, type, kirpich::StatScope::ALL));
    }

    // One level folded across its variants: the six slices of that level and no others. Type A is
    // picked by level alone, so its second axis is not consulted whatever it holds.
    std::uint32_t byHand = 0;
    for (std::size_t variant = 0; variant < kirpich::kStatVariants; ++variant) {
        byHand += stats.typeC[7][variant].rounds;
    }
    const kirpich::systems::StatSelection oneLevel{
        .type = GameType::TYPE_C, .level = 7, .variant = kirpich::kStatAxisAll};
    EXPECT_EQ(kirpich::systems::totalsForSelection(stats, oneLevel).rounds, byHand);

    const kirpich::systems::StatSelection typeALevel{
        .type = GameType::TYPE_A, .level = 4, .variant = 2};
    EXPECT_EQ(kirpich::systems::totalsForSelection(stats, typeALevel).rounds,
              stats.typeA[4].rounds);
}

namespace {

// Fill only the three heart slice tables, from a seed distinct from populated()'s, so a codec that
// crossed a heart table with a cartridge one could not round-trip by accident.
StatsState populatedHeart() {
    StatsState stats;
    std::uint32_t seed = 500;
    for (std::size_t level = 0; level < kirpich::kStatLevels; ++level) {
        stats.typeAHeart[level] = sliceAt(seed);
        seed += 100;
        for (std::size_t variant = 0; variant < kirpich::kStatVariants; ++variant) {
            stats.typeBHeart[level][variant] = sliceAt(seed);
            seed += 100;
            stats.typeCHeart[level][variant] = sliceAt(seed);
            seed += 100;
        }
    }
    return stats;
}

}  // namespace

// (15) The heart document carries the three slice tables alone - no application total, no music block
// - so its image is the three slice blocks and nothing else, and it round-trips every field of every
// heart slice while leaving the cartridge tables and the globals untouched. A wrong length is refused.
TEST(Stats, HeartCodecRoundTripsTheThreeTablesAlone) {
    EXPECT_EQ(kirpich::kStatsHeartImageBytes,
              kirpich::kStatsTypeBBytes + kirpich::kStatsTypeABytes + kirpich::kStatsTypeCBytes);
    EXPECT_EQ(kirpich::kStatsHeartImageBytes, 8840u) << "the slice blocks alone, no globals";

    const StatsState saved = populatedHeart();

    const auto image = kirpich::encodeStatsHeart(saved);
    EXPECT_EQ(image.size(), kirpich::kStatsHeartImageBytes);

    StatsState loaded;
    ASSERT_TRUE(kirpich::decodeStatsHeart(image, loaded));
    EXPECT_TRUE(loaded.typeAHeart == saved.typeAHeart);
    EXPECT_TRUE(loaded.typeBHeart == saved.typeBHeart);
    EXPECT_TRUE(loaded.typeCHeart == saved.typeCHeart);

    // The heart codec reads only the heart tables: the cartridge tables and the globals are left at
    // boot.
    EXPECT_TRUE(loaded.typeA == StatsState{}.typeA);
    EXPECT_TRUE(loaded.typeB == StatsState{}.typeB);
    EXPECT_EQ(loaded.applicationSeconds, 0u);
    EXPECT_EQ(loaded.musicRounds, (std::array<std::uint32_t, kirpich::kMusicTypeCount>{}));

    // A wrong length is refused and the state left alone.
    for (const std::size_t size : {std::size_t{0}, kirpich::kStatsHeartImageBytes - 1,
                                   kirpich::kStatsHeartImageBytes + 1, kirpich::kStatsImageBytes}) {
        std::vector<std::uint8_t> wrong(size, 0xAB);
        StatsState state = saved;
        EXPECT_FALSE(kirpich::decodeStatsHeart(wrong, state)) << "accepted a heart image of " << size;
        EXPECT_TRUE(state == saved) << "wrote into the state while refusing, at " << size;
    }
}

// (16) The refactor that factored the slice-table walk did not disturb the released `stats` format:
// a state carrying heart data encodes the same `stats` bytes it did before, because the cartridge
// codec reads only the cartridge-shaped members. This is the guard the byte-identity flip reddens.
TEST(Stats, ReleasedStatsDocumentIsByteIdenticalWithHeartDataPresent) {
    const StatsState withoutHeart = populated();

    StatsState withHeart = withoutHeart;
    const StatsState heart = populatedHeart();
    withHeart.typeAHeart = heart.typeAHeart;
    withHeart.typeBHeart = heart.typeBHeart;
    withHeart.typeCHeart = heart.typeCHeart;

    EXPECT_EQ(kirpich::encodeStats(withoutHeart), kirpich::encodeStats(withHeart))
        << "the released stats document must not change one byte when heart data is present";
}

// (17) Through a hermetic store: the heart document is absent until written, round-trips a save, and
// coexists with the main `stats` document, each keeping its own schema version. Read in the opposite
// order to the writes, so a version left standing by one loader would be the one in place when the
// other reads.
TEST(Stats, HeartStoreRoundTripAndCoexistsWithTheMainDocument) {
    const std::filesystem::path root =
        std::filesystem::temp_directory_path() / "kirpich_stats_heart_store";
    std::filesystem::remove_all(root);

    // Absent -> boot zeros, nothing written.
    {
        auto       store = retropp::SaveStore::atPath(root);
        StatsState state;
        EXPECT_FALSE(kirpich::loadStatsHeart(store, state));
        EXPECT_TRUE(state == StatsState{});
    }

    auto store = retropp::SaveStore::atPath(root);

    const StatsState savedStats  = populated();
    const StatsState savedHeart  = populatedHeart();
    ASSERT_TRUE(kirpich::saveStats(savedStats, store));
    ASSERT_TRUE(kirpich::saveStatsHeart(savedHeart, store));

    StatsState loadedHeart;
    ASSERT_TRUE(kirpich::loadStatsHeart(store, loadedHeart));
    StatsState loadedStats;
    ASSERT_TRUE(kirpich::loadStats(store, loadedStats));

    EXPECT_TRUE(loadedHeart.typeAHeart == savedHeart.typeAHeart);
    EXPECT_TRUE(loadedHeart.typeBHeart == savedHeart.typeBHeart);
    EXPECT_TRUE(loadedHeart.typeCHeart == savedHeart.typeCHeart);
    EXPECT_TRUE(loadedStats.typeB == savedStats.typeB);
    EXPECT_EQ(loadedStats.applicationSeconds, savedStats.applicationSeconds);

    std::filesystem::remove_all(root);
}

// ── The tables the folds read ─────────────────────────────────────────────────────────────────────

using kirpich::StatFilter;
using kirpich::StatGhost;
using kirpich::StatPlayers;
using kirpich::StatScope;

// (18) A scope picks the table set every fold reads: NORMAL the cartridge tables, HEART the heart
// tables, ALL both folded together. The cartridge and heart tables carry different counts here, so a
// fold reading the wrong set reads the wrong number.
TEST(Stats, ScopedFoldsReadTheMatchingTableSet) {
    StatsState stats;
    stats.typeA[0].rounds       = 3;
    stats.typeAHeart[0].rounds  = 7;

    EXPECT_EQ(kirpich::systems::roundsFor(stats, GameType::TYPE_A, StatScope::NORMAL), 3u);
    EXPECT_EQ(kirpich::systems::roundsFor(stats, GameType::TYPE_A, StatScope::HEART), 7u);
    EXPECT_EQ(kirpich::systems::roundsFor(stats, GameType::TYPE_A, StatScope::ALL), 10u)
        << "all folds both sets";

    EXPECT_EQ(kirpich::systems::totalsFor(stats, GameType::TYPE_A, StatScope::HEART).rounds, 7u);
    EXPECT_EQ(kirpich::systems::lifetimeTotals(stats, kCartridgeTables).rounds, 3u);
    EXPECT_EQ(kirpich::systems::lifetimeTotals(stats, kHeartTables).rounds, 7u);
    EXPECT_EQ(kirpich::systems::lifetimeTotals(stats, kEveryTable).rounds, 10u);
}

// (19) The discovery gate: a fold over the heart tables for a single non-zero round count. A boot
// table has none, a normal round is not a heart round, and one heart round in any of the three game
// types' heart tables opens it. The two-player table's heart sets are (30)'s.
TEST(Stats, HeartEverRecordedIsAFoldOverTheHeartTables) {
    EXPECT_FALSE(kirpich::systems::heartEverRecorded(StatsState{}));

    StatsState normalOnly;
    normalOnly.typeA[0].rounds = 5;
    EXPECT_FALSE(kirpich::systems::heartEverRecorded(normalOnly))
        << "a normal round does not unlock the heart content";

    for (int table = 0; table < 3; ++table) {
        StatsState stats;
        if (table == 0) stats.typeAHeart[9].rounds       = 1;
        if (table == 1) stats.typeBHeart[3][2].rounds     = 1;
        if (table == 2) stats.typeCHeart[7][5].rounds     = 1;
        EXPECT_TRUE(kirpich::systems::heartEverRecorded(stats)) << "table " << table;
    }
}

// (20) The longest round reads its scope and remembers which set its winner came from, so a combined
// record can wear the heart. A cross-set tie keeps the cartridge slice, because ALL walks the
// cartridge tables first.
TEST(Stats, LongestRoundReadsItsScopeAndCarriesHeartNess) {
    StatsState stats;
    stats.typeA[2].rounds              = 1;
    stats.typeA[2].longestRoundSeconds = 100;
    stats.typeBHeart[3][1].rounds              = 1;
    stats.typeBHeart[3][1].longestRoundSeconds = 200;

    const auto normal = kirpich::systems::longestRound(stats, kCartridgeTables);
    ASSERT_TRUE(normal.any);
    EXPECT_EQ(normal.seconds, 100u);
    EXPECT_FALSE(normal.at.heart) << "the normal scope never reads a heart slice";

    const auto heart = kirpich::systems::longestRound(stats, kHeartTables);
    ASSERT_TRUE(heart.any);
    EXPECT_EQ(heart.seconds, 200u);
    EXPECT_TRUE(heart.at.heart);
    EXPECT_EQ(heart.at.type, GameType::TYPE_B);
    EXPECT_EQ(heart.at.level, 3);
    EXPECT_EQ(heart.at.variant, 1);

    const auto all = kirpich::systems::longestRound(stats, kEveryTable);
    ASSERT_TRUE(all.any);
    EXPECT_EQ(all.seconds, 200u);
    EXPECT_TRUE(all.at.heart) << "the combined winner was a heart round";

    StatsState tied;
    tied.typeA[4].rounds              = 1;
    tied.typeA[4].longestRoundSeconds = 50;
    tied.typeAHeart[4].rounds              = 1;
    tied.typeAHeart[4].longestRoundSeconds = 50;
    const auto tiedAll = kirpich::systems::longestRound(tied, kEveryTable);
    ASSERT_TRUE(tiedAll.any);
    EXPECT_FALSE(tiedAll.at.heart) << "a cross-set tie keeps the cartridge slice";
}

// (21) The preferred level reads its scope. Under ALL a normal level and the heart level of the same
// number are separate candidates, so a heart level can win in its own right and the fold reports it;
// a cross-set tie keeps the cartridge level.
TEST(Stats, PreferredLevelReadsItsScopeAndMarksAHeartLevel) {
    StatsState stats;
    stats.typeA[2].rounds      = 5;
    stats.typeAHeart[7].rounds = 8;

    const auto normal = kirpich::systems::preferredLevel(stats, kCartridgeTables);
    ASSERT_TRUE(normal.any);
    EXPECT_EQ(normal.level, 2);
    EXPECT_FALSE(normal.heart);

    const auto heart = kirpich::systems::preferredLevel(stats, kHeartTables);
    ASSERT_TRUE(heart.any);
    EXPECT_EQ(heart.level, 7);

    const auto all = kirpich::systems::preferredLevel(stats, kEveryTable);
    ASSERT_TRUE(all.any);
    EXPECT_EQ(all.level, 7);
    EXPECT_TRUE(all.heart) << "the combined preferred level is a heart level";

    StatsState normalWins;
    normalWins.typeA[3].rounds      = 9;
    normalWins.typeAHeart[3].rounds = 2;
    const auto nw = kirpich::systems::preferredLevel(normalWins, kEveryTable);
    ASSERT_TRUE(nw.any);
    EXPECT_EQ(nw.level, 3);
    EXPECT_FALSE(nw.heart) << "the cartridge level was played more";

    StatsState tied;
    tied.typeA[5].rounds      = 4;
    tied.typeAHeart[5].rounds = 4;
    const auto t = kirpich::systems::preferredLevel(tied, kEveryTable);
    ASSERT_TRUE(t.any);
    EXPECT_EQ(t.level, 5);
    EXPECT_FALSE(t.heart) << "a cross-set tie keeps the cartridge level";
}

// (22) The favorite mode reads its scope; the favorite music takes none, because music is global
// and not split by heart.
TEST(Stats, FavoriteModeReadsItsScopeWhileMusicStaysGlobal) {
    StatsState stats;
    stats.typeA[0].rounds       = 6;
    stats.typeB[0][0].rounds    = 2;
    stats.typeCHeart[0][0].rounds = 9;

    EXPECT_EQ(kirpich::systems::favoriteMode(stats, kCartridgeTables).type, GameType::TYPE_A);
    EXPECT_EQ(kirpich::systems::favoriteMode(stats, kHeartTables).type, GameType::TYPE_C);
    EXPECT_EQ(kirpich::systems::favoriteMode(stats, kEveryTable).type, GameType::TYPE_C)
        << "nine heart Type C rounds outweigh six normal Type A";

    stats.musicRounds[kirpich::musicTypeIndex(kirpich::MusicType::MUSIC_B)] = 3;
    EXPECT_EQ(kirpich::systems::favoriteMusic(stats).type, kirpich::MusicType::MUSIC_B);
}

// ── Two-player as a fourth mode ───────────────────────────────────────────────────────────────────

namespace {

// The two-player table's rule sets, by the rules a round was played under.
constexpr std::size_t kNoRules   = kirpich::twoPlayerRuleSet(false, {});
constexpr std::size_t kHeartRule = kirpich::twoPlayerRuleSet(true, {});
constexpr std::size_t kGhostRule = kirpich::twoPlayerRuleSet(false, {.ghost = true});
constexpr std::size_t kHeartAndGhost = kirpich::twoPlayerRuleSet(true, {.ghost = true});

// One-player and two-player rounds in both heart sets, each count distinct, so a fold that reads a
// table it should not reads a number it should not.
StatsState fourTableSets() {
    StatsState stats;
    stats.typeA[0].rounds                = 1;
    stats.typeBHeart[0][0].rounds        = 20;
    stats.twoPlayer[kNoRules][3].play.rounds       = 300;
    stats.twoPlayer[kHeartRule][1].play.rounds  = 4000;
    return stats;
}

}  // namespace

// (23) The whole game's totals read the players choice: the three game types' tables, the two-player
// table, or both, each under every heart choice.
TEST(Stats, LifetimeTotalsReadThePlayersChoice) {
    const StatsState stats = fourTableSets();
    const auto rounds = [&stats](StatPlayers players, StatScope heart) {
        return kirpich::systems::lifetimeTotals(stats, {.players = players, .heart = heart}).rounds;
    };

    EXPECT_EQ(rounds(StatPlayers::ONE, StatScope::NORMAL), 1u);
    EXPECT_EQ(rounds(StatPlayers::ONE, StatScope::HEART), 20u);
    EXPECT_EQ(rounds(StatPlayers::ONE, StatScope::ALL), 21u) << "one player never reads 2p";
    EXPECT_EQ(rounds(StatPlayers::TWO, StatScope::NORMAL), 300u);
    EXPECT_EQ(rounds(StatPlayers::TWO, StatScope::HEART), 4000u);
    EXPECT_EQ(rounds(StatPlayers::TWO, StatScope::ALL), 4300u) << "two players never reads a mode";
    EXPECT_EQ(rounds(StatPlayers::ALL, StatScope::NORMAL), 301u);
    EXPECT_EQ(rounds(StatPlayers::ALL, StatScope::HEART), 4020u);
    EXPECT_EQ(rounds(StatPlayers::ALL, StatScope::ALL), 4321u);
}

// (24) The longest round can be a two-player one, and then it is named by its start height and its
// heart set; the players choice decides whether two-player rounds are candidates at all.
TEST(Stats, LongestRoundFindsATwoPlayerRecord) {
    StatsState stats;
    stats.typeC[9][5].rounds                          = 1;
    stats.typeC[9][5].longestRoundSeconds             = 100;
    stats.twoPlayer[kHeartRule][4].play.rounds               = 1;
    stats.twoPlayer[kHeartRule][4].play.longestRoundSeconds  = 700;

    const auto all = kirpich::systems::longestRound(stats, StatFilter{});
    ASSERT_TRUE(all.any);
    EXPECT_EQ(all.seconds, 700u);
    EXPECT_EQ(all.at, (kirpich::RoundCombination{.type       = GameType::TYPE_A,
                                                 .level      = 0,
                                                 .variant    = 4,
                                                 .hasVariant = true,
                                                 .heart      = true,
                                                 .twoPlayer  = true}));

    const auto one = kirpich::systems::longestRound(stats, {.players = StatPlayers::ONE});
    ASSERT_TRUE(one.any);
    EXPECT_EQ(one.seconds, 100u);
    EXPECT_FALSE(one.at.twoPlayer) << "one player never reads 2p";

    const auto twoNormal = kirpich::systems::longestRound(
        stats, {.players = StatPlayers::TWO, .heart = StatScope::NORMAL});
    EXPECT_FALSE(twoNormal.any) << "no normal two-player round was played";
}

// (25) A tie goes to the first in walk order: within a set Type A, B, C and then two-player, and the
// cartridge set before the heart set.
TEST(Stats, LongestRoundTiesKeepTheOnePlayerSliceThenTheCartridgeSet) {
    StatsState withinSet;
    withinSet.typeC[0][0].rounds                     = 1;
    withinSet.typeC[0][0].longestRoundSeconds        = 60;
    withinSet.twoPlayer[kNoRules][0].play.rounds               = 1;
    withinSet.twoPlayer[kNoRules][0].play.longestRoundSeconds  = 60;
    const auto tied = kirpich::systems::longestRound(withinSet, StatFilter{});
    ASSERT_TRUE(tied.any);
    EXPECT_FALSE(tied.at.twoPlayer) << "a tie with Type C keeps Type C";
    EXPECT_EQ(tied.at.type, GameType::TYPE_C);

    StatsState acrossSets;
    acrossSets.twoPlayer[kNoRules][5].play.rounds                   = 1;
    acrossSets.twoPlayer[kNoRules][5].play.longestRoundSeconds      = 60;
    acrossSets.typeAHeart[0].rounds                       = 1;
    acrossSets.typeAHeart[0].longestRoundSeconds          = 60;
    const auto crossed = kirpich::systems::longestRound(acrossSets, StatFilter{});
    ASSERT_TRUE(crossed.any);
    EXPECT_TRUE(crossed.at.twoPlayer) << "the cartridge set is walked before the heart set";
    EXPECT_FALSE(crossed.at.heart);
}

// (26) Two-player play is the favorite mode's fourth candidate, and a tie with a game type keeps the
// game type.
TEST(Stats, FavoriteModeWeighsTwoPlayerAsAFourthMode) {
    StatsState stats;
    stats.typeC[0][0].rounds      = 5;
    stats.twoPlayer[kNoRules][2].play.rounds = 6;

    const auto twoWins = kirpich::systems::favoriteMode(stats, StatFilter{});
    ASSERT_TRUE(twoWins.any);
    EXPECT_TRUE(twoWins.twoPlayer);
    EXPECT_EQ(twoWins.rounds, 6u);

    EXPECT_FALSE(kirpich::systems::favoriteMode(stats, {.players = StatPlayers::ONE}).twoPlayer)
        << "one player never weighs 2p";

    stats.twoPlayer[kNoRules][2].play.rounds = 5;
    const auto tied = kirpich::systems::favoriteMode(stats, StatFilter{});
    EXPECT_FALSE(tied.twoPlayer) << "a tie with Type C keeps Type C";
    EXPECT_EQ(tied.type, GameType::TYPE_C);
}

// (27) The preferred level is a one-player answer: under two players it has nothing, even with
// two-player rounds played, and two-player rounds never count toward a level.
TEST(Stats, PreferredLevelIsAOnePlayerAnswer) {
    StatsState stats;
    stats.twoPlayer[kNoRules][0].play.rounds = 50;
    EXPECT_FALSE(kirpich::systems::preferredLevel(stats, {.players = StatPlayers::TWO}).any);
    EXPECT_FALSE(kirpich::systems::preferredLevel(stats, StatFilter{}).any)
        << "a two-player round is not a level";

    stats.typeA[6].rounds = 1;
    EXPECT_EQ(kirpich::systems::preferredLevel(stats, StatFilter{}).level, 6);
    EXPECT_FALSE(kirpich::systems::preferredLevel(stats, {.players = StatPlayers::TWO}).any);
}

// (28) How many two-player rounds have been played, under each heart choice.
TEST(Stats, TwoPlayerRoundsReadsItsScope) {
    const StatsState stats = fourTableSets();
    EXPECT_EQ(kirpich::systems::twoPlayerRounds(stats, StatScope::NORMAL, StatGhost::ALL), 300u);
    EXPECT_EQ(kirpich::systems::twoPlayerRounds(stats, StatScope::HEART, StatGhost::ALL), 4000u);
    EXPECT_EQ(kirpich::systems::twoPlayerRounds(stats, StatScope::ALL, StatGhost::ALL), 4300u);
}

// (29) The 2p pages' selection: 0-5 a normal height, 6-11 a heart height, and anything past the axis
// every height of both - which is exactly the two-player lifetime fold, asserted against it rather
// than against a hand-computed number both could get wrong.
TEST(Stats, TwoPlayerTotalsFollowTheHeightAxis) {
    using kirpich::systems::TwoPlayerSelection;
    using kirpich::systems::twoPlayerTotals;

    StatsState stats;
    for (std::size_t height = 0; height < kirpich::kStatVariants; ++height) {
        const auto at = static_cast<std::uint32_t>(height + 1);
        stats.twoPlayer[kNoRules][height].play                 = sliceAt(100 * at);
        stats.twoPlayer[kNoRules][height].match.roundsWon      = at;
        stats.twoPlayer[kHeartRule][height].play            = sliceAt(10000 * at);
        stats.twoPlayer[kHeartRule][height].match.roundsWon = 10 * at;
    }

    const auto normal3 = twoPlayerTotals(stats, TwoPlayerSelection{.height = 3});
    EXPECT_EQ(normal3, stats.twoPlayer[kNoRules][3]) << "height 3 is the normal set's height 3";

    const auto heart3 = twoPlayerTotals(
        stats, TwoPlayerSelection{.height = static_cast<std::uint8_t>(3 + kirpich::kStatVariants)});
    EXPECT_EQ(heart3, stats.twoPlayer[kHeartRule][3]) << "height 9 is the heart set's height 3";

    const auto every = twoPlayerTotals(stats, TwoPlayerSelection{});
    EXPECT_EQ(every.play, kirpich::systems::lifetimeTotals(stats, {.players = StatPlayers::TWO}));
    EXPECT_EQ(every.match.roundsWon, 21u + 210u) << "the match counts fold too";
}

// (30) One heart two-player round opens the heart half of every picker, with nothing else played.
TEST(Stats, AHeartTwoPlayerRoundUnlocksHeart) {
    StatsState normalOnly;
    normalOnly.twoPlayer[kNoRules][2].play.rounds = 3;
    EXPECT_FALSE(kirpich::systems::heartEverRecorded(normalOnly));

    for (const std::size_t set : {kHeartRule, kHeartAndGhost}) {
        StatsState heart;
        heart.twoPlayer[set][5].play.rounds = 1;
        EXPECT_TRUE(kirpich::systems::heartEverRecorded(heart)) << "set " << set;
    }

    StatsState ghostOnly;
    ghostOnly.twoPlayer[kGhostRule][5].play.rounds = 1;
    EXPECT_FALSE(kirpich::systems::heartEverRecorded(ghostOnly));
}

// ── The ghost axis ────────────────────────────────────────────────────────────────────────────────

namespace {

// A count in every set a two-player fold can read, and one one-player round in each heart set, every
// count a digit place of its own.
StatsState everyRuleSet() {
    StatsState stats;
    stats.typeA[0].rounds                          = 1;
    stats.typeAHeart[0].rounds                     = 20;
    stats.twoPlayer[kNoRules][0].play.rounds       = 300;
    stats.twoPlayer[kHeartRule][1].play.rounds     = 4000;
    stats.twoPlayer[kGhostRule][2].play.rounds     = 50000;
    stats.twoPlayer[kHeartAndGhost][3].play.rounds = 600000;
    return stats;
}

}  // namespace

// (31) `2p ghost` reads the two-player rounds played with the ghost piece and nothing else, under each
// heart choice; `two` still reads every two-player round, and everything is still everything.
TEST(Stats, LifetimeTotalsUnderTwoGhostReadTheGhostSetsAlone) {
    const StatsState stats = everyRuleSet();
    const auto rounds = [&stats](StatPlayers players, StatScope heart) {
        return kirpich::systems::lifetimeTotals(stats, {.players = players, .heart = heart}).rounds;
    };

    EXPECT_EQ(rounds(StatPlayers::TWO_GHOST, StatScope::NORMAL), 50000u);
    EXPECT_EQ(rounds(StatPlayers::TWO_GHOST, StatScope::HEART), 600000u);
    EXPECT_EQ(rounds(StatPlayers::TWO_GHOST, StatScope::ALL), 650000u);
    EXPECT_EQ(rounds(StatPlayers::TWO, StatScope::ALL), 654300u) << "two is every two-player round";
    EXPECT_EQ(rounds(StatPlayers::ALL, StatScope::ALL), 654321u);
    EXPECT_EQ(rounds(StatPlayers::ONE, StatScope::ALL), 21u) << "one player has no ghost axis";

    using kirpich::systems::twoPlayerRounds;
    EXPECT_EQ(twoPlayerRounds(stats, StatScope::NORMAL, StatGhost::OFF), 300u);
    EXPECT_EQ(twoPlayerRounds(stats, StatScope::HEART, StatGhost::OFF), 4000u);
    EXPECT_EQ(twoPlayerRounds(stats, StatScope::ALL, StatGhost::ON), 650000u);
}

// (32) The longest round under `2p ghost` is the longest played with the ghost piece, whatever was
// played longer without it; and a tie between the two keeps the round without it.
TEST(Stats, LongestRoundReadsTheGhostSets) {
    StatsState stats;
    stats.twoPlayer[kNoRules][1].play.rounds                = 1;
    stats.twoPlayer[kNoRules][1].play.longestRoundSeconds   = 900;
    stats.twoPlayer[kGhostRule][4].play.rounds              = 1;
    stats.twoPlayer[kGhostRule][4].play.longestRoundSeconds = 200;

    const auto ghost = kirpich::systems::longestRound(stats, {.players = StatPlayers::TWO_GHOST});
    ASSERT_TRUE(ghost.any);
    EXPECT_EQ(ghost.seconds, 200u);
    EXPECT_EQ(ghost.at.variant, 4);
    EXPECT_TRUE(ghost.at.twoPlayer);

    EXPECT_EQ(kirpich::systems::longestRound(stats, {.players = StatPlayers::TWO}).seconds, 900u);

    stats.twoPlayer[kGhostRule][0].play.rounds              = 1;
    stats.twoPlayer[kGhostRule][0].play.longestRoundSeconds = 900;
    EXPECT_EQ(kirpich::systems::longestRound(stats, {.players = StatPlayers::TWO}).at.variant, 1)
        << "a tie keeps the round played without the ghost piece";
}

// (33) Under `2p ghost` the favorite mode is two-player play counted by its ghost rounds alone, and no
// level is preferred, because a two-player round picks none.
TEST(Stats, TheFavoritesUnderTwoGhost) {
    const StatsState stats = everyRuleSet();
    const auto mode = kirpich::systems::favoriteMode(stats, {.players = StatPlayers::TWO_GHOST});
    ASSERT_TRUE(mode.any);
    EXPECT_TRUE(mode.twoPlayer);
    EXPECT_EQ(mode.rounds, 650000u);
    EXPECT_FALSE(kirpich::systems::preferredLevel(stats, {.players = StatPlayers::TWO_GHOST}).any);

    StatsState noGhost;
    noGhost.typeA[0].rounds                    = 4;
    noGhost.twoPlayer[kNoRules][0].play.rounds = 9;
    EXPECT_FALSE(
        kirpich::systems::favoriteMode(noGhost, {.players = StatPlayers::TWO_GHOST}).any)
        << "no round was played with the ghost piece";
}

// (34) The 2p selection's ghost axis picks the sets at the height the other axis picks, and folded over
// every height it is the All Time fold for the same choice.
TEST(Stats, TwoPlayerTotalsFollowTheGhostAxis) {
    using kirpich::systems::TwoPlayerSelection;
    using kirpich::systems::twoPlayerTotals;

    StatsState stats;
    for (std::size_t set = 0; set < kirpich::kTwoPlayerRuleSets; ++set) {
        stats.twoPlayer[set][3].play = sliceAt(static_cast<std::uint32_t>(1000 * (set + 1)));
        stats.twoPlayer[set][3].match.roundsWon = static_cast<std::uint32_t>(set + 1);
        stats.twoPlayer[set][5].play = sliceAt(static_cast<std::uint32_t>(70 * (set + 1)));
    }
    constexpr auto kHeart3 = static_cast<std::uint8_t>(3 + kirpich::kStatVariants);

    EXPECT_EQ(twoPlayerTotals(stats, {.height = 3, .ghost = StatGhost::OFF}),
              stats.twoPlayer[kNoRules][3]);
    EXPECT_EQ(twoPlayerTotals(stats, {.height = 3, .ghost = StatGhost::ON}),
              stats.twoPlayer[kGhostRule][3]);
    EXPECT_EQ(twoPlayerTotals(stats, {.height = kHeart3, .ghost = StatGhost::OFF}),
              stats.twoPlayer[kHeartRule][3]);
    EXPECT_EQ(twoPlayerTotals(stats, {.height = kHeart3, .ghost = StatGhost::ON}),
              stats.twoPlayer[kHeartAndGhost][3]);
    EXPECT_EQ(twoPlayerTotals(stats, {.height = 3}).match.roundsWon, 1u + 3u);

    EXPECT_EQ(twoPlayerTotals(stats, {.ghost = StatGhost::ON}).play,
              kirpich::systems::lifetimeTotals(stats, {.players = StatPlayers::TWO_GHOST}));
    EXPECT_EQ(twoPlayerTotals(stats, TwoPlayerSelection{}).play,
              kirpich::systems::lifetimeTotals(stats, {.players = StatPlayers::TWO}));
}
