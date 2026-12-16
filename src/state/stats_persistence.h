#pragma once

// Statistics persistence: the wire codecs that turn the tables into flat byte images (and back), and
// the calls that carry those images through the engine's durable SaveStore. Three documents: `stats`
// holds the three one-player tables, the application total and the music counts; `stats-heart` the
// three heart tables; `stats-2p` the two-player table and the link-drop count.
//
// The `stats` payload is the three tables in the top-score document's own order - Type B, then Type A, then
// Type C - followed by the application total and the per-music round counts. Reusing that order
// rather than minting a second convention means one answer to "which block comes first" across both
// documents.
//
// A slice is its counts as little-endian 32-bit values, in the order StatSlice declares them. Every
// count is 32 bits wide whether or not it needs to be: a uniform slice makes the image's size a
// multiplication rather than a sum, and no count can ever be the one that overflows first.
//
// Only the tables and the lifetime counts are written. The round in progress and the match in
// progress are the current round's and match's bookkeeping and mean nothing after the program stops,
// so they are left out exactly as HighScoreState's name-entry bytes are left out of theirs.

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>
#include <vector>

#include <retropp/save_store.h>

#include "state/stats_state.h"

namespace kirpich {

// The statistics save document: name (spelled as a literal at the call sites too, as the other two
// documents' are), and its schema version.
//
// Version 2 widens a slice from ten counts to seventeen - the seven per-kind piece counts - and adds
// the per-music round counts after the application total. Its migration registers in loadStats
// immediately before its own read, because the store's version and its migrations are the store's,
// not the document's, and this store also carries the settings and the top scores at versions of
// their own.
inline constexpr std::string_view kStatsDocument      = "stats";
inline constexpr std::uint32_t    kStatsSchemaVersion = 2;

// Heart-mode statistics live in their own document, so the released `stats` document above is never
// touched. It carries only the three slice tables - the application total and the music counts are
// global and stay in the main document - so its image is the slice blocks alone (see
// kStatsHeartImageBytes below). Born at version 1, it has no older format to migrate from.
inline constexpr std::string_view kStatsHeartDocument      = "stats-heart";
inline constexpr std::uint32_t    kStatsHeartSchemaVersion = 1;

// The two-player table lives in a document of its own, so the released `stats` and `stats-heart`
// documents are never touched.
//
// Version 2 files the records by rule set: four sets of six start heights, in set order
// (twoPlayerRuleSet, src/state/stats_state.h). Version 1 holds two, normal then heart, which are sets
// 0 and 1, so its migration adds the two ghost sets at zero behind them, before the link-drop count.
inline constexpr std::string_view kStatsTwoPlayerDocument      = "stats-2p";
inline constexpr std::uint32_t    kStatsTwoPlayerSchemaVersion = 2;

// What one slice costs on the wire, and what each block and the whole document cost.
inline constexpr std::size_t kStatSliceCounts = 10 + kPieceKindCount;
inline constexpr std::size_t kStatSliceBytes  = kStatSliceCounts * 4;
inline constexpr std::size_t kStatsTypeABytes = kStatLevels * kStatSliceBytes;
inline constexpr std::size_t kStatsTypeBBytes = kStatLevels * kStatVariants * kStatSliceBytes;
inline constexpr std::size_t kStatsTypeCBytes = kStatsTypeBBytes;
inline constexpr std::size_t kStatsApplicationBytes = 4;
inline constexpr std::size_t kStatsMusicBytes       = kMusicTypeCount * 4;
inline constexpr std::size_t kStatsImageBytes = kStatsTypeBBytes + kStatsTypeABytes +
                                                kStatsTypeCBytes + kStatsApplicationBytes +
                                                kStatsMusicBytes;

// The heart document is the three slice tables alone - no application total, no music block - so its
// image is the main image's three slice blocks and nothing else.
inline constexpr std::size_t kStatsHeartImageBytes =
    kStatsTypeBBytes + kStatsTypeABytes + kStatsTypeCBytes;

// The two-player document: every rule set in order - no rules, heart, ghost, heart and ghost - and
// within a set the six start heights, each its play slice and then its two-player counts
// (little-endian 32-bit, in the order TwoPlayerCounts declares them), and then the link-drop count.
inline constexpr std::size_t kTwoPlayerCountsBytes = 18 * 4;
inline constexpr std::size_t kStatsLinkDropsBytes  = 4;
inline constexpr std::size_t kTwoPlayerRuleSetBytes =
    kStatVariants * (kStatSliceBytes + kTwoPlayerCountsBytes);
inline constexpr std::size_t kStatsTwoPlayerImageBytes =
    kTwoPlayerRuleSets * kTwoPlayerRuleSetBytes + kStatsLinkDropsBytes;

// What version 1 of the `stats` document wrote: the same three tables and the application total, with ten counts to a slice
// and no music block. Named so the migration and its test say the same numbers.
inline constexpr std::size_t kStatSliceBytesV1  = 10 * 4;
inline constexpr std::size_t kStatsImageBytesV1 =
    kStatLevels * kStatVariants * kStatSliceBytesV1 * 2 + kStatLevels * kStatSliceBytesV1 +
    kStatsApplicationBytes;

// What version 1 of the `stats-2p` document wrote: the first two rule sets and the link-drop count.
inline constexpr std::size_t kStatsTwoPlayerImageBytesV1 =
    2 * kTwoPlayerRuleSetBytes + kStatsLinkDropsBytes;

// Encode the tables and the application total into the wire image.
[[nodiscard]] std::array<std::uint8_t, kStatsImageBytes> encodeStats(const StatsState& state);

// Decode a wire image into `state`'s tables and application total. Returns false and leaves `state`
// untouched when the image is not exactly kStatsImageBytes; true on success. The round in progress
// is never written.
[[nodiscard]] bool decodeStats(std::span<const std::uint8_t> image, StatsState& state);

// Bring a version 1 `stats` image up to version 2.
//
// Not an append: version 2 widened the slice itself, so every one of the 130 slices grows in place -
// its ten counts survive and the seven piece counts arrive at zero behind them - and the music block
// arrives at zero after the application total. A player who has been recorded for months keeps every
// figure they had; the ones the format predates start from nothing, which is what they were.
//
// A payload that is not version 1's length is handed back untouched. Correcting a length is not this
// step's business - decodeStats refuses a wrong one downstream.
//
// Exposed so the step can be tested for what it does rather than only through a store.
[[nodiscard]] std::vector<std::byte> migrateStatsV1ToV2(std::vector<std::byte> payload);

// Persist the tables and the application total as document "stats" at the current schema version.
// Returns whatever the atomic write reports.
bool saveStats(const StatsState& state, retropp::SaveStore& store);

// Load them from the store. Absent document (ordinary first run) -> leave the boot zeros, return
// false. Present and valid -> decode, return true. Corrupt or wrong length -> log an error, leave the
// boot zeros, leave the damaged file in place, return false.
//
// Declares this document's schema version on the store before reading, because the version is the
// store's rather than the document's: every loader sharing a store must name its own version
// immediately before its own read (src/state/settings.h and high_score_persistence.h do the same).
bool loadStats(retropp::SaveStore& store, StatsState& state);

// Encode / decode the three heart slice tables. The image is the slice blocks alone
// (kStatsHeartImageBytes) - the application total and music counts are global and stay in the main
// document. decodeStatsHeart returns false and leaves `state` untouched on a wrong length; it writes
// only the three heart tables.
[[nodiscard]] std::array<std::uint8_t, kStatsHeartImageBytes> encodeStatsHeart(
    const StatsState& state);
[[nodiscard]] bool decodeStatsHeart(std::span<const std::uint8_t> image, StatsState& state);

// Persist / load the heart tables as document "stats-heart" at version 1. Same absent / valid /
// corrupt / wrong-length behavior as loadStats; an absent document is ordinary until the first heart
// round is recorded.
bool saveStatsHeart(const StatsState& state, retropp::SaveStore& store);
bool loadStatsHeart(retropp::SaveStore& store, StatsState& state);

// Encode / decode the two-player table, set by set and height by height, and the link-drop count
// (kStatsTwoPlayerImageBytes). decodeStatsTwoPlayer returns false and leaves `state` untouched on a
// wrong length; it writes only the two-player table and linkDrops.
[[nodiscard]] std::array<std::uint8_t, kStatsTwoPlayerImageBytes> encodeStatsTwoPlayer(
    const StatsState& state);
[[nodiscard]] bool decodeStatsTwoPlayer(std::span<const std::uint8_t> image, StatsState& state);

// Bring a version 1 `stats-2p` image up to version 2: its two sets stay where they are, the two ghost
// sets arrive at zero behind them, and the link-drop count closes the image. Every figure recorded
// before the ghost rule was kept stays in the set it was recorded in.
//
// A payload that is not version 1's length is handed back untouched, as migrateStatsV1ToV2 does, and
// decodeStatsTwoPlayer refuses it downstream. Exposed so the step can be tested on its own.
[[nodiscard]] std::vector<std::byte> migrateStatsTwoPlayerV1ToV2(std::vector<std::byte> payload);

// Persist / load the two-player table as document "stats-2p" at the current schema version. Same
// absent / valid / corrupt / wrong-length behavior as loadStats; an absent document is ordinary until
// the first two-player round is recorded. The loader registers its own migration immediately before
// its read, as loadStats does.
bool saveStatsTwoPlayer(const StatsState& state, retropp::SaveStore& store);
bool loadStatsTwoPlayer(retropp::SaveStore& store, StatsState& state);

}  // namespace kirpich
