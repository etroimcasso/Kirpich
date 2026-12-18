#pragma once

// What the player has done, kept across launches: one tally per difficulty combination, and the
// program's own running time.
//
// A round belongs to the combination it was started in — a Type A level, a Type B level and start
// height, a Type C level and rise, or a two-player round's rules and own start height — which for the
// three game types is the same slice its top score would land in. Nothing above that level is stored: a game type's totals are the sum
// of its slices, the whole game's are the sum of all of them, and the longest round anywhere is the
// largest of them, whose identity is the slice it was found in. Storing those rollups as well would
// be three levels that can disagree.
//
// The statistics screens read the tables through those folds (systems/stats.h): a game type's pages
// fold its own slices, the two-player pages fold the two-player slices, and the All Time pages fold
// every table the players and heart choices on their picker name.
//
// Recording does not depend on any setting. The stats screen can be switched off, and then the
// tables simply go unread - a player who turns it on later finds their whole history there.
//
// The tables persist in their own save documents, beside the settings and the top scores
// (src/state/stats_persistence.h). The round-in-progress block and the match block below do not:
// they are the current round's and the current match's bookkeeping and mean nothing after the program
// stops, the same way HighScoreState's name-entry bytes are left out of its own document.

#include <array>
#include <cstddef>
#include <cstdint>

#include <kirpich/game_type.h>
#include <kirpich/music_type.h>
#include <kirpich/piece_kind.h>

#include "state/game_rules.h"  // GameRules

namespace kirpich {

// What one difficulty combination accumulates. Every field is a plain running count except
// longestRoundSeconds, which is the largest single round played there — the one field that folds by
// taking the larger of two rather than by adding them.
struct StatSlice {
    std::uint32_t rounds              = 0;
    std::uint32_t seconds             = 0;  // time actually played here, pauses excluded
    std::uint32_t longestRoundSeconds = 0;
    std::uint32_t drops               = 0;
    std::uint32_t score               = 0;
    std::uint32_t lines               = 0;
    std::uint32_t singles             = 0;
    std::uint32_t doubles             = 0;
    std::uint32_t triples             = 0;
    std::uint32_t tetrises            = 0;

    // How many of each shape have come to rest here, indexed by PieceKind. Counted at the same moment
    // as `drops`, so the seven of them sum to exactly that - two figures a player can see on the same
    // screen, agreeing by construction rather than by arithmetic that could drift.
    //
    // Thirty-two bits each, like every other count in this slice, and for that reason: a narrower
    // field would stop climbing while `drops` kept going, and the two would visibly disagree on the
    // screens that show both. Seven more counts cost 28 bytes a slice.
    std::array<std::uint32_t, kPieceKindCount> pieces{};

    friend constexpr bool operator==(const StatSlice&, const StatSlice&) = default;
};

// How many starting levels every game type offers, and how many values the second axis carries -
// Type B's six start heights and Type C's six rises, which are the same axis in both tables. Type A
// is picked by level alone and so has no second axis at all.
inline constexpr std::size_t kStatLevels   = 10;
inline constexpr std::size_t kStatVariants = 6;

// How many sets of rules a two-player round can be played under, and which set a round's rules name.
// A set is one bit per rule: bit 0 the heart rule (the master's own setting,
// GameFlowState::twoPlayerHeart), bit 1 the ghost piece (GameRules::ghost). A further rule that changes how
// a round is played is the next bit, and doubles the count. The wins that take a match change how long a
// match is, not how a round is played, so they name no set. Sets 0 and 1 - no rules, and heart alone - are the two tables the
// stats-2p document's version 1 holds, in that order, which is what lets its migration keep every
// figure where it is (src/state/stats_persistence.h).
inline constexpr std::size_t kTwoPlayerRuleSets = 4;

[[nodiscard]] constexpr std::size_t twoPlayerRuleSet(bool heart, const GameRules& rules) noexcept {
    return (heart ? std::size_t{1} : std::size_t{0}) | (rules.ghost ? std::size_t{2} : std::size_t{0});
}

static_assert(twoPlayerRuleSet(true, GameRules{.ghost = true}) + 1 == kTwoPlayerRuleSets,
              "every combination of the heart and ghost rules has a set");

// Which set of tables a fold reads. Heart rounds keep their own tables (typeAHeart / typeBHeart /
// typeCHeart, and the twoPlayer table's heart sets below), so a rollup either reads the cartridge
// tables, the heart tables, or folds both together.
//
// This and the three types after it live here, in the stats data header, rather than beside the folds
// in systems/stats.h, because ScreenUiState carries a StatFilter and systems/stats.h already includes
// this header - putting them there instead would make the two headers include each other.
enum class StatScope : std::uint8_t {
    NORMAL,  // the cartridge tables
    HEART,   // the heart tables
    ALL,     // both, folded together
};

// Which two-player sets a fold reads along the ghost axis: the rounds played without the ghost piece,
// with it, or both folded together. The one-player tables have no ghost axis - the rule exists only in
// a two-player game - so this reaches only the two-player table.
enum class StatGhost : std::uint8_t {
    OFF,  // the sets whose ghost bit is clear
    ON,   // the sets whose ghost bit is set
    ALL,  // both, folded together
};

// Which players' tables a whole-game fold reads. One-player rounds are the three game types' tables;
// two-player rounds are the two-player table's sets. The choices are inclusive: TWO is every
// two-player round, and TWO_GHOST the ones among them played with the ghost piece on. ALL folds
// everything, which is what "all time" means. The All Time picker's `players` row reads them as all,
// one, two and 2p ghost.
enum class StatPlayers : std::uint8_t {
    ONE,        // the three game types' tables
    TWO,        // the two-player table, every set
    TWO_GHOST,  // the two-player table's ghost sets alone
    ALL,        // the game types and every two-player set, folded together
};

// What the all-time pages read: a players choice and a heart choice, each stepped on its own picker
// row. Both default to ALL - the whole game - which is the value the All Time pages open on.
struct StatFilter {
    StatPlayers players = StatPlayers::ALL;
    StatScope   heart   = StatScope::ALL;

    friend constexpr bool operator==(const StatFilter&, const StatFilter&) = default;
};

// What only a two-player round or match has to count, beside the StatSlice every mode fills. Every
// field is a running count except longestMatchRounds, which folds by taking the larger of two.
//
// A round is won or lost one of two ways, and each count is split by how: a side wins by clearing its
// thirty lines first or by the other side topping out, and loses the other way round, so
// wonByLines + wonByTopOut == roundsWon and lostByTopOut + lostByLines == roundsLost. A round both
// sides ended in the same exchange counts for nobody and is roundsDrawn. A match is won, lost or
// abandoned - left by a reset, a quit or the link dropping before either side reached four - so
// matchesWon + matchesLost + matchesAbandoned == matches.
struct TwoPlayerCounts {
    std::uint32_t roundsWon    = 0;
    std::uint32_t wonByLines   = 0;
    std::uint32_t wonByTopOut  = 0;
    std::uint32_t roundsLost   = 0;
    std::uint32_t lostByTopOut = 0;
    std::uint32_t lostByLines  = 0;
    std::uint32_t roundsDrawn  = 0;

    std::uint32_t matches          = 0;
    std::uint32_t matchesWon       = 0;
    std::uint32_t matchesLost      = 0;
    std::uint32_t matchesAbandoned = 0;
    std::uint32_t longestMatchRounds = 0;  // the most rounds a match played here has lasted

    std::uint32_t garbageRowsSent     = 0;  // rows of garbage this side's clears sent the other side
    std::uint32_t garbageRowsReceived = 0;  // rows of garbage that rose into this side's field
    std::uint32_t attacksSent         = 0;  // how many attacks those rows went in
    std::uint32_t attacksReceived     = 0;

    std::uint32_t roundsAsMario = 0;  // rounds played as the master
    std::uint32_t roundsAsLuigi = 0;  // rounds played as the slave

    friend constexpr bool operator==(const TwoPlayerCounts&, const TwoPlayerCounts&) = default;
};

// One two-player start height's record under one set of rules: what every mode counts, and what only
// two-player counts.
struct TwoPlayerSlice {
    StatSlice       play{};   // rounds, time, drops, pieces, lines and clears, as every mode keeps them
    TwoPlayerCounts match{};  // wins, losses, matches and garbage

    friend constexpr bool operator==(const TwoPlayerSlice&, const TwoPlayerSlice&) = default;
};

// The match being played right now. Opened by its first round's start and closed when a side's tally wins
// it or the match is abandoned. It is what the match's counts find their slice by once the
// round block below has been cleared at the end of each round: the start height, the heart rule and
// the host's rules stay the same for every round of a match, so the match's first round decides its
// slice.
struct TwoPlayerMatch {
    bool         active   = false;
    std::uint8_t height   = 0;      // this side's own start height, 0-5
    bool         heart    = false;  // the match plays at heart gravity
    GameRules    rules{};           // the host's rules, the same for every round of a match
    bool         asMaster = false;  // this side is the master
    std::uint8_t rounds   = 0;      // rounds finished so far, drawn ones included

    friend constexpr bool operator==(const TwoPlayerMatch&, const TwoPlayerMatch&) = default;
};

// The round being played right now, so that its counts can be attributed to the slice it started in
// rather than to whatever the flow state says when it ends - a Type A round levels up as it runs,
// and it still belongs to the level it was picked at.
//
// The two nanosecond fields are how a round is timed without a timer: `stampNanos` is the clock
// reading when play last resumed, `bankedNanos` is everything played before that. A pause banks the
// stretch just played and an unpause re-stamps, so paused time is simply never added. Nanoseconds
// rather than seconds because the sum is converted once, at the end: banking whole seconds would
// throw away a fraction at every pause.
struct RoundInProgress {
    bool          active      = false;
    GameType      type{};
    std::uint8_t  level       = 0;
    std::uint8_t  variant     = 0;      // start height or rise index; meaningless when hasVariant is false
    bool          hasVariant  = false;
    bool          heart       = false;  // heart mode was on; selects the heart tables below
    bool          twoPlayer   = false;  // a two-player round; `variant` is this side's start height
    bool          asMaster    = false;  // a two-player round played as the master
    GameRules     rules{};              // a two-player round's rules (GameFlowState::twoPlayerRules);
                                        // every rule off in a one-player round
    std::uint64_t stampNanos  = 0;
    std::uint64_t bankedNanos = 0;

    friend constexpr bool operator==(const RoundInProgress&, const RoundInProgress&) = default;
};

struct StatsState {
    // Indexed [level], and [level][height] / [level][rise] for the two that have a second axis - the
    // shape the top-score tables use, for the same reason.
    std::array<StatSlice, kStatLevels>                              typeA{};
    std::array<std::array<StatSlice, kStatVariants>, kStatLevels>    typeB{};
    std::array<std::array<StatSlice, kStatVariants>, kStatLevels>    typeC{};

    // Heart-mode rounds keep their own tables, in the same three shapes: a heart round is the same
    // difficulty played harder, so mixing its figures with a normal round's would misreport both. A
    // round routes to one set or the other by RoundCombination::heart (src/state/game_flow_state.h),
    // read once at beginRound. These persist in their own save document (stats-heart), carrying the
    // three slice tables alone - the application total and the music counts below are global and stay
    // with the main document.
    std::array<StatSlice, kStatLevels>                              typeAHeart{};
    std::array<std::array<StatSlice, kStatVariants>, kStatLevels>    typeBHeart{};
    std::array<std::array<StatSlice, kStatVariants>, kStatLevels>    typeCHeart{};

    // Two-player rounds, indexed [twoPlayerRuleSet(heart, rules)][height]: the rules the round was
    // played under, then this side's own start height (0-5). A round routes by the heart rule the
    // master set and the rules the host set for the game (GameFlowState::twoPlayerHeart,
    // GameFlowState::twoPlayerRules), so a round played with help is never mixed with one played
    // without it. The whole table persists in its own save document (stats-2p).
    std::array<std::array<TwoPlayerSlice, kStatVariants>, kTwoPlayerRuleSets> twoPlayer{};

    // How many times the other copy has left the link while this one was connected to it. A count of
    // its own rather than a slice field, because a link can drop before a start height has been
    // chosen. It persists in the stats-2p document.
    std::uint32_t linkDrops = 0;

    // How long the program itself has run, across every launch. The one figure that is not a fold
    // over the tables: it counts the title screen and the menus, which belong to no round.
    std::uint32_t applicationSeconds = 0;

    // How many rounds have been played under each music selection, indexed by musicTypeIndex.
    //
    // The second figure that cannot be a fold, and for a different reason: music is not part of a
    // combination. A round belongs to a game type, a level and a variant, and the song playing over
    // it is none of those - so there is nowhere in the slice table for this to live, and it is
    // counted alongside them instead.
    std::array<std::uint32_t, kMusicTypeCount> musicRounds{};

    // The current round, the current two-player match, and the current session's own timing. None of
    // them is written to disk.
    RoundInProgress round{};
    TwoPlayerMatch  match{};
    std::uint64_t   applicationStampNanos  = 0;
    std::uint64_t   applicationBankedNanos = 0;

    // Return every field to its boot (all-zero) value. The startup load fills the tables back in
    // from the save document; the reset chord puts them back by hand, because they outlive it.
    void reset() { *this = StatsState{}; }

    friend bool operator==(const StatsState&, const StatsState&) = default;
};

}  // namespace kirpich
