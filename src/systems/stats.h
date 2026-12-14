#pragma once

// Recording what was played, and reading it back.
//
// A round is timed by stamping rather than counting: it takes the clock when play starts and again
// when it ends, and the difference is what it cost. Pausing banks the stretch just played and
// unpausing re-stamps, so time spent paused - or on a screen opened from a pause - is never part of
// it. Nothing here runs per frame.
//
// Every count goes to the combination the round was STARTED in, latched once at the beginning. A
// Type A round levels up as it runs and still belongs to the level it was picked at, which is the
// same rule its top score follows.
//
// One gate covers the attract demo. A demo runs the same round pipeline as a player does, so
// beginRound refuses while one is running and leaves the round inactive; every other call here does
// nothing while inactive. That is why a title screen left alone all night records nothing.
//
// A two-player round opens through beginTwoPlayerRound instead, into the two-player tables, and then
// runs through the same calls as any other round: the drops, the pieces and the clears it records go
// to its own start height's slice, and endRound closes it. What only two-player has - wins, losses,
// matches and garbage - is recorded by the calls in the two-player section below, which find their
// slice through the match block rather than the round block, because they arrive after the round has
// been closed.
//
// Recording does not consult any setting - the stats screen can be switched off and the tables still
// fill, so a player who turns it on later finds their whole history there.

#include <array>
#include <cstdint>
#include <functional>
#include <string_view>

#include <kirpich/piece_kind.h>

#include "state/game_flow_state.h"   // RoundCombination
#include "state/screen_ui_state.h"   // kStatAxisAll
#include "state/stats_state.h"
#include "systems/game_context.h"

namespace kirpich::systems {

// The clock the timed calls below read, in nanoseconds from any fixed origin. It reaches the
// gameplay handlers through GameplayWiring and the host holds it directly; only the engine's
// monotonic Clock is ever behind it, so it never runs backwards.
using NowNanos = std::function<std::uint64_t()>;

// ── Recording ─────────────────────────────────────────────────────────────────────────────────────

// Start recording a round. Closes out one still open first, so a round that was never ended cannot
// leak into the next; refuses while a demo is running, which is what keeps attract play out of the
// tables.
void beginRound(GameContext& game, std::uint64_t nowNanos);

// Finish the round: add its time, its score and its round to the slice it was started in, and let its
// length compete for that slice's longest. Idempotent - calling it when no round is open does
// nothing, so the several ways a round can end may each call it without counting twice.
void endRound(GameContext& game, std::uint64_t nowNanos);

// Bank the stretch just played, and start a new one. Called either side of a pause.
void pauseRound(GameContext& game, std::uint64_t nowNanos);
void resumeRound(GameContext& game, std::uint64_t nowNanos);

// One piece has come to rest.
void recordDrop(GameContext& game);

// …and which shape it was. Called from the same place as recordDrop and for the same event, so the
// seven per-kind counts sum to the drop count exactly. A kind outside the seven is ignored rather
// than written anywhere.
void recordPiece(GameContext& game, PieceKind kind);

// `rows` rows have been cleared at once: counts the lines, and the clear under its own kind.
void recordLineClear(GameContext& game, std::uint8_t rows);

// ── Two-player ────────────────────────────────────────────────────────────────────────────────────
//
// Every call here but beginTwoPlayerRound and recordLinkDropped does nothing while no match is open,
// so a call reached outside two-player play records nothing.

// Start recording a two-player round, on both copies, once the round start's bulk transfer has
// finished. Closes any round still open first, as beginRound does. The round goes to this side's own
// start height (marioStartHeight on the master, luigiStartHeight on the slave) in the normal or the
// heart table by GameFlowState::twoPlayerHeart, and counts its music as beginRound does. It does not
// arm an achievement round: the achievement set has nothing for two-player play, so a two-player round
// that tops out raises no round-end check. Opens the match block if no match is open.
void beginTwoPlayerRound(GameContext& game, std::uint64_t nowNanos);

// Both copies have crossed the round-end barrier: count how the round ended for this side - won, lost
// or drawn, a win or a loss split by whether it came from the lines or from a top-out - and which side
// this copy played. Called once a round, at the transition to the victory or defeat screen.
void recordTwoPlayerOutcome(GameContext& game);

// An attack of `rows` rows has gone out to the other side.
void recordGarbageSent(GameContext& game, std::uint8_t rows);

// An attack of `rows` rows has risen into this side's field.
void recordGarbageReceived(GameContext& game, std::uint8_t rows);

// A side has reached four wins, shown as five: count the match as won or lost by this side's tally,
// let its round count compete for the longest, and close the match block.
void recordMatchEnd(GameContext& game);

// The match ended before either side reached four wins - a reset, a quit, or the link dropping: count
// it as abandoned and close the match block.
void recordMatchAbandoned(GameContext& game);

// The other copy has left the link. Counted whether or not a match is open.
void recordLinkDropped(GameContext& game);

// Add one set of two-player counts into another: every count adds, saturating, and
// longestMatchRounds takes the larger of the two.
void foldTwoPlayerCounts(TwoPlayerCounts& into, const TwoPlayerCounts& from);

// ── The program's own running time ────────────────────────────────────────────────────────────────

// Start the session's clock. The host calls this once, at startup.
void beginSession(GameContext& game, std::uint64_t nowNanos);

// Fold everything played since the last call into the stored total, keeping the part of a second
// that does not yet make a whole one. The host calls this wherever it already saves, so a crash
// costs the time since then rather than the whole session.
void bankApplicationTime(GameContext& game, std::uint64_t nowNanos);

// ── Reading it back ───────────────────────────────────────────────────────────────────────────────
//
// Every rollup below takes a StatScope: NORMAL reads the cartridge tables, HEART the heart tables,
// ALL folds both. The scope is an explicit argument rather than a default so that every call site
// states which tables it means. The all-time pages carry it from the scope sub-menu the player picked
// (systems/stats_screens.h); the per-mode pages carry it on the level axis instead (see
// totalsForSelection). favoriteMusic below takes no scope: music is not part of a combination and is
// not split by heart, so it is always the whole game's.

// One game type's totals, and the whole game's. Both are folds over the slices - the running counts
// add, and the longest round takes the larger of the two rather than their sum. The whole game's
// totals take the two-player tables' play slices in beside the three game types', under the same
// scope; a game type's totals do not, because two-player is not one of the three.
[[nodiscard]] StatSlice totalsFor(const StatsState& stats, GameType type, StatScope scope);
[[nodiscard]] StatSlice lifetimeTotals(const StatsState& stats, StatScope scope);

// The longest single one-player round, and where it was played. The combination is the slice the
// round was found in rather than a stored field, so the length and the label it is shown under cannot
// disagree. The two-player tables are not walked: a combination has no way to name a two-player round. Ties go to the first slice in walk order - Type A by level, then Type B and Type C by
// level and then by their second axis; under ALL the cartridge tables are walked before the heart
// ones, so a tie there keeps the cartridge slice. `at.heart` is the winning slice's own heart-ness,
// which is what lets an all-time record wear the heart. `any` is false when nothing has been played
// at all.
struct LongestRound {
    std::uint32_t    seconds = 0;
    RoundCombination at{};
    bool             any = false;
};

[[nodiscard]] LongestRound longestRound(const StatsState& stats, StatScope scope);

// How many rounds one game type has seen. The same fold totalsFor performs, named on its own because
// the pages that compare the three types want only this one number out of it.
[[nodiscard]] std::uint32_t roundsFor(const StatsState& stats, GameType type, StatScope scope);

// Whether any heart round has ever been recorded: a fold over the three heart slice tables for a
// single non-zero round count. This is the discovery gate the stats screens read - heart content
// stays hidden until a heart game has actually been played - and it needs no stored flag, because the
// heart tables themselves persist. It does NOT gate the difficulty-screen leaderboard, which is only
// reached with heart mode already switched on.
[[nodiscard]] bool heartEverRecorded(const StatsState& stats);

// The three answers the all-time favorites page gives, each an argmax over rounds played.
//
// A tie goes to the first in walk order, which is the rule longestRound already follows: game types
// in the order A, B, C; levels from 0 up; music selections from A up. `any` is false when nothing has
// been played at all, and the page then says so rather than showing a first-slot default that reads
// as a real answer.
struct FavoriteMode {
    GameType      type{};
    std::uint32_t rounds = 0;
    bool          any    = false;

    friend constexpr bool operator==(const FavoriteMode&, const FavoriteMode&) = default;
};

struct FavoriteMusic {
    MusicType     type{};
    std::uint32_t rounds = 0;
    bool          any    = false;

    friend constexpr bool operator==(const FavoriteMusic&, const FavoriteMusic&) = default;
};

struct PreferredLevel {
    std::uint8_t  level  = 0;
    std::uint32_t rounds = 0;
    bool          any    = false;

    // Whether the winning level is a heart level. Under ALL scope a normal level and a heart level of
    // the same number are separate candidates, so the argmax can land on either; this says which, and
    // is what lets the all-time combined view mark a heart-sourced preferred level. It is meaningful
    // only under ALL - under NORMAL it is always false, under HEART always true, and neither of those
    // views draws the marker.
    bool          heart  = false;

    friend constexpr bool operator==(const PreferredLevel&, const PreferredLevel&) = default;
};

// The favorite game type and the preferred starting level take a scope; the favorite music does
// not, because music is global and not heart-split.
[[nodiscard]] FavoriteMode  favoriteMode(const StatsState& stats, StatScope scope);
[[nodiscard]] FavoriteMusic favoriteMusic(const StatsState& stats);

// Across all three game types: the starting level more rounds have been played at than any other.
// Under ALL a normal level and a heart level are counted separately, so a heart level can win in its
// own right (PreferredLevel::heart then true); the walk takes the cartridge levels before the heart
// ones, so a tie keeps the cartridge level.
[[nodiscard]] PreferredLevel preferredLevel(const StatsState& stats, StatScope scope);

// What a game type's pages are currently reading: one type, and each of its two axes either at one
// value or folded away.
//
// A level of kStatAxisAll folds every level; a variant of kStatAxisAll folds every start height or
// rise. Both folded is the game type's own total, and totalsForSelection then returns exactly what
// totalsFor returns - two folds that could disagree would be two answers to one question. Type A has
// no second axis, so its variant is ignored whatever it holds. A value outside its axis is treated as
// the fold rather than as an empty slice, so a stale selection shows a total rather than nothing.
struct StatSelection {
    GameType     type{};
    std::uint8_t level   = kStatAxisAll;
    std::uint8_t variant = kStatAxisAll;

    friend constexpr bool operator==(const StatSelection&, const StatSelection&) = default;
};

[[nodiscard]] StatSlice totalsForSelection(const StatsState& stats, const StatSelection& selection);

// ── Showing a duration ────────────────────────────────────────────────────────────────────────────

// A formatted duration, carried by value so it can be handed straight to a text write without
// outliving a call. The font has no colon, so an hour and a minute are spelled with their own
// letters: "2H 05M" from an hour up, and "5M 03S" below one.
struct DurationText {
    std::array<char, 16> chars{};
    std::uint8_t         size = 0;

    [[nodiscard]] std::string_view view() const { return {chars.data(), size}; }
};

[[nodiscard]] DurationText formatDuration(std::uint32_t seconds);

}  // namespace kirpich::systems
