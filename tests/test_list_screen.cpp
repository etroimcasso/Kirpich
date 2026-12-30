// The list screen — behavioral tests over its logic (src/systems/list_screen.h) and its picture
// (src/render/screens/list/screen.h), with the statistics screen's state standing in for any instance's.
//
// Device-free: the handler is pure logic over the game-state aggregate and the wiring's seams, and the
// picture is read back from the layers the screen function returns. The screen is the port's own, so
// every asserted value comes from the surface's stated contract.

#include <gtest/gtest.h>

#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <string>
#include <string_view>
#include <vector>

#include <kirpich/action.h>
#include <kirpich/game_state.h>

#include "layer_test_support.h"
#include "render/screens/list/screen.h"
#include "retropp/input.h"
#include "state/screen_ui_state.h"
#include "systems/game_context.h"
#include "systems/list_screen.h"
#include "systems/settings_screen.h"
#include "state/platform.h"

namespace {

using kirpich::Action;
using kirpich::GameState;
using kirpich::systems::GameContext;
using kirpich::systems::kListRows;
using kirpich::systems::ListWiring;
using layer_test::anyAt;
using layer_test::contentOf;
using layer_test::keyed;
using layer_test::markedAtlas;
using layer_test::mouseAt;
using layer_test::onLine;
using layer_test::shows;
using layer_test::Sprites;

// The layout the screen draws, pinned here in pixels so a move shows up as a test change rather than silently.
constexpr int kTitleY     = 16;  // the heading row, line 2
constexpr int kFirstRowY  = 40;  // line 5
constexpr int kTextX      = 24;  // column 3
constexpr int kCursorX    = 8;   // column 1
constexpr int kPageArrowX = 80;
constexpr int kPageUpY    = 8;
constexpr int kPageDownY  = 128;

constexpr int rowY(std::size_t offset) { return kFirstRowY + static_cast<int>(offset) * 8; }

retropp::ActionSet actionSet(std::initializer_list<Action> as) {
    retropp::ActionSet s;
    for (const Action a : as) {
        s.set(retropp::actionId(a), true);
    }
    return s;
}

void press(GameContext& game, std::initializer_list<Action> as) {
    game.joypad.pressed = actionSet(as);
    game.joypad.held    = actionSet(as);
}

// A row's words: its own index as two digits, so a row can be read straight off the screen - which is what lets
// the window's CONTENTS be asserted rather than only its bounds, and two digits rather than one so that row 1 and
// row 11 are not the same picture.
std::string twoDigits(std::size_t row) {
    return std::string{static_cast<char>('0' + (row / 10) % 10), static_cast<char>('0' + row % 10)};
}

// An instance whose length the test chooses and whose every row asked for is recorded.
struct Probe {
    std::size_t              rows = 0;
    mutable std::vector<std::size_t> asked;
    std::vector<std::size_t> chosen;
    int                      backs = 0;

    ListWiring wiring() {
        return ListWiring{
            .title   = [] { return std::string_view{"list"}; },
            .count   = [this] { return rows; },
            .rowText = [this](const GameContext&, std::size_t row) {
                asked.push_back(row);
                return twoDigits(row);
            },
            .chose = [this](GameContext&, std::size_t row) { chosen.push_back(row); },
            .back  = [this](GameContext&) { ++backs; },
        };
    }
};

// A context sitting on the list, opened from the title screen.
void open(GameContext& game) {
    game.flow.gameState = GameState::TITLE_SCREEN;
    kirpich::systems::openListScreen(game, GameState::STATS_MENU);
}

// One frame of the screen with the given press, and the mouse nowhere.
void step(GameContext& game, const ListWiring& wiring, std::initializer_list<Action> as) {
    game.audioCues      = kirpich::systems::AudioCues{};
    game.joypad.pointer = kirpich::systems::PointerState{};
    press(game, as);
    kirpich::systems::listScreen(game, wiring);
}

// One frame of the screen with the mouse.
void mouse(GameContext& game, const ListWiring& wiring, kirpich::systems::PointerState pointer) {
    game.audioCues = kirpich::systems::AudioCues{};
    press(game, {});
    game.joypad.pointer = pointer;
    kirpich::systems::listScreen(game, wiring);
}

Sprites drawn(const GameContext& game, const ListWiring& wiring) {
    return contentOf(
        kirpich::render::ListScreen(game.screens, game, wiring, game.screens.cursorVisible, markedAtlas(), 0));
}

// Whether the window's line `offset` shows list row `row`.
bool rowShownAt(const Sprites& sprites, std::size_t offset, std::size_t row) {
    return shows(sprites, twoDigits(row), kTextX, rowY(offset));
}

// The indicators drawn: their names, up first.
std::vector<std::string> indicators(const Sprites& sprites) {
    std::vector<std::string> names;
    for (const char* name : {"list-up", "list-down"}) {
        if (keyed(sprites, name)) names.emplace_back(name);
    }
    return names;
}

// (1) The window shows the rows it should and the selection walks them, with end stops at both ends. A shorter
// list than the window fills only as many lines as it has, and leaves the rest empty.
TEST(ListScreen, SelectionWalksTheRowsAndStopsAtBothEnds) {
    GameContext game;
    Probe       probe;
    probe.rows        = 4;
    const auto wiring = probe.wiring();

    game.screens.listRow = 3;  // a stale selection from an earlier visit
    game.screens.listTop = 2;
    open(game);

    EXPECT_EQ(game.flow.gameState, GameState::STATS_MENU);
    EXPECT_EQ(game.screens.listRow, 0u) << "an instance opens at its first row";
    EXPECT_EQ(game.screens.listTop, 0u);
    EXPECT_EQ(game.flow.timer1, kirpich::systems::kScreenBlinkFrames);

    Sprites sprites = drawn(game, wiring);
    EXPECT_TRUE(shows(sprites, "-", kCursorX, rowY(0)));
    for (std::size_t offset = 0; offset < 4; ++offset) {
        EXPECT_TRUE(rowShownAt(sprites, offset, offset)) << "offset " << offset;
    }
    for (std::size_t offset = 4; offset < kListRows; ++offset) {
        EXPECT_EQ(onLine(sprites, rowY(offset)), 0u) << "offset " << offset;
    }

    // Up at the first row is an end stop: nothing moves and nothing is said.
    step(game, wiring, {Action::MenuUp});
    EXPECT_EQ(game.screens.listRow, 0u);
    EXPECT_EQ(game.audioCues.square, kirpich::SquareSfxId::NONE);

    for (std::uint8_t expected = 1; expected < 4; ++expected) {
        step(game, wiring, {Action::MenuDown});
        EXPECT_EQ(game.screens.listRow, expected);
        EXPECT_EQ(game.audioCues.square, kirpich::SquareSfxId::TINK);
        game.screens.cursorVisible = true;
        sprites                    = drawn(game, wiring);
        EXPECT_TRUE(shows(sprites, "-", kCursorX, rowY(expected)));
        EXPECT_FALSE(anyAt(sprites, kCursorX, rowY(0))) << "only one row carries the cursor";
    }

    // Down at the last row is the other end stop.
    step(game, wiring, {Action::MenuDown});
    EXPECT_EQ(game.screens.listRow, 3u);
    EXPECT_EQ(game.audioCues.square, kirpich::SquareSfxId::NONE);
}

// (2) A list longer than the window scrolls, and the window FOLLOWS the selection rather than jumping: it moves by
// one row when the cursor would step off an edge, and not at all until then. So the rows a player was reading stay
// where they were, and the cursor sits at the window's edge rather than being re-centered.
TEST(ListScreen, TheWindowFollowsTheSelectionOneRowAtATime) {
    GameContext game;
    Probe       probe;
    probe.rows        = kListRows + 5;
    const auto wiring = probe.wiring();
    open(game);

    // Walking down inside the window moves nothing.
    for (std::size_t expected = 1; expected < kListRows; ++expected) {
        step(game, wiring, {Action::MenuDown});
        EXPECT_EQ(game.screens.listRow, expected);
        EXPECT_EQ(game.screens.listTop, 0u) << "the window has not had to move yet";
        EXPECT_TRUE(rowShownAt(drawn(game, wiring), expected, expected));
    }

    // The next step would leave the window, so it scrolls by exactly one row - and the cursor stays on the
    // window's last line.
    for (std::size_t past = 1; past <= 5; ++past) {
        step(game, wiring, {Action::MenuDown});
        EXPECT_EQ(game.screens.listRow, kListRows - 1 + past);
        EXPECT_EQ(game.screens.listTop, past) << "one row per step, not a page";
        game.screens.cursorVisible = true;
        const Sprites sprites      = drawn(game, wiring);
        EXPECT_TRUE(shows(sprites, "-", kCursorX, rowY(kListRows - 1)));
        EXPECT_TRUE(rowShownAt(sprites, 0, past)) << "the window's first row followed";
    }

    // And back up: the window holds until the cursor would leave it the other way, then follows.
    for (std::size_t offset = 1; offset < kListRows; ++offset) {
        step(game, wiring, {Action::MenuUp});
        EXPECT_EQ(game.screens.listTop, 5u) << "still inside the window";
    }
    step(game, wiring, {Action::MenuUp});
    EXPECT_EQ(game.screens.listRow, 4u);
    EXPECT_EQ(game.screens.listTop, 4u);
    game.screens.cursorVisible = true;
    EXPECT_TRUE(shows(drawn(game, wiring), "-", kCursorX, rowY(0))) << "the cursor sits on the window's first line";
}

// (3) The end indicators say where there is more list, and only there.
TEST(ListScreen, IndicatorsAppearOnlyWhereThereIsMoreList) {
    // A list that fits the window draws neither.
    {
        GameContext game;
        Probe       probe;
        probe.rows        = kListRows;
        const auto wiring = probe.wiring();
        open(game);
        EXPECT_TRUE(indicators(drawn(game, wiring)).empty());
    }

    // A longer one: at the top only the down arrow, in the middle both, at the bottom only the up.
    GameContext game;
    Probe       probe;
    probe.rows        = kListRows + 2;
    const auto wiring = probe.wiring();
    open(game);

    EXPECT_EQ(indicators(drawn(game, wiring)), std::vector<std::string>{"list-down"});

    for (std::size_t i = 0; i < kListRows; ++i) step(game, wiring, {Action::MenuDown});
    ASSERT_EQ(game.screens.listTop, 1u);
    EXPECT_EQ(indicators(drawn(game, wiring)), (std::vector<std::string>{"list-up", "list-down"}));

    step(game, wiring, {Action::MenuDown});
    ASSERT_EQ(game.screens.listRow, kListRows + 1);
    EXPECT_EQ(indicators(drawn(game, wiring)), std::vector<std::string>{"list-up"});
}

// (4) The instance gives its own rows' words. The screen asks for exactly the rows in the window, in order, and for
// NO row outside it - which is what makes a sixty-row list cost eleven calls a frame rather than sixty.
TEST(ListScreen, TheScreenAsksForTheVisibleRowsAndNoOthers) {
    GameContext game;
    Probe       probe;
    probe.rows        = kListRows + 3;
    const auto wiring = probe.wiring();
    open(game);

    probe.asked.clear();
    (void)drawn(game, wiring);
    std::vector<std::size_t> expected;
    for (std::size_t offset = 0; offset < kListRows; ++offset) {
        expected.push_back(offset);
    }
    EXPECT_EQ(probe.asked, expected);

    // Scrolled down by three, the window's rows shift and the lines do not.
    for (std::size_t i = 0; i < kListRows + 2; ++i) step(game, wiring, {Action::MenuDown});
    ASSERT_EQ(game.screens.listTop, 3u);
    probe.asked.clear();
    const Sprites sprites = drawn(game, wiring);
    std::vector<std::size_t> shifted;
    for (std::size_t offset = 0; offset < kListRows; ++offset) {
        shifted.push_back(3 + offset);
        EXPECT_TRUE(rowShownAt(sprites, offset, 3 + offset)) << "offset " << offset;
    }
    EXPECT_EQ(probe.asked, shifted);
}

// (5) Acting on a row reports that row's index and nothing else; B goes back rather than choosing.
TEST(ListScreen, ChoosingReportsTheRowAndBackDoesNot) {
    GameContext game;
    Probe       probe;
    probe.rows        = 3;
    const auto wiring = probe.wiring();
    open(game);

    step(game, wiring, {Action::MenuDown});
    step(game, wiring, {Action::Confirm});
    EXPECT_EQ(probe.chosen, std::vector<std::size_t>{1});
    EXPECT_EQ(probe.backs, 0);

    // Start acts the same way, which is what the game's own selection screens do.
    step(game, wiring, {Action::Start});
    EXPECT_EQ(probe.chosen, (std::vector<std::size_t>{1, 1}));

    step(game, wiring, {Action::Back});
    EXPECT_EQ(probe.backs, 1);
    EXPECT_EQ(probe.chosen.size(), 2u) << "going back is not choosing";
    EXPECT_EQ(game.audioCues.square, kirpich::SquareSfxId::CHANGE_SCREEN);
}

// (6) A wiring that names no back seam pops the navigation stack - back to where the opening pushed from - which is
// what every list in the statistics tree wants and what keeps a list from being a dead end by default.
TEST(ListScreen, BackWithoutASeamPopsTheStack) {
    GameContext game;
    Probe       probe;
    probe.rows = 2;

    ListWiring wiring = probe.wiring();
    wiring.back       = {};

    game.flow.gameState = GameState::STATS_PAGE;
    kirpich::systems::openListScreen(game, GameState::STATS_MENU);
    ASSERT_EQ(game.flow.gameState, GameState::STATS_MENU);
    ASSERT_EQ(game.screens.screenStackDepth, 1u) << "the opening recorded where it came from";

    step(game, wiring, {Action::Back});
    EXPECT_EQ(game.flow.gameState, GameState::STATS_PAGE);
    EXPECT_EQ(game.screens.screenStackDepth, 0u);
}

// (7) The title is drawn on the row every screen in this family uses, so a list reads as a sibling of the screens
// the player walked to get here - and nothing is drawn but the title, the rows and the cursor.
TEST(ListScreen, TitleSitsOnTheSharedHeadingRowAndNothingElseIsDrawn) {
    GameContext game;
    Probe       probe;
    probe.rows        = 2;
    const auto wiring = probe.wiring();
    open(game);

    const Sprites sprites = drawn(game, wiring);
    // "list" is four cells, centered in twenty: column 8.
    EXPECT_TRUE(shows(sprites, "list", 64, kTitleY));
    EXPECT_EQ(sprites.size(), 4u + 2u + 2u + 1u + (kirpich::kFingerIsThePointer ? 1u : 0u))
        << "the title, two rows of two digits, the cursor and, where a finger is the pointer, the back arrow";
}

// ── The mouse ─────────────────────────────────────────────────────────────────────────────────────

// (8) Moving onto a row puts the cursor there, shown at once; a click on a row chooses it as A does; a click below
// the list's last row does nothing.
TEST(ListScreen, HoverMovesTheCursorAndAClickChooses) {
    GameContext game;
    Probe       probe;
    probe.rows        = 4;
    const auto wiring = probe.wiring();
    open(game);

    game.screens.cursorVisible = false;
    mouse(game, wiring, mouseAt(60, rowY(2) + 3));
    EXPECT_EQ(game.screens.listRow, 2u);
    EXPECT_TRUE(game.screens.cursorVisible);
    EXPECT_TRUE(probe.chosen.empty()) << "moving is not choosing";

    mouse(game, wiring, mouseAt(20, rowY(3), true));
    EXPECT_EQ(probe.chosen, std::vector<std::size_t>{3});
    EXPECT_EQ(game.screens.listRow, 3u);

    mouse(game, wiring, mouseAt(20, rowY(5), true));  // past the fourth row
    EXPECT_EQ(probe.chosen.size(), 1u);
    EXPECT_EQ(game.screens.listRow, 3u);
}

// (9) A click on a row of a scrolled window chooses that row of the list, not of the window.
TEST(ListScreen, AClickInAScrolledWindowChoosesTheListsRow) {
    GameContext game;
    Probe       probe;
    probe.rows        = kListRows + 4;
    const auto wiring = probe.wiring();
    open(game);
    for (std::size_t i = 0; i < kListRows + 1; ++i) step(game, wiring, {Action::MenuDown});
    ASSERT_EQ(game.screens.listTop, 2u);

    mouse(game, wiring, mouseAt(40, rowY(0), true));
    EXPECT_EQ(probe.chosen, std::vector<std::size_t>{2});
}

// (10) A click on an end indicator that is drawn walks the cursor one row that way, as Up and Down do, and the window
// follows; a click on one that is not drawn does nothing.
TEST(ListScreen, AClickOnAnIndicatorWalksOneRow) {
    GameContext game;
    Probe       probe;
    probe.rows        = kListRows + 2;
    const auto wiring = probe.wiring();
    open(game);

    mouse(game, wiring, mouseAt(kPageArrowX + 2, kPageUpY + 2, true));
    EXPECT_EQ(game.screens.listRow, 0u) << "no list above, no up indicator";
    EXPECT_EQ(game.audioCues.square, kirpich::SquareSfxId::NONE);

    mouse(game, wiring, mouseAt(kPageArrowX + 2, kPageDownY + 2, true));
    EXPECT_EQ(game.screens.listRow, 1u);
    EXPECT_EQ(game.audioCues.square, kirpich::SquareSfxId::TINK);
    EXPECT_TRUE(probe.chosen.empty()) << "an indicator walks; it does not choose";

    mouse(game, wiring, mouseAt(kPageArrowX + 2, kPageUpY + 2, true));
    EXPECT_EQ(game.screens.listRow, 1u) << "the window is at the top, so there is no up indicator to click";

    for (std::size_t i = 0; i < kListRows + 1; ++i) step(game, wiring, {Action::MenuDown});
    ASSERT_EQ(game.screens.listTop, 2u);
    mouse(game, wiring, mouseAt(kPageArrowX + 2, kPageDownY + 2, true));
    EXPECT_EQ(game.screens.listRow, kListRows + 1) << "no list below, no down indicator";

    mouse(game, wiring, mouseAt(kPageArrowX + 2, kPageUpY + 2, true));
    EXPECT_EQ(game.screens.listRow, kListRows);
}

// (11) The right button anywhere and a click on the back arrow go back as B does; the back arrow is drawn only
// while the mouse is over the picture.
TEST(ListScreen, TheMouseGoesBack) {
    for (const auto pointer : {mouseAt(90, 100, false, true), mouseAt(6, 6, true)}) {
        GameContext game;
        Probe       probe;
        probe.rows        = 3;
        const auto wiring = probe.wiring();
        open(game);
        EXPECT_EQ(keyed(drawn(game, wiring), "back-button"), kirpich::kFingerIsThePointer);

        mouse(game, wiring, mouseAt(60, 100));
        EXPECT_TRUE(keyed(drawn(game, wiring), "back-button"));

        mouse(game, wiring, pointer);
        EXPECT_EQ(probe.backs, 1) << "x " << pointer.cursor.x;
        EXPECT_TRUE(probe.chosen.empty());
    }
}

// (12) A visit to the list writes neither the caller's map nor its objects.
TEST(ListScreen, AVisitLeavesTheCallerUntouched) {
    GameContext game;
    Probe       probe;
    probe.rows             = 3;
    const auto wiring      = probe.wiring();
    game.display.map[2][4] = 0x2B;
    game.engine.oam[1]     = kirpich::OamEntry{.y = 0x30, .x = 0x50, .tile = 0x12};
    const auto mapBefore   = game.display.map;
    const auto oamBefore   = game.engine.oam;

    open(game);
    step(game, wiring, {Action::MenuDown});
    mouse(game, wiring, mouseAt(40, rowY(2)));
    step(game, wiring, {Action::Back});
    EXPECT_EQ(game.display.map, mapBefore);
    EXPECT_EQ(game.engine.oam, oamBefore);
}

}  // namespace
