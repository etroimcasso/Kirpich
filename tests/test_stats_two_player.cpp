// Two-player statistics: a round opened into the slice its rules and own start height name, the counts
// only two-player keeps, the match block, the all-time fold, and the stats-2p save document.

#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <vector>

#include <kirpich/game_type.h>
#include <kirpich/music_type.h>
#include <kirpich/serial_role.h>

#include <retropp/save_store.h>

#include "state/stats_persistence.h"
#include "state/stats_state.h"
#include "systems/boot.h"
#include "systems/game_context.h"
#include "systems/stats.h"

namespace {

using kirpich::RoundOutcome;
using kirpich::SerialRole;
using kirpich::StatFilter;
using kirpich::StatScope;
using kirpich::StatsState;
using kirpich::TwoPlayerCounts;
using kirpich::systems::GameContext;
namespace sys = kirpich::systems;

constexpr std::uint64_t kSecond = 1'000'000'000ULL;

// The two-player table's rule sets, by the rules a round was played under.
constexpr std::size_t kNoRules   = kirpich::twoPlayerRuleSet(false, {});
constexpr std::size_t kHeartRule = kirpich::twoPlayerRuleSet(true, {});
constexpr std::size_t kGhostRule = kirpich::twoPlayerRuleSet(false, {.ghost = true});
constexpr std::size_t kHeartAndGhost = kirpich::twoPlayerRuleSet(true, {.ghost = true});

// A copy about to start recording a two-player round, as the bulk transfer's end leaves it.
GameContext atRoundStart(SerialRole role, std::uint8_t masterHeight, std::uint8_t slaveHeight,
                         std::uint8_t heart) {
    GameContext game;
    game.multiplayer.role             = role;
    game.multiplayer.marioStartHeight = masterHeight;
    game.multiplayer.luigiStartHeight = slaveHeight;
    game.flow.twoPlayerHeart          = heart;
    game.flow.gameType                = kirpich::GameType::TYPE_B;
    game.flow.level                   = 1;
    game.flow.musicType               = kirpich::MusicType::MUSIC_C;
    return game;
}

// A match open at `height`, as its first round leaves it.
GameContext inMatch(SerialRole role, std::uint8_t height) {
    GameContext game = atRoundStart(role, height, height, 0);
    sys::beginTwoPlayerRound(game, 0);
    sys::endRound(game, 0);
    return game;
}

const TwoPlayerCounts& counts(const GameContext& game, std::uint8_t height) {
    return game.stats.twoPlayer[kNoRules][height].match;
}

// Every rule set filled, each count distinct across the sets and the heights.
StatsState populated() {
    StatsState stats;
    for (std::size_t set = 0; set < kirpich::kTwoPlayerRuleSets; ++set) {
        for (std::size_t h = 0; h < kirpich::kStatVariants; ++h) {
            const auto base = static_cast<std::uint32_t>(1000 * (set + 1) + 100 * h);
            kirpich::TwoPlayerSlice& slice  = stats.twoPlayer[set][h];
            slice.play.rounds               = base + 1;
            slice.play.seconds              = base + 2;
            slice.play.pieces[3]            = base + 3;
            slice.match.roundsWon           = base + 4;
            slice.match.longestMatchRounds  = base + 5;
            slice.match.garbageRowsReceived = base + 6;
            slice.match.roundsAsLuigi       = base + 7;
        }
    }
    stats.linkDrops = 0x01020304u;
    return stats;
}

// One 32-bit count as the documents write it.
void putCount(std::vector<std::byte>& bytes, std::uint32_t value) {
    for (int shift = 0; shift < 32; shift += 8) {
        bytes.push_back(static_cast<std::byte>((value >> shift) & 0xFFu));
    }
}

// A version 1 stats-2p image: six normal start heights, then six heart ones, each seventeen play
// counts and then eighteen two-player counts, then the link drops. Count `n` of record `r` is
// 100 * (r + 1) + n, so no two are alike.
constexpr std::uint32_t kV1LinkDrops = 0x0A0B0C0Du;

std::vector<std::byte> versionOneImage() {
    std::vector<std::byte> bytes;
    for (std::uint32_t record = 0; record < 12; ++record) {
        for (std::uint32_t count = 0; count < 35; ++count) putCount(bytes, 100 * (record + 1) + count);
    }
    putCount(bytes, kV1LinkDrops);
    return bytes;
}

}  // namespace

// A round goes to this side's own start height, in the heart set when the match's rule says so, and
// opens the match block; it arms no achievement round, and counts its music.
TEST(StatsTwoPlayer, ARoundGoesToItsOwnHeight) {
    GameContext master = atRoundStart(SerialRole::MASTER, 3, 1, 1);
    master.achievements.round.active = true;
    sys::beginTwoPlayerRound(master, 2 * kSecond);
    EXPECT_FALSE(master.achievements.round.active) << "no achievement round in two-player play";
    EXPECT_TRUE(master.stats.round.active);
    EXPECT_TRUE(master.stats.round.twoPlayer);
    EXPECT_TRUE(master.stats.match.active);
    EXPECT_EQ(master.stats.match.height, 3);
    EXPECT_TRUE(master.stats.match.heart);
    EXPECT_TRUE(master.stats.match.asMaster);
    EXPECT_EQ(master.stats.musicRounds[kirpich::musicTypeIndex(kirpich::MusicType::MUSIC_C)], 1u);

    sys::recordDrop(master);
    sys::recordLineClear(master, 2);
    sys::endRound(master, 7 * kSecond);
    const kirpich::StatSlice& slice = master.stats.twoPlayer[kHeartRule][3].play;
    EXPECT_EQ(slice.rounds, 1u);
    EXPECT_EQ(slice.seconds, 5u);
    EXPECT_EQ(slice.drops, 1u);
    EXPECT_EQ(slice.doubles, 1u);
    EXPECT_EQ(slice.score, 0u);
    EXPECT_EQ(master.stats.typeB[1][3].rounds, 0u) << "not a one-player Type B round";
    EXPECT_EQ(master.stats.twoPlayer[kNoRules][3].play.rounds, 0u);

    GameContext slave = atRoundStart(SerialRole::SLAVE, 3, 1, 0);
    sys::beginTwoPlayerRound(slave, 0);
    sys::endRound(slave, 0);
    EXPECT_EQ(slave.stats.twoPlayer[kNoRules][1].play.rounds, 1u);
    EXPECT_FALSE(slave.stats.match.asMaster);
}

// A round played with the ghost piece goes to the ghost set at its own height, under either heart rule
// and on both copies, and everything the round and its match count lands in that one set.
TEST(StatsTwoPlayer, ARoundIsFiledUnderItsRules) {
    for (const SerialRole role : {SerialRole::MASTER, SerialRole::SLAVE}) {
        for (const bool heart : {false, true}) {
            GameContext game = atRoundStart(role, 4, 4, heart ? 1 : 0);
            game.flow.twoPlayerRules.ghost = true;
            sys::beginTwoPlayerRound(game, 0);
            EXPECT_TRUE(game.stats.round.rules.ghost);
            EXPECT_TRUE(game.stats.match.rules.ghost);

            sys::recordDrop(game);
            sys::recordGarbageSent(game, 2);
            sys::endRound(game, 3 * kSecond);
            game.multiplayer.roundOutcome = RoundOutcome::WE_WON;
            sys::recordTwoPlayerOutcome(game);
            game.multiplayer.ourWins = 5;
            sys::recordMatchEnd(game);

            const std::size_t played = heart ? kHeartAndGhost : kGhostRule;
            const kirpich::TwoPlayerSlice& slice = game.stats.twoPlayer[played][4];
            EXPECT_EQ(slice.play.rounds, 1u);
            EXPECT_EQ(slice.play.seconds, 3u);
            EXPECT_EQ(slice.play.drops, 1u);
            EXPECT_EQ(slice.match.garbageRowsSent, 2u);
            EXPECT_EQ(slice.match.roundsWon, 1u);
            EXPECT_EQ(slice.match.matchesWon, 1u);
            for (std::size_t set = 0; set < kirpich::kTwoPlayerRuleSets; ++set) {
                if (set == played) continue;
                for (const kirpich::TwoPlayerSlice& other : game.stats.twoPlayer[set]) {
                    EXPECT_EQ(other, kirpich::TwoPlayerSlice{}) << "set " << set;
                }
            }
        }
    }
}

// The rules are taken when the round opens: the flow's rules changing under it leave the round and the
// match where they started. A one-player round carries no rule.
TEST(StatsTwoPlayer, TheRulesAreLatchedWhenTheRoundOpens) {
    GameContext game = atRoundStart(SerialRole::MASTER, 1, 1, 0);
    game.flow.twoPlayerRules.ghost = true;
    sys::beginTwoPlayerRound(game, 0);
    game.flow.twoPlayerRules.ghost = false;
    sys::recordGarbageReceived(game, 1);
    sys::endRound(game, kSecond);
    EXPECT_EQ(game.stats.twoPlayer[kGhostRule][1].play.rounds, 1u);
    EXPECT_EQ(game.stats.twoPlayer[kGhostRule][1].match.garbageRowsReceived, 1u);
    EXPECT_EQ(game.stats.twoPlayer[kNoRules][1], kirpich::TwoPlayerSlice{});

    GameContext solo;
    solo.flow.twoPlayerRules.ghost = true;
    sys::beginRound(solo, 0);
    EXPECT_EQ(solo.stats.round.rules, kirpich::GameRules{});
}

// A later round of the same match keeps the match block as its first round set it.
TEST(StatsTwoPlayer, TheMatchBlockIsSetByItsFirstRound) {
    GameContext game = inMatch(SerialRole::MASTER, 2);
    game.multiplayer.marioStartHeight = 5;
    sys::beginTwoPlayerRound(game, 0);
    EXPECT_EQ(game.stats.match.height, 2);
}

// How a round ended, split by its cause, and which side this copy played.
TEST(StatsTwoPlayer, TheOutcomeIsCountedByItsCause) {
    struct Case {
        RoundOutcome outcome;
        bool         lines;
        std::uint8_t sent;
        bool         drawn;
        std::uint32_t TwoPlayerCounts::*field;
    };
    for (const Case c : {
             Case{RoundOutcome::WE_WON, true, 0x77, false, &TwoPlayerCounts::wonByLines},
             Case{RoundOutcome::WE_WON, false, 4, false, &TwoPlayerCounts::wonByTopOut},
             Case{RoundOutcome::WE_LOST, false, 0xAA, false, &TwoPlayerCounts::lostByTopOut},
             Case{RoundOutcome::WE_LOST, false, 9, false, &TwoPlayerCounts::lostByLines},
             Case{RoundOutcome::WE_WON, true, 0x77, true, &TwoPlayerCounts::roundsDrawn},
         }) {
        GameContext game = inMatch(SerialRole::SLAVE, 4);
        game.multiplayer.roundOutcome     = c.outcome;
        game.multiplayer.linesGoalReached = c.lines;
        game.multiplayer.outgoingStatus   = c.sent;
        game.multiplayer.winDoesNotCount  = c.drawn;
        sys::recordTwoPlayerOutcome(game);

        const TwoPlayerCounts& n = counts(game, 4);
        EXPECT_EQ(n.*c.field, 1u);
        EXPECT_EQ(n.roundsWon, !c.drawn && c.outcome == RoundOutcome::WE_WON ? 1u : 0u);
        EXPECT_EQ(n.roundsLost, !c.drawn && c.outcome == RoundOutcome::WE_LOST ? 1u : 0u);
        EXPECT_EQ(n.wonByLines + n.wonByTopOut, n.roundsWon);
        EXPECT_EQ(n.lostByLines + n.lostByTopOut, n.roundsLost);
        EXPECT_EQ(n.roundsAsLuigi, 1u);
        EXPECT_EQ(n.roundsAsMario, 0u);
        EXPECT_EQ(game.stats.match.rounds, 1);
    }
}

// Garbage both ways, the match's end, its abandonment, and a dropped link.
TEST(StatsTwoPlayer, GarbageAndMatchesAreCounted) {
    GameContext game = inMatch(SerialRole::MASTER, 0);
    sys::recordGarbageSent(game, 4);
    sys::recordGarbageSent(game, 1);
    sys::recordGarbageReceived(game, 2);
    sys::recordGarbageSent(game, 0);
    EXPECT_EQ(counts(game, 0).garbageRowsSent, 5u);
    EXPECT_EQ(counts(game, 0).attacksSent, 2u);
    EXPECT_EQ(counts(game, 0).garbageRowsReceived, 2u);
    EXPECT_EQ(counts(game, 0).attacksReceived, 1u);

    game.stats.match.rounds  = 6;
    game.multiplayer.ourWins = 5;
    sys::recordMatchEnd(game);
    EXPECT_EQ(counts(game, 0).matches, 1u);
    EXPECT_EQ(counts(game, 0).matchesWon, 1u);
    EXPECT_EQ(counts(game, 0).longestMatchRounds, 6u);
    EXPECT_FALSE(game.stats.match.active);

    GameContext lost = inMatch(SerialRole::MASTER, 0);
    lost.stats.match.rounds    = 4;
    lost.multiplayer.theirWins = 5;
    sys::recordMatchEnd(lost);
    EXPECT_EQ(counts(lost, 0).matchesLost, 1u);
    EXPECT_EQ(counts(lost, 0).longestMatchRounds, 4u);

    GameContext seven = inMatch(SerialRole::MASTER, 0);
    seven.flow.twoPlayerRules.wins = 7;
    seven.multiplayer.ourWins      = 7;
    sys::recordMatchEnd(seven);
    EXPECT_EQ(counts(seven, 0).matchesWon, 1u) << "won at the rule's tally";
    GameContext fiveOfSeven = inMatch(SerialRole::MASTER, 0);
    fiveOfSeven.flow.twoPlayerRules.wins = 7;
    fiveOfSeven.multiplayer.ourWins      = 5;
    sys::recordMatchEnd(fiveOfSeven);
    EXPECT_EQ(counts(fiveOfSeven, 0).matchesLost, 1u) << "five wins nothing in a match to seven";

    GameContext left = inMatch(SerialRole::SLAVE, 1);
    sys::recordMatchAbandoned(left);
    EXPECT_EQ(counts(left, 1).matches, 1u);
    EXPECT_EQ(counts(left, 1).matchesAbandoned, 1u);
    EXPECT_FALSE(left.stats.match.active);

    sys::recordLinkDropped(left);
    EXPECT_EQ(left.stats.linkDrops, 1u);
}

// With no match open the two-player counts are left alone, and so is everything else.
TEST(StatsTwoPlayer, NothingIsCountedOutsideAMatch) {
    GameContext game;
    game.multiplayer.roundOutcome = RoundOutcome::WE_WON;
    game.multiplayer.ourWins      = 5;
    const StatsState before = game.stats;
    sys::recordTwoPlayerOutcome(game);
    sys::recordGarbageSent(game, 3);
    sys::recordGarbageReceived(game, 3);
    sys::recordMatchEnd(game);
    sys::recordMatchAbandoned(game);
    EXPECT_EQ(game.stats, before);
}

// The whole game's totals take the two-player play slices in under each heart scope, and so does the
// longest round; a game type's totals do not.
TEST(StatsTwoPlayer, TheLifetimeTotalsFoldTwoPlayerIn) {
    StatsState stats;
    stats.typeA[0].rounds               = 1;
    stats.twoPlayer[kNoRules][2].play.rounds      = 3;
    stats.twoPlayer[kNoRules][2].play.pieces[1]   = 7;
    stats.twoPlayer[kHeartRule][5].play.rounds = 4;
    stats.twoPlayer[kHeartRule][5].play.longestRoundSeconds = 900;

    EXPECT_EQ(sys::lifetimeTotals(stats, StatFilter{.heart = StatScope::NORMAL}).rounds, 4u);
    EXPECT_EQ(sys::lifetimeTotals(stats, StatFilter{.heart = StatScope::NORMAL}).pieces[1], 7u);
    EXPECT_EQ(sys::lifetimeTotals(stats, StatFilter{.heart = StatScope::HEART}).rounds, 4u);
    EXPECT_EQ(sys::lifetimeTotals(stats, StatFilter{.heart = StatScope::ALL}).rounds, 8u);
    EXPECT_EQ(sys::lifetimeTotals(stats, StatFilter{.heart = StatScope::ALL}).longestRoundSeconds,
              900u);
    EXPECT_EQ(sys::totalsFor(stats, kirpich::GameType::TYPE_B, StatScope::ALL).rounds, 0u);

    const sys::LongestRound heart = sys::longestRound(stats, StatFilter{.heart = StatScope::HEART});
    ASSERT_TRUE(heart.any);
    EXPECT_EQ(heart.seconds, 900u);
    EXPECT_TRUE(heart.at.twoPlayer);
    EXPECT_TRUE(heart.at.heart);
    EXPECT_EQ(heart.at.variant, 5u);
}

// Two sets of counts add, and the longest match takes the larger.
TEST(StatsTwoPlayer, TwoPlayerCountsFold) {
    TwoPlayerCounts total{.roundsWon = 2, .longestMatchRounds = 7, .roundsAsLuigi = 1};
    sys::foldTwoPlayerCounts(total, TwoPlayerCounts{.roundsWon = 3, .matchesAbandoned = 1,
                                                    .longestMatchRounds = 5, .attacksReceived = 9});
    EXPECT_EQ(total.roundsWon, 5u);
    EXPECT_EQ(total.matchesAbandoned, 1u);
    EXPECT_EQ(total.longestMatchRounds, 7u);
    EXPECT_EQ(total.attacksReceived, 9u);
    EXPECT_EQ(total.roundsAsLuigi, 1u);
}

// The stats-2p image: its size, a round trip, a wrong length refused; the released documents' sizes
// unchanged.
TEST(StatsTwoPlayer, TheDocumentRoundTrips) {
    EXPECT_EQ(kirpich::kStatsTwoPlayerImageBytes, 4u * 6u * (68u + 72u) + 4u);
    EXPECT_EQ(kirpich::kStatsTwoPlayerImageBytesV1, 2u * 6u * (68u + 72u) + 4u);
    EXPECT_EQ(kirpich::kStatsImageBytes, 8860u);
    EXPECT_EQ(kirpich::kStatsHeartImageBytes, 8840u);

    const StatsState saved = populated();
    const auto       image = kirpich::encodeStatsTwoPlayer(saved);
    StatsState       loaded;
    ASSERT_TRUE(kirpich::decodeStatsTwoPlayer(image, loaded));
    EXPECT_EQ(loaded.twoPlayer, saved.twoPlayer);
    EXPECT_EQ(loaded.linkDrops, saved.linkDrops);
    EXPECT_EQ(image[image.size() - 4], 0x04) << "the link drops last, little-endian";

    const std::vector<std::uint8_t> shortImage(image.begin(), image.end() - 1);
    StatsState                      untouched;
    EXPECT_FALSE(kirpich::decodeStatsTwoPlayer(shortImage, untouched));
    EXPECT_EQ(untouched, StatsState{});
}

// The sets are written in order - no rules, heart, ghost, heart and ghost - each record its play counts
// first, so the first count of set `n` is where the sets before it end.
TEST(StatsTwoPlayer, TheDocumentHoldsTheSetsInOrder) {
    const auto image = kirpich::encodeStatsTwoPlayer(populated());
    for (std::size_t set = 0; set < kirpich::kTwoPlayerRuleSets; ++set) {
        const std::size_t at = set * 6 * (68 + 72);
        EXPECT_EQ(image[at] | (image[at + 1] << 8), static_cast<int>(1000 * (set + 1) + 1))
            << "set " << set;
    }
    EXPECT_EQ(kNoRules, 0u);
    EXPECT_EQ(kHeartRule, 1u);
    EXPECT_EQ(kGhostRule, 2u);
    EXPECT_EQ(kHeartAndGhost, 3u);
}

// Version 1 to version 2: the twelve records unmoved, the two ghost sets at zero behind them, and the
// link drops last. A payload of any other length is handed back as it came.
TEST(StatsTwoPlayer, TheMigrationAddsTheGhostSetsBehindTheOthers) {
    constexpr std::size_t        kRecords = 12 * (68 + 72);
    const std::vector<std::byte> before   = versionOneImage();
    ASSERT_EQ(before.size(), kirpich::kStatsTwoPlayerImageBytesV1);

    const std::vector<std::byte> after = kirpich::migrateStatsTwoPlayerV1ToV2(before);
    ASSERT_EQ(after.size(), kirpich::kStatsTwoPlayerImageBytes);
    EXPECT_TRUE(std::equal(before.begin(), before.begin() + kRecords, after.begin()));
    EXPECT_TRUE(std::all_of(after.begin() + kRecords, after.end() - 4,
                            [](std::byte b) { return b == std::byte{0}; }));
    EXPECT_TRUE(std::equal(before.end() - 4, before.end(), after.end() - 4));

    const std::vector<std::byte> shorter(before.begin(), before.end() - 1);
    EXPECT_EQ(kirpich::migrateStatsTwoPlayerV1ToV2(shorter), shorter);
    EXPECT_EQ(kirpich::migrateStatsTwoPlayerV1ToV2(after), after) << "already version 2";
}

// A version 1 document in a store loads with every figure where it was recorded. The main document's
// loader runs first on the same store, as it does at boot, and registers a step from version 1 of its
// own; this document still goes through its own.
TEST(StatsTwoPlayer, AVersionOneDocumentLoadsWhereItWasRecorded) {
    const std::filesystem::path root =
        std::filesystem::temp_directory_path() / "kirpich_stats_two_player_v1_store";
    std::filesystem::remove_all(root);
    {
        auto store = retropp::SaveStore::atPath(root);
        ASSERT_TRUE(store.write("stats-2p", 1, versionOneImage()));

        StatsState state;
        EXPECT_FALSE(kirpich::loadStats(store, state)) << "absent";
        ASSERT_TRUE(kirpich::loadStatsTwoPlayer(store, state));
        for (std::uint32_t record = 0; record < 12; ++record) {
            const std::size_t set    = record < 6 ? kNoRules : kHeartRule;
            const auto&       slice  = state.twoPlayer[set][record % 6];
            const auto        base   = 100 * (record + 1);
            EXPECT_EQ(slice.play.rounds, base) << "record " << record;
            EXPECT_EQ(slice.play.pieces[6], base + 16) << "record " << record;
            EXPECT_EQ(slice.match.roundsWon, base + 17) << "record " << record;
            EXPECT_EQ(slice.match.roundsAsLuigi, base + 34) << "record " << record;
        }
        for (const std::size_t set : {kGhostRule, kHeartAndGhost}) {
            for (const kirpich::TwoPlayerSlice& slice : state.twoPlayer[set]) {
                EXPECT_EQ(slice, kirpich::TwoPlayerSlice{});
            }
        }
        EXPECT_EQ(state.linkDrops, kV1LinkDrops);
    }
    std::filesystem::remove_all(root);
}

// Through a hermetic store: absent leaves the boot zeros, a save round-trips beside the other two.
TEST(StatsTwoPlayer, TheDocumentLoadsFromTheStore) {
    const std::filesystem::path root =
        std::filesystem::temp_directory_path() / "kirpich_stats_two_player_store";
    std::filesystem::remove_all(root);

    {
        auto       store = retropp::SaveStore::atPath(root);
        StatsState state;
        EXPECT_FALSE(kirpich::loadStatsTwoPlayer(store, state));
        EXPECT_EQ(state, StatsState{});
    }
    {
        auto             store = retropp::SaveStore::atPath(root);
        const StatsState saved = populated();
        ASSERT_TRUE(kirpich::saveStats(saved, store));
        ASSERT_TRUE(kirpich::saveStatsHeart(saved, store));
        ASSERT_TRUE(kirpich::saveStatsTwoPlayer(saved, store));

        StatsState loaded;
        ASSERT_TRUE(kirpich::loadStats(store, loaded));
        ASSERT_TRUE(kirpich::loadStatsHeart(store, loaded));
        ASSERT_TRUE(kirpich::loadStatsTwoPlayer(store, loaded));
        EXPECT_EQ(loaded.twoPlayer, saved.twoPlayer);
            EXPECT_EQ(loaded.linkDrops, saved.linkDrops);
    }
    std::filesystem::remove_all(root);
}

// A soft reset keeps the two-player table with the rest of the statistics.
TEST(StatsTwoPlayer, ASoftResetKeepsTheTable) {
    GameContext game;
    game.stats = populated();
    const StatsState kept = game.stats;
    sys::softReset(game);
    EXPECT_EQ(game.stats.twoPlayer, kept.twoPlayer);
    EXPECT_EQ(game.stats.linkDrops, kept.linkDrops);
}
