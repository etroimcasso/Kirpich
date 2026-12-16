#include "systems/stats_pages.h"

#include "systems/achievements.h"  // achievementsUnlocked / achievementsTotal

#include <algorithm>
#include <cstdio>
#include <iterator>

#include <kirpich/char_tile.h>
#include <kirpich/music_type.h>

#include "data/sfx.h"              // SquareSfxId
#include "systems/readouts.h"      // drawNumber
#include "systems/rising_floor.h"  // kTypeCRiseValues
#include "systems/screen.h"        // writeMapText

namespace kirpich::systems {

namespace {

// ── What the pages are called ─────────────────────────────────────────────────────────────────────
//
// Written without commas or apostrophes, and in one case, because that is what the font has.

constexpr std::string_view kAllTimeTitles[] = {
    "play time", "rounds", "score", "clears", "pieces", "favorites",
};
constexpr std::string_view kModeTitles[]      = {"figures", "pieces"};
constexpr std::string_view kTwoPlayerTitles[] = {
    "figures", "rounds", "matches", "garbage", "attacks", "sides", "pieces",
};
constexpr std::string_view kAchievementsTitles[] = {"achievements"};

// Which page of a branch draws the seven shapes.
constexpr std::size_t kAllTimePiecesPage   = 4;
constexpr std::size_t kModePiecesPage      = 1;
constexpr std::size_t kTwoPlayerPiecesPage = 6;

static_assert(kModePiecesPage == std::size(kModeTitles) - 1 &&
                  kTwoPlayerPiecesPage == std::size(kTwoPlayerTitles) - 1,
              "a game type's and the 2p branch's pieces page is their last");

// What a figure with nothing behind it says. A fold over an empty table has no answer, and a first
// slot shown as though it did would read as a real one.
constexpr std::string_view kNothingYet = "none";

constexpr auto kCursorGlyph = static_cast<std::uint8_t>(CharTile::HYPHEN);

// The heart that marks heart mode: beside a heart position on a picker, and beside an all-time
// record sourced from a heart round. It is a background-map tile rather than text - the glyph has no
// letter, so writeMapText cannot spell it - and the stats screens draw their own opaque background,
// so the tile shows on its own without the sprite the difficulty-screen indicator needs over borrowed
// art.
constexpr auto kHeartGlyph = static_cast<std::uint8_t>(CharTile::HEART);

// ── Short values, carried by value ────────────────────────────────────────────────────────────────
//
// A page's values are worked out as it is drawn and written straight into the map, so nothing has to
// outlive the call that draws it - which is the property the paged screen is built around.

struct ShortText {
    std::array<char, 16> chars{};
    std::uint8_t         size = 0;

    [[nodiscard]] std::string_view view() const { return {chars.data(), size}; }
};

ShortText numberText(std::uint32_t value) {
    ShortText text;
    const int written = std::snprintf(text.chars.data(), text.chars.size(), "%u",
                                      static_cast<unsigned>(value));
    text.size         = written > 0 ? static_cast<std::uint8_t>(written) : 0;
    return text;
}

ShortText wordText(std::string_view word) {
    ShortText         text;
    const std::size_t size = std::min(word.size(), text.chars.size());
    std::copy_n(word.begin(), size, text.chars.begin());
    text.size = static_cast<std::uint8_t>(size);
    return text;
}

// What the achievements figure is labelled, and the width it has to stay inside: the label runs from
// kStatsLabelCol and the figure is right-aligned to kStatsValueEndCol, so anything past that is
// overwritten by the figure rather than wrapped or dropped.
constexpr std::string_view kAchievementsLabel = "achieved";
constexpr std::size_t      kUnlockedTextCells = 5;  // "12-36"

static_assert(kAchievementsLabel.size() <= kStatsValueEndCol + 1 - kStatsLabelCol -
                                               kUnlockedTextCells,
              "the label has to clear the cells the figure's own two parts take");

// How much of the achievement set has been earned, as one figure of two parts. The font has no
// slash, so the two are joined by the hyphen it does have.
ShortText unlockedText(std::size_t unlocked, std::size_t total) {
    ShortText text;
    const int written = std::snprintf(text.chars.data(), text.chars.size(), "%u-%u",
                                      static_cast<unsigned>(unlocked), static_cast<unsigned>(total));
    text.size         = written > 0 ? static_cast<std::uint8_t>(written) : 0;
    return text;
}

// The letter a game type is named by on screen. Lowercase, as every other string these screens draw
// is: the font has one case.
char typeLetter(GameType type) {
    switch (type) {
        case GameType::TYPE_B: return 'b';
        case GameType::TYPE_C: return 'c';
        case GameType::TYPE_A: break;
    }
    return 'a';
}

// What two-player play is called on screen, where a game type would be named by its letter.
constexpr std::string_view kTwoPlayerName = "2p";

// A Type C rise as the interval the player picked rather than as the index it is stored at. The
// stored index is 0-5 and appears nowhere in the game, so printing it would show a number nobody has
// ever seen.
unsigned riseValueAt(std::uint8_t index) {
    const std::size_t slot = std::min<std::size_t>(index, kTypeCRiseChoiceCount - 1);
    return kTypeCRiseValues[slot];
}

// Which combination a round was played at: "a-5" for Type A, which is picked by level alone, "b-1-3"
// or "c-7-12" for the two picked with a second value, and "2p-3" for a two-player round, which is
// picked by its start height alone.
//
// The separator is a hyphen because the font has no slash. It also has no colon and no question mark;
// what it does have inside the range both tile sets share is letters, digits, a period and a hyphen,
// and text a build cannot spell writes nothing at all (writeMapText, systems/screen.h).
ShortText combinationText(const RoundCombination& at) {
    ShortText text;

    int written = 0;
    if (at.twoPlayer) {
        written = std::snprintf(text.chars.data(), text.chars.size(), "%.*s-%u",
                                static_cast<int>(kTwoPlayerName.size()), kTwoPlayerName.data(),
                                static_cast<unsigned>(at.variant));
    } else if (!at.hasVariant) {
        written = std::snprintf(text.chars.data(), text.chars.size(), "%c-%u", typeLetter(at.type),
                                static_cast<unsigned>(at.level));
    } else {
        const unsigned second =
            at.type == GameType::TYPE_C ? riseValueAt(at.variant) : static_cast<unsigned>(at.variant);
        written = std::snprintf(text.chars.data(), text.chars.size(), "%c-%u-%u",
                                typeLetter(at.type), static_cast<unsigned>(at.level), second);
    }

    text.size = written > 0 ? static_cast<std::uint8_t>(written) : 0;
    return text;
}

// What a music selection is called on the selection screen it was made on.
std::string_view musicName(MusicType type) {
    switch (type) {
        case MusicType::MUSIC_A: return "a";
        case MusicType::MUSIC_B: return "b";
        case MusicType::MUSIC_C: return "c";
        case MusicType::OFF:     break;
    }
    return "off";
}

// ── The picker ────────────────────────────────────────────────────────────────────────────────────
//
// Each row is one axis, and a row's positions are `all` followed by that axis's own values - so
// position 0 folds the axis and position n + 1 is value n. An axis value is a byte, with kStatAxisAll
// (or anything past the axis) meaning `all`. There are four kinds of axis:
//
//   - a game type's level and second axis, on statsLevel and statsVariant. The level axis reaches
//     twice as far once heart has been unlocked: 0-9 the cartridge levels, 10-19 the same numbers
//     played in heart mode.
//   - the 2p height axis, on statsVariant: 0-5, and once heart has been unlocked 6-11, the same
//     heights played under a heart rule.
//   - the 2p ghost axis, on statsGhost: off and on. It is the same length always, because the ghost
//     piece is an ordinary rule of the game and not something to discover.
//   - the All Time filter's two rows, on statsFilter: players (one, two, 2p ghost) and heart (normal,
//     heart).
//
// The rows whose values are named rather than numbered - ghost, players and heart - are held as the
// byte for their position, so the same arithmetic walks them.
//
// Until a heart round has been played, the level axis and the 2p height axis stop at their last normal
// value. The All Time heart row is there always.

// Those rows' values as axis bytes, and back. ALL is the `all` position.
std::uint8_t playersValue(StatPlayers players) noexcept {
    switch (players) {
        case StatPlayers::ONE:       return 0;
        case StatPlayers::TWO:       return 1;
        case StatPlayers::TWO_GHOST: return 2;
        case StatPlayers::ALL:       break;
    }
    return kStatAxisAll;
}

StatPlayers playersAt(std::uint8_t value) noexcept {
    switch (value) {
        case 0:  return StatPlayers::ONE;
        case 1:  return StatPlayers::TWO;
        case 2:  return StatPlayers::TWO_GHOST;
        default: return StatPlayers::ALL;
    }
}

std::uint8_t heartValue(StatScope heart) noexcept {
    switch (heart) {
        case StatScope::NORMAL: return 0;
        case StatScope::HEART:  return 1;
        case StatScope::ALL:    break;
    }
    return kStatAxisAll;
}

StatScope heartAt(std::uint8_t value) noexcept {
    switch (value) {
        case 0:  return StatScope::NORMAL;
        case 1:  return StatScope::HEART;
        default: return StatScope::ALL;
    }
}

std::uint8_t ghostValue(StatGhost ghost) noexcept {
    switch (ghost) {
        case StatGhost::OFF: return 0;
        case StatGhost::ON:  return 1;
        case StatGhost::ALL: break;
    }
    return kStatAxisAll;
}

StatGhost ghostAt(std::uint8_t value) noexcept {
    switch (value) {
        case 0:  return StatGhost::OFF;
        case 1:  return StatGhost::ON;
        default: return StatGhost::ALL;
    }
}

// Those rows' words, in position order after `all`, and the row each second one is.
constexpr std::string_view kPlayersWords[] = {"one", "two", "2p ghost"};
constexpr std::string_view kHeartWords[]   = {"normal", "heart"};
constexpr std::string_view kGhostWords[]   = {"off", "on"};
constexpr std::size_t      kAllTimeHeartRow   = 1;
constexpr std::size_t      kTwoPlayerGhostRow = 1;

static_assert(std::size(kPlayersWords) == 3 && std::size(kHeartWords) == 2 &&
                  std::size(kGhostWords) == 2,
              "a word for every value a row steps through after all");
static_assert(std::ranges::all_of(kPlayersWords,
                                  [](std::string_view word) {
                                      return word.size() <= kWideOptionValueWidth;
                                  }),
              "every players value fits the wide scroller's field");

std::size_t axisCount(StatsBranch branch, std::size_t row, bool heartUnlocked) noexcept {
    switch (branch) {
        case StatsBranch::ALL_TIME:
            return row == kAllTimeHeartRow ? std::size(kHeartWords) : std::size(kPlayersWords);
        case StatsBranch::TWO_PLAYER:
            if (row == kTwoPlayerGhostRow) return std::size(kGhostWords);
            return heartUnlocked ? 2 * kStatVariants : kStatVariants;
        case StatsBranch::MODE_A:
        case StatsBranch::MODE_B:
        case StatsBranch::MODE_C:
        case StatsBranch::ACHIEVEMENTS:
            break;
    }
    if (row != 0) return kStatVariants;
    return heartUnlocked ? 2 * kStatLevels : kStatLevels;
}

std::uint8_t axisValue(const ScreenUiState& ui, StatsBranch branch, std::size_t row) noexcept {
    switch (branch) {
        case StatsBranch::ALL_TIME:
            return row == kAllTimeHeartRow ? heartValue(ui.statsFilter.heart)
                                           : playersValue(ui.statsFilter.players);
        case StatsBranch::TWO_PLAYER:
            return row == kTwoPlayerGhostRow ? ghostValue(ui.statsGhost) : ui.statsVariant;
        case StatsBranch::MODE_A:
        case StatsBranch::MODE_B:
        case StatsBranch::MODE_C:
        case StatsBranch::ACHIEVEMENTS:
            break;
    }
    return row == 0 ? ui.statsLevel : ui.statsVariant;
}

void setAxisValue(ScreenUiState& ui, StatsBranch branch, std::size_t row,
                  std::uint8_t value) noexcept {
    switch (branch) {
        case StatsBranch::ALL_TIME:
            if (row == kAllTimeHeartRow) {
                ui.statsFilter.heart = heartAt(value);
            } else {
                ui.statsFilter.players = playersAt(value);
            }
            return;
        case StatsBranch::TWO_PLAYER:
            if (row == kTwoPlayerGhostRow) {
                ui.statsGhost = ghostAt(value);
            } else {
                ui.statsVariant = value;
            }
            return;
        case StatsBranch::MODE_A:
        case StatsBranch::MODE_B:
        case StatsBranch::MODE_C:
        case StatsBranch::ACHIEVEMENTS:
            break;
    }
    (row == 0 ? ui.statsLevel : ui.statsVariant) = value;
}

std::size_t axisPosition(std::uint8_t value, std::size_t count) noexcept {
    return value >= count ? 0 : static_cast<std::size_t>(value) + 1;
}

std::uint8_t axisValueAt(std::size_t position) noexcept {
    return position == 0 ? kStatAxisAll : static_cast<std::uint8_t>(position - 1);
}

// Whether an axis value is a heart position: a heart level on a game type's level axis, a heart
// height on the 2p height axis, or `heart` on the All Time heart row. This is what draws the heart beside
// it. On the two axes the gate extends it is only ever true once heart has been unlocked.
bool isHeartPosition(StatsBranch branch, std::size_t row, std::uint8_t value,
                     bool heartUnlocked) noexcept {
    switch (branch) {
        case StatsBranch::ALL_TIME:
            return row == kAllTimeHeartRow && heartAt(value) == StatScope::HEART;
        case StatsBranch::TWO_PLAYER:
            return row == 0 && heartUnlocked && value >= kStatVariants &&
                   value < 2 * kStatVariants;
        case StatsBranch::MODE_A:
        case StatsBranch::MODE_B:
        case StatsBranch::MODE_C:
            return row == 0 && heartUnlocked && value >= kStatLevels && value < 2 * kStatLevels;
        case StatsBranch::ACHIEVEMENTS:
            break;
    }
    return false;
}

std::string_view pickerLabel(StatsBranch branch, std::size_t row) noexcept {
    switch (branch) {
        case StatsBranch::ALL_TIME:   return row == kAllTimeHeartRow ? "heart" : "players";
        case StatsBranch::TWO_PLAYER: return row == kTwoPlayerGhostRow ? "ghost" : "height";
        case StatsBranch::MODE_A:
        case StatsBranch::MODE_B:
        case StatsBranch::MODE_C:
        case StatsBranch::ACHIEVEMENTS:
            break;
    }
    if (row == 0) return "level";
    return branch == StatsBranch::MODE_C ? "rise" : "height";
}

ShortText pickerValueText(StatsBranch branch, const ScreenUiState& ui, std::size_t row,
                          bool heartUnlocked) {
    const std::uint8_t value = axisValue(ui, branch, row);
    if (value >= axisCount(branch, row, heartUnlocked)) {
        return wordText("all");
    }
    if (branch == StatsBranch::ALL_TIME) {
        return wordText(row == kAllTimeHeartRow ? kHeartWords[value] : kPlayersWords[value]);
    }
    if (branch == StatsBranch::TWO_PLAYER && row == kTwoPlayerGhostRow) {
        return wordText(kGhostWords[value]);
    }
    if (row == 1 && branch == StatsBranch::MODE_C) {
        return numberText(riseValueAt(value));
    }
    // A heart level or height reads as its own number - the heart is the glyph paintPicker draws
    // after it, not part of the number itself.
    if (isHeartPosition(branch, row, value, heartUnlocked)) {
        const std::size_t axis = branch == StatsBranch::TWO_PLAYER ? kStatVariants : kStatLevels;
        return numberText(value - static_cast<std::uint32_t>(axis));
    }
    return numberText(value);
}

// The picker's rows, in the settings screen's own scroller columns: the label, the value, an arrow
// at each end there is somewhere to go, and the cursor beside the row the player is on. The All Time
// rows' values are words up to eight cells long, wider than the three-cell field, so they take the wide
// scroller shape; every other row's values are numbers, `all`, `off` and `on`, and take the narrow one.
void paintPicker(GameContext& game, StatsBranch branch) {
    const ScreenUiState& ui            = game.screens;
    BackgroundMap&       map           = game.display.displayedMap();
    const std::size_t    rows          = statsPickerRowCount(branch);
    const bool           heartUnlocked = heartEverRecorded(game.stats);
    const bool           wide          = branch == StatsBranch::ALL_TIME;
    const std::size_t    valueCol      = wide ? kWideOptionValueCol : kOptionValueCol;

    for (std::size_t row = 0; row < rows; ++row) {
        const std::size_t  line  = kStatsPickerFirstRow + kStatsPickerStride * row;
        const std::uint8_t value = axisValue(ui, branch, row);

        writeMapText(map, line, kStatsLabelCol, pickerLabel(branch, row));
        const ShortText text = pickerValueText(branch, ui, row, heartUnlocked);
        writeMapText(map, line, valueCol, text.view());

        // A heart position wears the heart in the cell after its value.
        if (isHeartPosition(branch, row, value, heartUnlocked)) {
            map[line][valueCol + text.size] = kHeartGlyph;
        }

        const std::size_t count    = axisCount(branch, row, heartUnlocked);
        const std::size_t position = axisPosition(value, count);
        const bool        left     = position > 0;
        const bool        right    = position + 1 <= count;
        if (wide) {
            placeWideScrollerArrows(game, row * 2, line, left, right);
        } else {
            placeScrollerArrows(game, row * 2, line, left, right);
        }

        if (row == ui.statsPickerRow && ui.cursorVisible) {
            map[line][kStatsCursorCol] = kCursorGlyph;
        }
    }
}

// ── The pages themselves ──────────────────────────────────────────────────────────────────────────
//
// Every page's figures start at kStatsModeFirstLine, under the picker, one to a row.

void paintPieceCounts(BackgroundMap& map, const std::array<std::uint32_t, kPieceKindCount>& counts) {
    for (std::size_t kind = 0; kind < kPieceKindCount; ++kind) {
        const StatsPieceSlot slot = statsPieceSlot(kind);
        drawNumber(map, statsPieceCountLine(slot.row), kStatsPieceCols[slot.column], counts[kind],
                   kStatsPieceCountPairs);
    }
}

// The heart that marks an all-time record as a single heart round's. It sits one cell past the shared
// value column, in the right margin every value stops short of, and is drawn only while the heart row
// reads `all` - under `normal` or `heart` the whole page is one heart choice and a per-record mark
// would say nothing. The players row does not change whether a heart record wears its heart.
void markAllTimeHeart(BackgroundMap& map, std::size_t line) {
    map[line][kStatsValueEndCol + 1] = kHeartGlyph;
}

void paintAllTimePage(BackgroundMap& map, const StatsState& stats, std::size_t page,
                      StatFilter filter, std::size_t unlocked, std::size_t total) {
    const StatSlice   life       = lifetimeTotals(stats, filter);
    const bool        whole      = filter == StatFilter{};
    const bool        heartMarks = filter.heart == StatScope::ALL;
    const std::size_t first      = kStatsModeFirstLine;

    switch (page) {
        case 0: {
            const LongestRound best = longestRound(stats, filter);
            std::size_t        line = first;
            // Program time is the whole application's - the title, the menus, every round of every
            // kind - so it belongs to no filter. It shows only while both rows read `all`; any other
            // view leads with its own round time instead. Every other figure here (the round time,
            // the longest round and its combination) is the filter's own.
            if (whole) {
                statTextLine(map, line++, "program",
                             formatDuration(stats.applicationSeconds).view());
            }
            statTextLine(map, line++, "rounds", formatDuration(life.seconds).view());
            statTextLine(map, line++, "longest", formatDuration(best.seconds).view());
            statTextLine(map, line, "at", best.any ? combinationText(best.at).view() : kNothingYet);
            if (heartMarks && best.any && best.at.heart) {
                markAllTimeHeart(map, line);
            }
            // How much of the achievement set has been earned. Like the program time above it, it
            // belongs to the whole game rather than to one filter, so it shows only while both rows
            // read `all`. The font has no slash, so it reads as one figure of two parts.
            //
            // The label names what is counted rather than the act of counting it: alone on a page of
            // durations and rounds, "earned" has no subject. It is the widest the line takes - the
            // label owns kStatsLabelCol through kStatsValueEndCol less the figure's own five cells,
            // and anything longer is overwritten by the figure.
            if (whole) {
                statTextLine(map, line + 1, kAchievementsLabel,
                             unlockedText(unlocked, total).view());
            }
            return;
        }
        case 1: {
            // Every mode keeps its line whatever the players row reads, and a mode the row leaves out
            // reads 0: nothing on these pages is hidden or moves, so a figure is always found in the
            // same place, and a 0 under `one`, `two` or `2p ghost` is the filter doing what it says.
            // Under `2p ghost` the 2p line is the rounds played with the ghost piece.
            const bool onePlayer = statReadsOnePlayer(filter.players);
            const bool twoPlayer = statReadsTwoPlayer(filter.players);
            const auto modeRounds = [&](GameType type) {
                return onePlayer ? roundsFor(stats, type, filter.heart) : 0u;
            };
            statLine(map, first + 0, "rounds", life.rounds, 3);
            statLine(map, first + 1, "mode a", modeRounds(GameType::TYPE_A), 3);
            statLine(map, first + 2, "mode b", modeRounds(GameType::TYPE_B), 3);
            statLine(map, first + 3, "mode c", modeRounds(GameType::TYPE_C), 3);
            statLine(map, first + 4, kTwoPlayerName,
                     twoPlayer ? twoPlayerRounds(stats, filter.heart, statGhostOf(filter.players))
                               : 0u,
                     3);
            return;
        }
        case 2:
            statLine(map, first + 0, "score", life.score, 5);
            statLine(map, first + 1, "lines", life.lines, 3);
            statLine(map, first + 2, "drops", life.drops, 3);
            return;
        case 3:
            statLine(map, first + 0, "singles", life.singles, 3);
            statLine(map, first + 1, "doubles", life.doubles, 3);
            statLine(map, first + 2, "triples", life.triples, 3);
            statLine(map, first + 3, "tetrises", life.tetrises, 3);
            return;
        case kAllTimePiecesPage:
            paintPieceCounts(map, life.pieces);
            return;
        default: break;
    }

    const FavoriteMode   mode  = favoriteMode(stats, filter);
    const FavoriteMusic  music = favoriteMusic(stats);
    const PreferredLevel level = preferredLevel(stats, filter);

    const char             letter   = typeLetter(mode.type);
    const std::string_view modeName = mode.twoPlayer ? kTwoPlayerName : std::string_view{&letter, 1};
    // Favorite mode is a mode and favorite music is global, so neither is heart-split and neither
    // wears the heart. Only the preferred level, which is one identifiable level, does. The level is
    // a one-player answer, so under the players row's `two` and `2p ghost` it reads `none`.
    statTextLine(map, first + 0, "mode", mode.any ? modeName : kNothingYet);
    statTextLine(map, first + 1, "music", music.any ? musicName(music.type) : kNothingYet);
    statTextLine(map, first + 2, "level", level.any ? numberText(level.level).view() : kNothingYet);
    if (heartMarks && level.any && level.heart) {
        markAllTimeHeart(map, first + 2);
    }
}

void paintModePage(GameContext& game, StatsBranch branch, std::size_t page) {
    BackgroundMap&  map    = game.display.displayedMap();
    const StatSlice totals = totalsForSelection(game.stats, statsSelection(game.screens, branch));

    if (page == kModePiecesPage) {
        paintPieceCounts(map, totals.pieces);
        return;
    }

    statLine(map, kStatsModeFirstLine + 0, "rounds", totals.rounds, 3);
    statTextLine(map, kStatsModeFirstLine + 1, "played", formatDuration(totals.seconds).view());
    statTextLine(map, kStatsModeFirstLine + 2, "longest",
                 formatDuration(totals.longestRoundSeconds).view());
    statLine(map, kStatsModeFirstLine + 3, "score", totals.score, 5);
    statLine(map, kStatsModeFirstLine + 4, "lines", totals.lines, 3);
    statLine(map, kStatsModeFirstLine + 5, "drops", totals.drops, 3);
}

TwoPlayerSelection twoPlayerSelection(const ScreenUiState& ui) noexcept {
    return TwoPlayerSelection{.height = ui.statsVariant, .ghost = ui.statsGhost};
}

// The 2p branch's pages. Every count a two-player round or match keeps is on one of them; the
// labels are nine cells or fewer, so each clears a three-pair value ending at kStatsValueEndCol.
void paintTwoPlayerPage(GameContext& game, std::size_t page) {
    BackgroundMap&        map    = game.display.displayedMap();
    const TwoPlayerSlice  totals = twoPlayerTotals(game.stats, twoPlayerSelection(game.screens));
    const StatSlice&      play   = totals.play;
    const TwoPlayerCounts& match = totals.match;
    const std::size_t     first  = kStatsModeFirstLine;

    switch (page) {
        case 0:
            // No score line: a two-player round scores nothing, and a 0 shown as a figure would read
            // as a real answer.
            statLine(map, first + 0, "rounds", play.rounds, 3);
            statTextLine(map, first + 1, "played", formatDuration(play.seconds).view());
            statTextLine(map, first + 2, "longest",
                         formatDuration(play.longestRoundSeconds).view());
            statLine(map, first + 3, "lines", play.lines, 3);
            statLine(map, first + 4, "drops", play.drops, 3);
            return;
        case 1:
            // Each total is followed by its two ways: a round is won by this side's lines or by the
            // other side topping out, and lost by this side topping out or by the other side's lines.
            // The two lines under a total carry no "by" - the order says it, and "by top out" would
            // run into the value.
            statLine(map, first + 0, "won", match.roundsWon, 3);
            statLine(map, first + 1, "lines", match.wonByLines, 3);
            statLine(map, first + 2, "top out", match.wonByTopOut, 3);
            statLine(map, first + 3, "lost", match.roundsLost, 3);
            statLine(map, first + 4, "top out", match.lostByTopOut, 3);
            statLine(map, first + 5, "lines", match.lostByLines, 3);
            statLine(map, first + 6, "drawn", match.roundsDrawn, 3);
            return;
        case 2:
            statLine(map, first + 0, "matches", match.matches, 3);
            statLine(map, first + 1, "won", match.matchesWon, 3);
            statLine(map, first + 2, "lost", match.matchesLost, 3);
            statLine(map, first + 3, "abandoned", match.matchesAbandoned, 3);
            statLine(map, first + 4, "longest", match.longestMatchRounds, 3);
            // A dropped link belongs to no start height - it can happen before one is chosen - so
            // this count is drawn whatever the picker reads, as the program time is drawn whatever
            // the All Time filter's own figures are.
            statLine(map, first + 5, "link lost", game.stats.linkDrops, 3);
            return;
        case 3:
            statLine(map, first + 0, "sent", match.garbageRowsSent, 3);
            statLine(map, first + 1, "received", match.garbageRowsReceived, 3);
            return;
        case 4:
            statLine(map, first + 0, "sent", match.attacksSent, 3);
            statLine(map, first + 1, "received", match.attacksReceived, 3);
            return;
        case 5:
            statLine(map, first + 0, "mario", match.roundsAsMario, 3);
            statLine(map, first + 1, "luigi", match.roundsAsLuigi, 3);
            return;
        default:
            paintPieceCounts(map, play.pieces);
            return;
    }
}

void paintStatsPage(GameContext& game, std::size_t page) {
    const StatsBranch branch = statsBranchOf(game.screens.statsBranch);

    // The achievements are their own screen (systems/achievements_screen.h), which the chooser opens
    // directly, so that branch never reaches the paged readout.
    if (branch == StatsBranch::ACHIEVEMENTS) {
        return;
    }

    paintPicker(game, branch);

    switch (branch) {
        case StatsBranch::ALL_TIME:
            paintAllTimePage(game.display.displayedMap(), game.stats, page,
                             game.screens.statsFilter, achievementsUnlocked(game),
                             achievementsTotal());
            return;
        case StatsBranch::TWO_PLAYER:
            paintTwoPlayerPage(game, page);
            return;
        case StatsBranch::MODE_A:
        case StatsBranch::MODE_B:
        case StatsBranch::MODE_C:
        case StatsBranch::ACHIEVEMENTS:
            break;
    }
    paintModePage(game, branch, page);
}

// ── Walking and changing ──────────────────────────────────────────────────────────────────────────

// A branch with a picker owns its whole vertical walk: down the picker's rows and then on to the next
// page, which is what makes the two one motion rather than two modes. A branch without one leaves
// its steps to the screen's own page turn.
bool walkStatsPage(GameContext& game, std::size_t page, int delta) {
    const StatsBranch branch = statsBranchOf(game.screens.statsBranch);
    const std::size_t rows   = statsPickerRowCount(branch);
    if (rows == 0) {
        return false;
    }

    ScreenUiState&    ui    = game.screens;
    const std::size_t pages = statsPageCount(branch);

    if (delta > 0) {
        if (static_cast<std::size_t>(ui.statsPickerRow) + 1 < rows) {
            ++ui.statsPickerRow;
        } else if (page + 1 < pages) {
            ui.statsPage      = static_cast<std::uint8_t>(page + 1);
            ui.statsPickerRow = 0;
        } else {
            return true;  // the last row of the last page: an end stop, and not a page turn either
        }
        game.audioCues.square = SquareSfxId::TINK;
        return true;
    }

    if (ui.statsPickerRow > 0) {
        --ui.statsPickerRow;
    } else if (page > 0) {
        ui.statsPage      = static_cast<std::uint8_t>(page - 1);
        ui.statsPickerRow = static_cast<std::uint8_t>(rows - 1);
    } else {
        // The top row of the first page is an end stop, not a way out. B is what leaves a screen,
        // everywhere in the game.
        return true;
    }
    game.audioCues.square = SquareSfxId::TINK;
    return true;
}

// Left and right move the value on the row the cursor is on, with the end stops every scroller in the
// game has.
void adjustStatsPicker(GameContext& game, std::size_t /*page*/, int delta) {
    const StatsBranch branch = statsBranchOf(game.screens.statsBranch);
    const std::size_t rows   = statsPickerRowCount(branch);
    if (rows == 0) {
        return;
    }

    ScreenUiState&    ui  = game.screens;
    const std::size_t row = std::min<std::size_t>(ui.statsPickerRow, rows - 1);

    const std::size_t count = axisCount(branch, row, heartEverRecorded(game.stats));
    const int position = static_cast<int>(axisPosition(axisValue(ui, branch, row), count)) + delta;
    if (position < 0 || position > static_cast<int>(count)) {
        return;
    }

    setAxisValue(ui, branch, row, axisValueAt(static_cast<std::size_t>(position)));
    game.audioCues.square = SquareSfxId::TINK;
}

}  // namespace

StatsBranch statsBranchOf(std::uint8_t row) noexcept {
    return row < kStatsBranchCount ? static_cast<StatsBranch>(row) : StatsBranch::ALL_TIME;
}

std::size_t statsPageCount(StatsBranch branch) noexcept {
    switch (branch) {
        case StatsBranch::ALL_TIME:     return std::size(kAllTimeTitles);
        case StatsBranch::TWO_PLAYER:   return std::size(kTwoPlayerTitles);
        case StatsBranch::ACHIEVEMENTS: return std::size(kAchievementsTitles);
        case StatsBranch::MODE_A:
        case StatsBranch::MODE_B:
        case StatsBranch::MODE_C:       break;
    }
    return std::size(kModeTitles);
}

std::string_view statsPageTitle(StatsBranch branch, std::size_t page) noexcept {
    const auto name = [page](const auto& titles) {
        return titles[std::min(page, std::size(titles) - 1)];
    };
    switch (branch) {
        case StatsBranch::ALL_TIME:     return name(kAllTimeTitles);
        case StatsBranch::TWO_PLAYER:   return name(kTwoPlayerTitles);
        case StatsBranch::ACHIEVEMENTS: return name(kAchievementsTitles);
        case StatsBranch::MODE_A:
        case StatsBranch::MODE_B:
        case StatsBranch::MODE_C:       break;
    }
    return name(kModeTitles);
}

bool statsBranchIsMode(StatsBranch branch) noexcept {
    return branch == StatsBranch::MODE_A || branch == StatsBranch::MODE_B ||
           branch == StatsBranch::MODE_C;
}

GameType statsBranchType(StatsBranch branch) noexcept {
    switch (branch) {
        case StatsBranch::MODE_B: return GameType::TYPE_B;
        case StatsBranch::MODE_C: return GameType::TYPE_C;
        case StatsBranch::ALL_TIME:
        case StatsBranch::MODE_A:
        case StatsBranch::TWO_PLAYER:
        case StatsBranch::ACHIEVEMENTS: break;
    }
    return GameType::TYPE_A;
}

bool statsPageIsPieces(StatsBranch branch, std::size_t page) noexcept {
    switch (branch) {
        case StatsBranch::ALL_TIME:     return page == kAllTimePiecesPage;
        case StatsBranch::TWO_PLAYER:   return page == kTwoPlayerPiecesPage;
        case StatsBranch::ACHIEVEMENTS: return false;
        case StatsBranch::MODE_A:
        case StatsBranch::MODE_B:
        case StatsBranch::MODE_C:       break;
    }
    return page == kModePiecesPage;
}

std::size_t statsPickerRowCount(StatsBranch branch) noexcept {
    switch (branch) {
        case StatsBranch::ALL_TIME:   return 2;  // players and heart
        case StatsBranch::TWO_PLAYER: return 2;  // height and ghost
        case StatsBranch::MODE_A:     return 1;  // Type A is picked by level alone
        case StatsBranch::MODE_B:
        case StatsBranch::MODE_C:     return 2;
        case StatsBranch::ACHIEVEMENTS: break;
    }
    return 0;
}

StatSelection statsSelection(const ScreenUiState& ui, StatsBranch branch) noexcept {
    return StatSelection{.type    = statsBranchType(branch),
                         .level   = ui.statsLevel,
                         .variant = ui.statsVariant};
}

std::array<std::uint32_t, kPieceKindCount> statsPieceCounts(const StatsState&    stats,
                                                            const ScreenUiState& ui,
                                                            StatsBranch          branch) {
    if (statsBranchIsMode(branch)) {
        return totalsForSelection(stats, statsSelection(ui, branch)).pieces;
    }
    if (branch == StatsBranch::TWO_PLAYER) {
        return twoPlayerTotals(stats, twoPlayerSelection(ui)).play.pieces;
    }
    return lifetimeTotals(stats, ui.statsFilter).pieces;
}

void statLine(BackgroundMap& map, std::size_t line, std::string_view label, std::uint32_t value,
              std::uint8_t digitPairs) {
    writeMapText(map, line, kStatsLabelCol, label);

    const std::size_t width = std::size_t{2} * digitPairs;
    const std::size_t col   = width > kStatsValueEndCol ? 0 : kStatsValueEndCol + 1 - width;
    drawNumber(map, line, col, value, digitPairs);
}

void statTextLine(BackgroundMap& map, std::size_t line, std::string_view label,
                  std::string_view value) {
    writeMapText(map, line, kStatsLabelCol, label);

    const std::size_t col = value.size() > kStatsValueEndCol + 1 - kStatsLabelCol
                                ? kStatsLabelCol
                                : kStatsValueEndCol + 1 - value.size();
    writeMapText(map, line, col, value);
}

PageWiring statsPageWiring() {
    return PageWiring{
        .count = [](const GameContext& game) {
            return statsPageCount(statsBranchOf(game.screens.statsBranch));
        },
        .title =
            [](const GameContext& game, std::size_t page) {
                return statsPageTitle(statsBranchOf(game.screens.statsBranch), page);
            },
        .paintPage = [](GameContext& game, std::size_t page) { paintStatsPage(game, page); },
        // B leaves the branch for the screen that opened it, which is what an unset seam does.
        .walk = [](GameContext& game, std::size_t page,
                   int delta) { return walkStatsPage(game, page, delta); },
        .adjust = [](GameContext& game, std::size_t page,
                     int delta) { adjustStatsPicker(game, page, delta); },
    };
}

}  // namespace kirpich::systems
