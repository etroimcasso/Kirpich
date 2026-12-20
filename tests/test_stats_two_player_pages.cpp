// The statistics screens' two-player content - behavioral tests over the 2p branch's pages and its
// height and ghost picker (src/render/screens/stats_pages/stats_pages.h), the All Time branch's players and heart picker, and the
// two-player answers the all-time pages give.
//
// Device-free: the pages are pure logic over the game-state aggregate, and the picture is read back from the
// layers StatsPagesScreen returns - its text and hearts into the cell grid (layer_test::cellsOf), its picker
// arrows into the object entries they once were (Screen::oam). The screens are the port's own, so every asserted
// value comes from the surface's stated contract.

#include <gtest/gtest.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <string>
#include <string_view>

#include <kirpich/action.h>
#include <kirpich/char_tile.h>
#include <kirpich/game_state.h>

#include "data/charmap.h"
#include "retropp/input.h"
#include "state/display_state.h"
#include "state/screen_ui_state.h"
#include "state/settings.h"
#include "state/stats_state.h"
#include "systems/game_context.h"
#include "systems/game_state_dispatcher.h"
#include "layer_test_support.h"
#include "render/screens/list/screen.h"
#include "render/screens/stats_pages/screen.h"
#include "render/screens/stats_pages/stats_pages.h"
#include "systems/list_screen.h"
#include "systems/page_screen.h"
#include "systems/settings_screen.h"
#include "systems/stats.h"
#include "systems/achievements.h"
#include "systems/stats_screens.h"

namespace {

using kirpich::Action;
using kirpich::BackgroundMap;
using kirpich::CharTile;
using kirpich::GameState;
using kirpich::StatFilter;
using kirpich::StatGhost;
using kirpich::StatPlayers;
using kirpich::StatScope;
using kirpich::StatSlice;
using kirpich::kStatAxisAll;
using kirpich::systems::GameContext;
using kirpich::systems::kOptionLeftArrowCol;
using kirpich::systems::kOptionRightArrowCol;
using kirpich::systems::kOptionValueCol;
using kirpich::systems::kStatsLabelCol;
using kirpich::systems::kStatsModeFirstLine;
using kirpich::systems::kStatsPickerFirstRow;
using kirpich::systems::kStatsValueEndCol;
using kirpich::systems::kWideOptionLeftArrowCol;
using kirpich::systems::kWideOptionValueCol;
using kirpich::systems::StatsBranch;

// The two-player table's rule sets, by the rules a round was played under.
constexpr std::size_t kNoRules   = kirpich::twoPlayerRuleSet(false, {});
constexpr std::size_t kHeartRule = kirpich::twoPlayerRuleSet(true, {});
constexpr std::size_t kGhostRule = kirpich::twoPlayerRuleSet(false, {.ghost = true});

constexpr auto kSpace = static_cast<std::uint8_t>(CharTile::SPACE);
constexpr auto kZero  = static_cast<std::uint8_t>(CharTile::DIGIT_0);
constexpr auto kHeart = static_cast<std::uint8_t>(CharTile::HEART);

// A Game Boy object's x is its screen x plus eight, so a scroller arrow on cell column `col` is read back
// (Screen::oam) at this x.
constexpr std::uint8_t arrowX(std::size_t col) {
    return static_cast<std::uint8_t>(col * 8 + 8);
}

retropp::ActionSet actionSet(std::initializer_list<Action> as) {
    retropp::ActionSet s;
    for (const Action a : as) {
        s.set(retropp::actionId(a), true);
    }
    return s;
}

// Whether a row holds `text` from `col`, encoded the way every port screen writes it.
bool holdsText(const BackgroundMap& map, std::size_t row, std::size_t col, std::string_view text) {
    const auto glyphs = kirpich::encodeCharmapText(text);
    if (!glyphs) return false;
    for (std::size_t i = 0; i < glyphs->size(); ++i) {
        if (map[row][col + i] != static_cast<std::uint8_t>((*glyphs)[i])) return false;
    }
    return true;
}

// Whether a row holds `text` ending at the column every figure's value ends at.
bool holdsValue(const BackgroundMap& map, std::size_t row, std::string_view text) {
    return holdsText(map, row, kStatsValueEndCol + 1 - text.size(), text);
}

// A figure's three digit pairs, ending at the shared value column, read back as characters. A blank
// cell reads as a space, which is what a leading zero is drawn as.
std::string figureAt(const BackgroundMap& map, std::size_t row) {
    std::string read;
    for (std::size_t col = kStatsValueEndCol - 5; col <= kStatsValueEndCol; ++col) {
        const std::uint8_t cell = map[row][col];
        if (cell == kSpace) {
            read.push_back(' ');
        } else if (cell >= kZero && cell <= kZero + 9) {
            read.push_back(static_cast<char>('0' + (cell - kZero)));
        } else {
            read.push_back('?');
        }
    }
    return read;
}

// One branch's page screen, driven the way a frame drives it.
struct Screen {
    kirpich::systems::PageWiring wiring = kirpich::systems::statsPageWiring();
    GameContext                  game;

    void open(StatsBranch branch) {
        // What the statistics screen's own row does on the way in.
        game.screens.statsBranch    = static_cast<std::uint8_t>(branch);
        game.screens.statsLevel     = kStatAxisAll;
        game.screens.statsVariant   = kStatAxisAll;
        game.screens.statsPickerRow = 0;
        game.screens.statsFilter    = StatFilter{};
        game.screens.statsGhost     = StatGhost::ALL;
        kirpich::systems::openPageScreen(game, GameState::STATS_PAGE);
    }

    void show(std::size_t page) {
        game.screens.statsPage = static_cast<std::uint8_t>(page);
        step({});
    }

    void step(std::initializer_list<Action> as) {
        game.audioCues      = kirpich::systems::AudioCues{};
        game.joypad.pressed = actionSet(as);
        game.joypad.held    = actionSet(as);
        kirpich::systems::pageScreen(game, wiring);
    }

    // What the screen draws, and its text and hearts read back into the cell grid.
    [[nodiscard]] layer_test::Sprites sprites() const {
        return layer_test::contentOf(kirpich::render::StatsPagesScreen(
            game.screens, game.stats, kirpich::systems::achievementsUnlocked(game),
            kirpich::systems::achievementsTotal(), game.screens.cursorVisible, layer_test::markedAtlas(), 0));
    }
    [[nodiscard]] BackgroundMap map() const { return layer_test::cellsOf(sprites()); }

    // The picker's arrows laid out as the object entries they once were: entry 2r is row r's left arrow and 2r + 1
    // its right, each at its screen place plus the hardware's (8, 16); an arrow not drawn is an empty entry.
    [[nodiscard]] std::array<kirpich::OamEntry, 4> oam() const {
        std::array<kirpich::OamEntry, 4> entries{};
        // A selector names its arrows `<label>-left` and `<label>-right`; the row is the line it stands on.
        const auto endsWith = [](std::string_view key, std::string_view tail) {
            return key.size() >= tail.size() && key.substr(key.size() - tail.size()) == tail;
        };
        for (const retropp::Sprite& s : sprites()) {
            for (std::size_t row = 0; row < 2; ++row) {
                const int y = static_cast<int>(8 * (kStatsPickerFirstRow + kirpich::systems::kStatsPickerStride * row));
                const std::size_t entry = s.y != y                       ? 4
                                          : endsWith(s.key.value, "-left")  ? 2 * row
                                          : endsWith(s.key.value, "-right") ? 2 * row + 1
                                                                            : 4;
                if (entry < 4) {
                    entries[entry] = kirpich::OamEntry{.y    = static_cast<std::uint8_t>(s.y + 16),
                                                       .x    = static_cast<std::uint8_t>(s.x + 8),
                                                       .tile = kirpich::kSelectorTile};
                }
            }
        }
        return entries;
    }
};

// A two-player record whose every count is distinct, so a figure printed under the wrong label cannot
// match by accident. The counts keep the sums the struct states: the two ways of winning add to the
// rounds won, and so on.
kirpich::TwoPlayerSlice twoPlayerSliceAt(std::uint32_t seed) {
    kirpich::TwoPlayerSlice slice;
    slice.play = StatSlice{.rounds              = seed + 1,
                           .seconds             = seed + 2,
                           .longestRoundSeconds = seed + 3,
                           .drops               = seed + 4,
                           .lines               = seed + 6};
    for (std::size_t kind = 0; kind < kirpich::kPieceKindCount; ++kind) {
        slice.play.pieces[kind] = seed + 11 + static_cast<std::uint32_t>(kind);
    }
    slice.match = kirpich::TwoPlayerCounts{
        .roundsWon           = seed + 30,
        .wonByLines          = seed + 10,
        .wonByTopOut         = 20,
        .roundsLost          = seed + 70,
        .lostByTopOut        = seed + 30,
        .lostByLines         = 40,
        .roundsDrawn         = 5,
        .matches             = 60,
        .matchesWon          = 31,
        .matchesLost         = 22,
        .matchesAbandoned    = 7,
        .longestMatchRounds  = 9,
        .garbageRowsSent     = seed + 101,
        .garbageRowsReceived = seed + 102,
        .attacksSent         = seed + 103,
        .attacksReceived     = seed + 104,
        .roundsAsMario       = seed + 105,
        .roundsAsLuigi       = seed + 106,
    };
    return slice;
}

// ── The row ───────────────────────────────────────────────────────────────────────────────────────

// (1) The 2p row sits between mode c and achievements, the achievements row still carries its count,
// and taking the 2p row opens the 2p branch's pages.
TEST(StatsTwoPlayerPages, The2pRowSitsBetweenModeCAndAchievements) {
    kirpich::Settings                     settings;
    kirpich::systems::GameStateDispatcher dispatcher;
    kirpich::systems::installStatsScreens(dispatcher, settings, {},
                                          kirpich::systems::SettingsWiring{});

    GameContext game;
    game.achievements.unlocked[0].unlocked = true;
    kirpich::systems::openStatsMenu(game);
    dispatcher.tick(game, retropp::ActionSet{});

    const BackgroundMap map = layer_test::cellsOf(layer_test::contentOf(kirpich::render::ListScreen(
        game.screens, game, kirpich::systems::listWiringFor(GameState::STATS_MENU), true, layer_test::markedAtlas(),
        0)));
    using kirpich::systems::kListFirstRow;
    using kirpich::systems::kListTextCol;
    EXPECT_TRUE(holdsText(map, kListFirstRow + 3, kListTextCol, "mode c"));
    EXPECT_TRUE(holdsText(map, kListFirstRow + 4, kListTextCol, "2p"));
    EXPECT_TRUE(holdsText(map, kListFirstRow + 5, kListTextCol, "achievements"));
    EXPECT_TRUE(holdsText(map, kListFirstRow + 5, kListTextCol + 13, "1"))
        << "the achievements row lost its count";

    for (int i = 0; i < 4; ++i) {
        dispatcher.tick(game, retropp::ActionSet{});
        dispatcher.tick(game, actionSet({Action::MenuDown}));
    }
    dispatcher.tick(game, retropp::ActionSet{});
    dispatcher.tick(game, actionSet({Action::Confirm}));
    EXPECT_EQ(game.flow.gameState, GameState::STATS_PAGE);
    EXPECT_EQ(game.screens.statsBranch, static_cast<std::uint8_t>(StatsBranch::TWO_PLAYER));
}

// ── The 2p picker ─────────────────────────────────────────────────────────────────────────────────

// (2) The 2p pages' first picker row is `height`, opening on `all` and stepping through 0-5 with an end
// stop at 5 while heart is locked.
TEST(StatsTwoPlayerPages, TheHeightPickerStepsAllThenZeroToFive) {
    Screen screen;
    screen.open(StatsBranch::TWO_PLAYER);
    EXPECT_TRUE(holdsText(screen.map(), kStatsPickerFirstRow, kStatsLabelCol, "height"));
    EXPECT_TRUE(holdsText(screen.map(), kStatsPickerFirstRow, kOptionValueCol, "all"));

    for (std::uint8_t height = 0; height < kirpich::kStatVariants; ++height) {
        screen.step({Action::MenuRight});
        ASSERT_EQ(screen.game.screens.statsVariant, height);
        EXPECT_TRUE(holdsText(screen.map(), kStatsPickerFirstRow, kOptionValueCol,
                              std::to_string(height)));
    }
    screen.step({Action::MenuRight});
    EXPECT_EQ(screen.game.screens.statsVariant, kirpich::kStatVariants - 1)
        << "locked, the axis stops at height 5";
    EXPECT_EQ(screen.game.screens.statsLevel, kStatAxisAll) << "the 2p axis never moves the level";
}

// (3) Once heart has been played - here by one heart two-player round and nothing else - the height
// axis walks on into the heart heights, each its own number wearing the heart.
TEST(StatsTwoPlayerPages, TheHeightPickerReachesHeartHeightsOnceUnlocked) {
    Screen screen;
    screen.game.stats.twoPlayer[kHeartRule][0].play.rounds = 1;
    screen.open(StatsBranch::TWO_PLAYER);

    // all (position 0) -> height 5 (position 6) -> heart height 0 (position 7).
    for (int i = 0; i < 7; ++i) screen.step({Action::MenuRight});
    EXPECT_EQ(screen.game.screens.statsVariant, kirpich::kStatVariants);
    EXPECT_TRUE(holdsText(screen.map(), kStatsPickerFirstRow, kOptionValueCol, "0"));
    EXPECT_EQ(screen.map()[kStatsPickerFirstRow][kOptionValueCol + 1], kHeart);

    for (int i = 0; i < 10; ++i) screen.step({Action::MenuRight});
    EXPECT_EQ(screen.game.screens.statsVariant, 2 * kirpich::kStatVariants - 1)
        << "heart height 5 is the far end of the axis";
}

// (4) The figures follow the height axis: a normal height reads the normal sets, a heart height the
// heart sets, and `all` both.
TEST(StatsTwoPlayerPages, TheFiguresFollowTheHeightAxis) {
    Screen screen;
    screen.game.stats.twoPlayer[kNoRules][2].play.rounds      = 1001;
    screen.game.stats.twoPlayer[kHeartRule][2].play.rounds = 5001;
    screen.open(StatsBranch::TWO_PLAYER);

    EXPECT_EQ(figureAt(screen.map(), kStatsModeFirstLine), "  6002") << "all folds both";

    screen.game.screens.statsVariant = 2;
    screen.step({});
    EXPECT_EQ(figureAt(screen.map(), kStatsModeFirstLine), "  1001");

    screen.game.screens.statsVariant = static_cast<std::uint8_t>(2 + kirpich::kStatVariants);
    screen.step({});
    EXPECT_EQ(figureAt(screen.map(), kStatsModeFirstLine), "  5001") << "heart height 2";
}

// (4b) The second row is `ghost`: all, off and on in the narrow field, with an arrow only where there is
// somewhere to go and an end stop at each end. Stepping it leaves the height alone.
TEST(StatsTwoPlayerPages, TheGhostRowStepsAllOffOn) {
    Screen screen;
    screen.open(StatsBranch::TWO_PLAYER);
    ASSERT_EQ(kirpich::systems::statsPickerRowCount(StatsBranch::TWO_PLAYER), 2u);
    const std::size_t line = kStatsPickerFirstRow + kirpich::systems::kStatsPickerStride;

    screen.game.screens.statsVariant = 2;
    screen.step({Action::MenuDown});
    ASSERT_EQ(screen.game.screens.statsPickerRow, 1u);
    EXPECT_TRUE(holdsText(screen.map(), line, kStatsLabelCol, "ghost"));
    EXPECT_TRUE(holdsText(screen.map(), line, kOptionValueCol, "all"));
    EXPECT_EQ(screen.oam()[2], kirpich::OamEntry{}) << "nowhere left of all";
    EXPECT_EQ(screen.oam()[3].x, arrowX(kOptionRightArrowCol));

    screen.step({Action::MenuLeft});
    EXPECT_EQ(screen.game.screens.statsGhost, StatGhost::ALL) << "an end stop";

    screen.step({Action::MenuRight});
    EXPECT_EQ(screen.game.screens.statsGhost, StatGhost::OFF);
    EXPECT_TRUE(holdsText(screen.map(), line, kOptionValueCol, "off"));
    EXPECT_EQ(screen.oam()[2].x, arrowX(kOptionLeftArrowCol));

    screen.step({Action::MenuRight});
    EXPECT_EQ(screen.game.screens.statsGhost, StatGhost::ON);
    EXPECT_TRUE(holdsText(screen.map(), line, kOptionValueCol, "on"));
    EXPECT_EQ(screen.map()[line][kOptionValueCol + 2], kSpace) << "a shorter value leaves nothing behind";
    EXPECT_EQ(screen.oam()[3], kirpich::OamEntry{}) << "the far end has no right arrow";

    screen.step({Action::MenuRight});
    EXPECT_EQ(screen.game.screens.statsGhost, StatGhost::ON) << "an end stop";
    EXPECT_EQ(screen.game.screens.statsVariant, 2) << "the ghost row moved the height";
    EXPECT_TRUE(holdsText(screen.map(), kStatsPickerFirstRow, kOptionValueCol, "2"));
}

// (4c) The figures and the shape counts follow the ghost row at the height the other row reads.
TEST(StatsTwoPlayerPages, TheFiguresFollowTheGhostRow) {
    Screen screen;
    screen.game.stats.twoPlayer[kNoRules][2].play.rounds      = 1001;
    screen.game.stats.twoPlayer[kGhostRule][2].play.rounds    = 70;
    screen.game.stats.twoPlayer[kGhostRule][2].play.pieces[0] = 8;
    screen.game.stats.twoPlayer[kGhostRule][4].play.rounds    = 500;
    screen.open(StatsBranch::TWO_PLAYER);
    screen.game.screens.statsVariant = 2;

    const auto shown = [&screen](StatGhost ghost) {
        screen.game.screens.statsGhost = ghost;
        screen.step({});
        return figureAt(screen.map(), kStatsModeFirstLine);
    };
    EXPECT_EQ(shown(StatGhost::ALL), "  1071");
    EXPECT_EQ(shown(StatGhost::OFF), "  1001");
    EXPECT_EQ(shown(StatGhost::ON), "    70");

    EXPECT_EQ(kirpich::systems::statsPieceCounts(screen.game.stats, screen.game.screens,
                                                 StatsBranch::TWO_PLAYER)[0],
              8u);
    screen.game.screens.statsGhost = StatGhost::OFF;
    EXPECT_EQ(kirpich::systems::statsPieceCounts(screen.game.stats, screen.game.screens,
                                                 StatsBranch::TWO_PLAYER)[0],
              0u);
}

// (4d) The heart stays beside the height it belongs to: with a heart height picked, no value of the
// ghost row wears it.
TEST(StatsTwoPlayerPages, TheGhostRowNeverWearsTheHeart) {
    Screen screen;
    screen.game.stats.twoPlayer[kHeartRule][0].play.rounds = 1;
    screen.open(StatsBranch::TWO_PLAYER);
    screen.game.screens.statsVariant = kirpich::kStatVariants;
    const std::size_t line = kStatsPickerFirstRow + kirpich::systems::kStatsPickerStride;

    for (const StatGhost ghost : {StatGhost::ALL, StatGhost::OFF, StatGhost::ON}) {
        screen.game.screens.statsGhost = ghost;
        screen.step({});
        EXPECT_EQ(screen.map()[kStatsPickerFirstRow][kOptionValueCol + 1], kHeart);
        for (std::size_t col = 0; col < 20; ++col) {
            EXPECT_NE(screen.map()[line][col], kHeart) << "column " << col;
        }
    }
}

// (4e) Down walks height, ghost and then the next page's height; up comes back to the page before at its
// ghost row; and up from the first page's height is an end stop. The selection survives the turns.
TEST(StatsTwoPlayerPages, TheWalkTakesBothRowsAndThenThePage) {
    Screen screen;
    screen.open(StatsBranch::TWO_PLAYER);
    const auto& ui = screen.game.screens;

    screen.step({Action::MenuUp});
    EXPECT_EQ(ui.statsPage, 0u);
    EXPECT_EQ(ui.statsPickerRow, 0u);

    screen.step({Action::MenuDown});
    EXPECT_EQ(ui.statsPage, 0u);
    EXPECT_EQ(ui.statsPickerRow, 1u);
    screen.step({Action::MenuRight});
    screen.step({Action::MenuDown});
    EXPECT_EQ(ui.statsPage, 1u);
    EXPECT_EQ(ui.statsPickerRow, 0u);
    EXPECT_EQ(ui.statsGhost, StatGhost::OFF) << "the turn reset the row";

    screen.step({Action::MenuUp});
    EXPECT_EQ(ui.statsPage, 0u);
    EXPECT_EQ(ui.statsPickerRow, 1u);
}

// ── The 2p pages ──────────────────────────────────────────────────────────────────────────────────

// (5) The figures page: rounds, the time played, the longest round, lines and drops - and no score,
// because a two-player round scores nothing.
TEST(StatsTwoPlayerPages, TheFiguresPageHasNoScore) {
    Screen screen;
    screen.game.stats.twoPlayer[kNoRules][0] = twoPlayerSliceAt(1000);
    screen.open(StatsBranch::TWO_PLAYER);
    const auto  play = twoPlayerSliceAt(1000).play;

    EXPECT_TRUE(holdsText(screen.map(), kStatsModeFirstLine + 0, kStatsLabelCol, "rounds"));
    EXPECT_EQ(figureAt(screen.map(), kStatsModeFirstLine + 0), "  1001");
    EXPECT_TRUE(holdsText(screen.map(), kStatsModeFirstLine + 1, kStatsLabelCol, "played"));
    EXPECT_TRUE(holdsValue(screen.map(), kStatsModeFirstLine + 1,
                           kirpich::systems::formatDuration(play.seconds).view()));
    EXPECT_TRUE(holdsText(screen.map(), kStatsModeFirstLine + 2, kStatsLabelCol, "longest"));
    EXPECT_TRUE(holdsValue(screen.map(), kStatsModeFirstLine + 2,
                           kirpich::systems::formatDuration(play.longestRoundSeconds).view()));
    EXPECT_TRUE(holdsText(screen.map(), kStatsModeFirstLine + 3, kStatsLabelCol, "lines"));
    EXPECT_EQ(figureAt(screen.map(), kStatsModeFirstLine + 3), "  1006");
    EXPECT_TRUE(holdsText(screen.map(), kStatsModeFirstLine + 4, kStatsLabelCol, "drops"));
    EXPECT_EQ(figureAt(screen.map(), kStatsModeFirstLine + 4), "  1004");

    for (std::size_t line = kStatsModeFirstLine; line < kirpich::systems::kPageDownArrowRow; ++line) {
        EXPECT_FALSE(holdsText(screen.map(), line, kStatsLabelCol, "score")) << "line " << line;
    }
}

// (6) The pieces page shows the selection's seven counts in the grid under the picker.
TEST(StatsTwoPlayerPages, ThePiecesPageShowsTheSevenCountsUnderThePicker) {
    Screen screen;
    screen.game.stats.twoPlayer[kNoRules][4] = twoPlayerSliceAt(3000);
    screen.open(StatsBranch::TWO_PLAYER);
    screen.game.screens.statsVariant = 4;
    screen.show(6);

    EXPECT_TRUE(kirpich::systems::statsPageIsPieces(StatsBranch::TWO_PLAYER, 6))
        << "pieces is the 2p branch's last page, as it is a game type's";
    const auto counts = kirpich::systems::statsPieceCounts(screen.game.stats, screen.game.screens,
                                                           StatsBranch::TWO_PLAYER);
    for (std::size_t kind = 0; kind < kirpich::kPieceKindCount; ++kind) {
        const auto slot = kirpich::systems::statsPieceSlot(kind);
        EXPECT_EQ(counts[kind], 3011u + kind);
        EXPECT_TRUE(holdsText(screen.map(), kirpich::systems::statsPieceCountLine(slot.row),
                              kirpich::systems::kStatsPieceCols[slot.column] + 2,
                              std::to_string(3011 + kind)))
            << "shape " << kind;
    }
}

// (7) The rounds page: each total followed by its two ways, then the drawn rounds - seven lines.
TEST(StatsTwoPlayerPages, TheRoundsPageSplitsEachTotalByHow) {
    Screen screen;
    screen.game.stats.twoPlayer[kNoRules][0] = twoPlayerSliceAt(100);
    screen.open(StatsBranch::TWO_PLAYER);
    screen.show(1);

    constexpr std::string_view kLabels[] = {"won",     "lines", "top out", "lost",
                                            "top out", "lines", "drawn"};
    constexpr std::string_view kValues[] = {"   130", "   110", "    20", "   170",
                                            "   130", "    40", "     5"};
    for (std::size_t i = 0; i < std::size(kLabels); ++i) {
        EXPECT_TRUE(holdsText(screen.map(), kStatsModeFirstLine + i, kStatsLabelCol, kLabels[i]))
            << "line " << i;
        EXPECT_EQ(figureAt(screen.map(), kStatsModeFirstLine + i), kValues[i]) << kLabels[i];
    }
}

// (8) The matches page, with the link drops drawn whatever the picker reads: a dropped link belongs to
// no start height.
TEST(StatsTwoPlayerPages, TheMatchesPageShowsTheLinkDropsWhateverThePickerReads) {
    Screen screen;
    screen.game.stats.twoPlayer[kNoRules][0] = twoPlayerSliceAt(0);
    screen.game.stats.linkDrops    = 17;
    screen.open(StatsBranch::TWO_PLAYER);
    screen.show(2);

    constexpr std::string_view kLabels[] = {"matches", "won",     "lost",
                                            "abandoned", "longest", "link lost"};
    constexpr std::string_view kValues[] = {"    60", "    31", "    22", "     7", "     9", "    17"};
    for (std::size_t i = 0; i < std::size(kLabels); ++i) {
        EXPECT_TRUE(holdsText(screen.map(), kStatsModeFirstLine + i, kStatsLabelCol, kLabels[i]))
            << "line " << i;
        EXPECT_EQ(figureAt(screen.map(), kStatsModeFirstLine + i), kValues[i]) << kLabels[i];
    }

    // A height nothing was played at: every match figure is 0, and the drops are still 17.
    screen.game.screens.statsVariant = 5;
    screen.step({});
    EXPECT_EQ(figureAt(screen.map(), kStatsModeFirstLine + 0), "     0");
    EXPECT_EQ(figureAt(screen.map(), kStatsModeFirstLine + 5), "    17");
}

// (9) The garbage, attacks and sides pages, each under its own labels.
TEST(StatsTwoPlayerPages, TheGarbageAttacksAndSidesPages) {
    Screen screen;
    screen.game.stats.twoPlayer[kNoRules][1] = twoPlayerSliceAt(1000);
    screen.open(StatsBranch::TWO_PLAYER);

    struct Page {
        std::size_t      page;
        std::string_view first;
        std::string_view firstValue;
        std::string_view second;
        std::string_view secondValue;
    };
    constexpr Page kPages[] = {
        {3, "sent", "  1101", "received", "  1102"},
        {4, "sent", "  1103", "received", "  1104"},
        {5, "mario", "  1105", "luigi", "  1106"},
    };
    for (const Page& p : kPages) {
        screen.show(p.page);
        EXPECT_TRUE(holdsText(screen.map(), kStatsModeFirstLine + 0, kStatsLabelCol, p.first)) << p.page;
        EXPECT_EQ(figureAt(screen.map(), kStatsModeFirstLine + 0), p.firstValue) << p.page;
        EXPECT_TRUE(holdsText(screen.map(), kStatsModeFirstLine + 1, kStatsLabelCol, p.second)) << p.page;
        EXPECT_EQ(figureAt(screen.map(), kStatsModeFirstLine + 1), p.secondValue) << p.page;
    }
}

// ── The All Time picker ───────────────────────────────────────────────────────────────────────────

// (10) The All Time pages carry two picker rows, `players` and `heart`, their values in the wide
// scroller's columns with the arrows at the wide columns, `heart` wearing the heart, and an end stop
// at each end of each row.
TEST(StatsTwoPlayerPages, TheAllTimePickerIsTwoWideRows) {
    Screen screen;
    screen.open(StatsBranch::ALL_TIME);
    const std::size_t heartLine = kStatsPickerFirstRow + kirpich::systems::kStatsPickerStride;

    EXPECT_TRUE(holdsText(screen.map(), kStatsPickerFirstRow, kStatsLabelCol, "players"));
    EXPECT_TRUE(holdsText(screen.map(), kStatsPickerFirstRow, kWideOptionValueCol, "all"));
    EXPECT_TRUE(holdsText(screen.map(), heartLine, kStatsLabelCol, "heart"));
    EXPECT_TRUE(holdsText(screen.map(), heartLine, kWideOptionValueCol, "all"));

    // At `all` there is nowhere to go left: only the right arrow stands.
    EXPECT_EQ(screen.oam()[0], kirpich::OamEntry{});
    EXPECT_EQ(screen.oam()[1].x, arrowX(kOptionRightArrowCol));

    // Left at the end stop moves nothing.
    screen.step({Action::MenuLeft});
    EXPECT_EQ(screen.game.screens.statsFilter.players, StatPlayers::ALL);

    screen.step({Action::MenuRight});
    EXPECT_EQ(screen.game.screens.statsFilter.players, StatPlayers::ONE);
    EXPECT_TRUE(holdsText(screen.map(), kStatsPickerFirstRow, kWideOptionValueCol, "one"));
    EXPECT_EQ(screen.oam()[0].x, arrowX(kWideOptionLeftArrowCol)) << "the left arrow is not at the wide column";
    screen.step({Action::MenuRight});
    EXPECT_EQ(screen.game.screens.statsFilter.players, StatPlayers::TWO);
    EXPECT_TRUE(holdsText(screen.map(), kStatsPickerFirstRow, kWideOptionValueCol, "two"));
    EXPECT_EQ(screen.oam()[1].x, arrowX(kOptionRightArrowCol));
    screen.step({Action::MenuRight});
    EXPECT_EQ(screen.game.screens.statsFilter.players, StatPlayers::TWO_GHOST);
    EXPECT_TRUE(holdsText(screen.map(), kStatsPickerFirstRow, kWideOptionValueCol, "2p ghost"));
    EXPECT_EQ(screen.map()[kStatsPickerFirstRow][kOptionRightArrowCol], kSpace)
        << "the value ends before the right arrow's column";
    EXPECT_EQ(screen.oam()[0].x, arrowX(kWideOptionLeftArrowCol));
    EXPECT_EQ(screen.oam()[1], kirpich::OamEntry{}) << "the far end has no right arrow";
    screen.step({Action::MenuRight});
    EXPECT_EQ(screen.game.screens.statsFilter.players, StatPlayers::TWO_GHOST) << "an end stop";

    // The heart row.
    screen.step({Action::MenuDown});
    ASSERT_EQ(screen.game.screens.statsPickerRow, 1u);
    screen.step({Action::MenuRight});
    EXPECT_EQ(screen.game.screens.statsFilter.heart, StatScope::NORMAL);
    EXPECT_TRUE(holdsText(screen.map(), heartLine, kWideOptionValueCol, "normal"));
    screen.step({Action::MenuRight});
    EXPECT_EQ(screen.game.screens.statsFilter.heart, StatScope::HEART);
    EXPECT_TRUE(holdsText(screen.map(), heartLine, kWideOptionValueCol, "heart"));
    EXPECT_EQ(screen.map()[heartLine][kWideOptionValueCol + 5], kHeart) << "heart wears the heart";
    EXPECT_EQ(screen.oam()[2].x, arrowX(kWideOptionLeftArrowCol));
    screen.step({Action::MenuRight});
    EXPECT_EQ(screen.game.screens.statsFilter.heart, StatScope::HEART) << "an end stop";
    screen.step({Action::MenuLeft});
    screen.step({Action::MenuLeft});
    EXPECT_EQ(screen.game.screens.statsFilter.heart, StatScope::ALL);
}

// (11) The program time and the achievements earned belong to the whole game, so they show while both
// rows read `all` and leave when either moves.
TEST(StatsTwoPlayerPages, ProgramAndAchievedShowOnlyAtAllAndAll) {
    Screen screen;
    screen.game.stats.applicationSeconds = 4000;
    screen.open(StatsBranch::ALL_TIME);

    const auto shown = [&screen](StatFilter filter) {
        screen.game.screens.statsFilter = filter;
        screen.step({});
        return holdsText(screen.map(), kStatsModeFirstLine + 0, kStatsLabelCol, "program") &&
               holdsText(screen.map(), kStatsModeFirstLine + 4, kStatsLabelCol, "achieved");
    };
    EXPECT_TRUE(shown(StatFilter{}));
    EXPECT_FALSE(shown({.players = StatPlayers::ONE}));
    EXPECT_FALSE(shown({.players = StatPlayers::TWO}));
    EXPECT_FALSE(shown({.players = StatPlayers::TWO_GHOST}));
    EXPECT_FALSE(shown({.heart = StatScope::NORMAL}));
    EXPECT_FALSE(shown({.heart = StatScope::HEART}));
}

// ── Two-player on the all-time pages ──────────────────────────────────────────────────────────────

// (12) The rounds page has a 2p line after mode c, and a mode the players row leaves out reads 0
// rather than leaving its line.
TEST(StatsTwoPlayerPages, TheRoundsPageCountsTwoPlayerAsAFourthMode) {
    Screen screen;
    screen.game.stats.typeB[0][0].rounds    = 12;
    screen.game.stats.twoPlayer[kNoRules][0].play.rounds = 34;
    screen.open(StatsBranch::ALL_TIME);
    screen.game.screens.statsPage = 1;

    const auto line = [&screen](std::size_t n) { return figureAt(screen.map(), kStatsModeFirstLine + n); };

    screen.step({});
    EXPECT_TRUE(holdsText(screen.map(), kStatsModeFirstLine + 4, kStatsLabelCol, "2p"));
    EXPECT_EQ(line(0), "    46");
    EXPECT_EQ(line(2), "    12");
    EXPECT_EQ(line(4), "    34");

    screen.game.screens.statsFilter.players = StatPlayers::ONE;
    screen.step({});
    EXPECT_EQ(line(0), "    12");
    EXPECT_EQ(line(2), "    12");
    EXPECT_EQ(line(4), "     0") << "one player reads 0 on the 2p line";

    screen.game.screens.statsFilter.players = StatPlayers::TWO;
    screen.step({});
    EXPECT_EQ(line(0), "    34");
    EXPECT_EQ(line(2), "     0") << "two players reads 0 on a mode's line";
    EXPECT_EQ(line(4), "    34");
}

// (12b) Under `2p ghost` the 2p line is the rounds played with the ghost piece, the total is the same
// number, and every mode's line reads 0.
TEST(StatsTwoPlayerPages, TheRoundsPageUnderTwoGhostCountsTheGhostRounds) {
    Screen screen;
    screen.game.stats.typeA[0].rounds                      = 5;
    screen.game.stats.typeB[0][0].rounds                   = 12;
    screen.game.stats.typeC[0][0].rounds                   = 6;
    screen.game.stats.twoPlayer[kNoRules][0].play.rounds   = 34;
    screen.game.stats.twoPlayer[kGhostRule][1].play.rounds = 78;
    screen.open(StatsBranch::ALL_TIME);
    screen.game.screens.statsPage           = 1;
    screen.game.screens.statsFilter.players = StatPlayers::TWO_GHOST;
    screen.step({});

    const auto line = [&screen](std::size_t n) { return figureAt(screen.map(), kStatsModeFirstLine + n); };
    EXPECT_EQ(line(0), "    78");
    EXPECT_EQ(line(1), "     0");
    EXPECT_EQ(line(2), "     0");
    EXPECT_EQ(line(3), "     0");
    EXPECT_EQ(line(4), "    78");
}

// (13) The favorites page names two-player play `2p` when it is the most played, and the preferred
// level - a one-player answer - reads `none` under two players.
TEST(StatsTwoPlayerPages, TheFavoritesPageNames2pAndHasNoLevelForTwoPlayers) {
    Screen screen;
    screen.game.stats.typeA[3].rounds          = 2;
    screen.game.stats.twoPlayer[kNoRules][1].play.rounds = 9;
    screen.open(StatsBranch::ALL_TIME);
    screen.game.screens.statsPage = 5;
    screen.step({});

    EXPECT_TRUE(holdsValue(screen.map(), kStatsModeFirstLine + 0, "2p"));
    EXPECT_TRUE(holdsValue(screen.map(), kStatsModeFirstLine + 2, "3"));

    screen.game.screens.statsFilter.players = StatPlayers::TWO;
    screen.step({});
    EXPECT_TRUE(holdsValue(screen.map(), kStatsModeFirstLine + 0, "2p"));
    EXPECT_TRUE(holdsValue(screen.map(), kStatsModeFirstLine + 2, "none"));
}

// (14) A longest round played in two-player reads as its start height, `2p-3`, and under the combined
// heart view wears the heart when it was a heart match.
TEST(StatsTwoPlayerPages, ALongestTwoPlayerRoundReadsAsItsHeight) {
    Screen screen;
    screen.game.stats.twoPlayer[kHeartRule][3].play.rounds              = 1;
    screen.game.stats.twoPlayer[kHeartRule][3].play.longestRoundSeconds = 400;
    screen.open(StatsBranch::ALL_TIME);

    // The whole-game view leads with "program", so "at" is the fourth line.
    EXPECT_TRUE(holdsValue(screen.map(), kStatsModeFirstLine + 3, "2p-3"));
    EXPECT_EQ(screen.map()[kStatsModeFirstLine + 3][kStatsValueEndCol + 1], kHeart);

    screen.game.screens.statsFilter.heart = StatScope::HEART;
    screen.step({});
    EXPECT_TRUE(holdsValue(screen.map(), kStatsModeFirstLine + 2, "2p-3"));
    EXPECT_NE(screen.map()[kStatsModeFirstLine + 2][kStatsValueEndCol + 1], kHeart)
        << "a single heart choice draws no per-record marker";
}

}  // namespace
