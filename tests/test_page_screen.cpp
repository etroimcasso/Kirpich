// The paged screen — behavioral tests over its logic (src/systems/page_screen.h) and its frame
// (src/render/screens/page/page_frame.h), with the statistics pages' state standing in for any instance's.
//
// Device-free: the handler is pure logic over the game-state aggregate and the wiring's seams, and the
// picture is read back from the sprites the frame returns, with a synthetic page under it. The screen is
// the port's own, so every asserted value comes from the surface's stated contract.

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
#include "render/components/glyphs.h"
#include "render/screens/page/page_frame.h"
#include "retropp/input.h"
#include "systems/game_context.h"
#include "systems/page_screen.h"
#include "systems/settings_screen.h"
#include "state/platform.h"

namespace {

using kirpich::Action;
using kirpich::GameState;
using kirpich::systems::GameContext;
using kirpich::systems::PageWiring;
using layer_test::anyAt;
using layer_test::keyed;
using layer_test::markedAtlas;
using layer_test::mouseAt;
using layer_test::shows;
using layer_test::Sprites;

// The layout the frame draws, pinned here in pixels so a move shows up as a test change rather than silently.
constexpr int kTitleY     = 16;  // the heading row, line 2
constexpr int kMarkerX    = 24;  // where the synthetic page draws its mark
constexpr int kMarkerY    = 40;  // page n at line 5 + n
constexpr int kPageArrowX = 80;
constexpr int kPageUpY    = 8;
constexpr int kPageDownY  = 128;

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

// An instance whose length the test chooses and whose every call is recorded.
struct Probe {
    std::size_t              pages = 0;
    int                      backs = 0;

    // The vertical steps the page was offered, and whether it says it took them.
    std::vector<int> walked;
    bool             consumeWalk = false;

    // The horizontal steps, which the screen has no meaning of its own for.
    std::vector<int> adjusted;

    // The frames the page's own mouse was offered, and whether it says it took the click.
    int  pointed      = 0;
    bool consumePoint = false;

    // Each page's own name, held so a string_view handed back stays valid.
    std::vector<std::string> names;

    explicit Probe(std::size_t count) : pages(count) {
        for (std::size_t page = 0; page < count; ++page) {
            names.push_back("p" + std::to_string(page));
        }
    }

    PageWiring wiring() {
        return PageWiring{
            .count = [this](const GameContext&) { return pages; },
            .title = [this](const GameContext&, std::size_t page) { return std::string_view{names[page]}; },
            .back  = [this](GameContext&) { ++backs; },
            .walk =
                [this](GameContext&, std::size_t, int delta) {
                    walked.push_back(delta);
                    return consumeWalk;
                },
            .adjust = [this](GameContext&, std::size_t, int delta) { adjusted.push_back(delta); },
            .point =
                [this](GameContext&) {
                    ++pointed;
                    return consumePoint;
                },
        };
    }
};

// What an instance with this probe draws: the frame, and a page that marks itself with an `x` on a line of its own
// - page n on line 5 + n - so a turn can be read off the picture.
Sprites drawn(const GameContext& game, const Probe& probe) {
    const std::size_t page = game.screens.statsPage;
    Sprites out = kirpich::render::PageFrame("p", probe.names[page], page, probe.pages, game.screens.pageMouseHere,
                                             markedAtlas(), 0);
    const Sprites mark =
        kirpich::render::Glyphs("x", kMarkerX, kMarkerY + 8 * static_cast<int>(page), 8, markedAtlas(), 0);
    out.insert(out.end(), mark.begin(), mark.end());
    return out;
}

void open(GameContext& game) {
    game.flow.gameState = GameState::STATS_MENU;
    kirpich::systems::openPageScreen(game, GameState::STATS_PAGE);
}

void step(GameContext& game, const PageWiring& wiring, std::initializer_list<Action> as) {
    game.audioCues      = kirpich::systems::AudioCues{};
    game.joypad.pointer = kirpich::systems::PointerState{};
    press(game, as);
    kirpich::systems::pageScreen(game, wiring);
}

void mouse(GameContext& game, const PageWiring& wiring, kirpich::systems::PointerState pointer) {
    game.audioCues = kirpich::systems::AudioCues{};
    press(game, {});
    game.joypad.pointer = pointer;
    kirpich::systems::pageScreen(game, wiring);
}

// (1) The instance opens on its first page whatever the last one was left showing, with the blink armed, entered
// through the navigation stack.
TEST(PageScreen, OpeningShowsTheFirstPage) {
    GameContext game;
    Probe       probe{4};

    game.screens.statsPage = 3;  // a stale page from an earlier visit
    game.flow.timer1       = 2;
    open(game);

    EXPECT_EQ(game.flow.gameState, GameState::STATS_PAGE);
    EXPECT_EQ(game.screens.statsPage, 0u) << "an instance opens on its first page";
    EXPECT_EQ(game.flow.timer1, kirpich::systems::kScreenBlinkFrames);
    EXPECT_EQ(game.screens.screenStackDepth, 1u);
    EXPECT_TRUE(shows(drawn(game, probe), "x", kMarkerX, kMarkerY));
}

// (2) Up and down turn pages, with an end stop at each end that moves nothing and says nothing.
TEST(PageScreen, PagesTurnBothWaysAndStopAtBothEnds) {
    GameContext game;
    Probe       probe{3};
    const auto  wiring = probe.wiring();
    open(game);

    // Up on the first page is an end stop.
    step(game, wiring, {Action::MenuUp});
    EXPECT_EQ(game.screens.statsPage, 0u);
    EXPECT_EQ(game.audioCues.square, kirpich::SquareSfxId::NONE);

    for (std::uint8_t expected = 1; expected < 3; ++expected) {
        step(game, wiring, {Action::MenuDown});
        EXPECT_EQ(game.screens.statsPage, expected);
        EXPECT_EQ(game.audioCues.square, kirpich::SquareSfxId::TINK);
    }

    // Down on the last page is the other end stop.
    step(game, wiring, {Action::MenuDown});
    EXPECT_EQ(game.screens.statsPage, 2u);
    EXPECT_EQ(game.audioCues.square, kirpich::SquareSfxId::NONE);

    step(game, wiring, {Action::MenuUp});
    EXPECT_EQ(game.screens.statsPage, 1u);
}

// (3) A turn changes the whole screen rather than adding to it: the page just left is gone, because a different
// page is a different screen.
TEST(PageScreen, ATurnChangesTheWholeScreen) {
    GameContext game;
    Probe       probe{2};
    const auto  wiring = probe.wiring();
    open(game);
    ASSERT_TRUE(shows(drawn(game, probe), "x", kMarkerX, kMarkerY));

    step(game, wiring, {Action::MenuDown});
    const Sprites sprites = drawn(game, probe);
    EXPECT_FALSE(anyAt(sprites, kMarkerX, kMarkerY)) << "the page just left is still on the screen";
    EXPECT_TRUE(shows(sprites, "x", kMarkerX, kMarkerY + 8));
}

// (4) The heading is the page's own name, centered on the row every screen in this family uses; the frame draws
// nothing but the heading and the arrows that have somewhere to go - no cursor, no body.
TEST(PageScreen, TheHeadingNamesTheCurrentPageAndTheFrameDrawsNothingElse) {
    GameContext game;
    Probe       probe{3};
    const auto  wiring = probe.wiring();
    open(game);

    // "p0" is two cells, centered in twenty: column 9.
    const Sprites frame = kirpich::render::PageFrame("p", "p0", 0, 3, false, markedAtlas(), 0);
    EXPECT_TRUE(shows(frame, "p0", 72, kTitleY));
    EXPECT_TRUE(keyed(frame, "p-down"));
    EXPECT_FALSE(keyed(frame, "p-up"));
    EXPECT_EQ(frame.size(), 2u + 1u) << "the heading's two glyphs and the down arrow";

    // And the heading follows the page rather than naming the branch.
    step(game, wiring, {Action::MenuDown});
    EXPECT_TRUE(shows(drawn(game, probe), "p1", 72, kTitleY));
}

// (5) A count that has shortened brings the page back inside it before anything else happens in the frame.
TEST(PageScreen, ThePageIsBroughtInsideAShorterCount) {
    GameContext game;
    Probe       probe{4};
    const auto  wiring = probe.wiring();
    open(game);
    for (int i = 0; i < 3; ++i) step(game, wiring, {Action::MenuDown});
    ASSERT_EQ(game.screens.statsPage, 3u);

    probe.pages = 2;
    step(game, wiring, {});
    EXPECT_EQ(game.screens.statsPage, 1u);
}

// (6) B goes back through the seam when there is one, and pops the navigation stack when there is not - which is
// what every branch of the statistics tree wants and what keeps a page from being a dead end by default.
TEST(PageScreen, BackUsesTheSeamOrPopsTheStack) {
    {
        GameContext game;
        Probe       probe{2};
        const auto  wiring = probe.wiring();
        open(game);

        step(game, wiring, {Action::Back});
        EXPECT_EQ(probe.backs, 1);
        EXPECT_EQ(game.audioCues.square, kirpich::SquareSfxId::CHANGE_SCREEN);
    }

    GameContext game;
    Probe       probe{2};
    PageWiring  wiring = probe.wiring();
    wiring.back        = {};
    open(game);

    step(game, wiring, {Action::Back});
    EXPECT_EQ(game.flow.gameState, GameState::STATS_MENU);
    EXPECT_EQ(game.screens.screenStackDepth, 0u);
    EXPECT_EQ(probe.backs, 0);
}

// (7) A page that owns rows takes the vertical step first, and only a step it did not take turns the page. Left
// and right reach the page too, and the screen has no meaning of its own for them.
TEST(PageScreen, ThePageIsOfferedTheStepBeforeThePageTurns) {
    GameContext game;
    Probe       probe{3};
    probe.consumeWalk = true;
    const auto wiring = probe.wiring();
    open(game);

    step(game, wiring, {Action::MenuDown});
    EXPECT_EQ(probe.walked, std::vector<int>{+1});
    EXPECT_EQ(game.screens.statsPage, 0u) << "a step the page took must not also turn the page";

    step(game, wiring, {Action::MenuUp});
    EXPECT_EQ(probe.walked, (std::vector<int>{+1, -1}));
    EXPECT_EQ(game.screens.statsPage, 0u);

    // A page that declines the step lets it through.
    probe.consumeWalk = false;
    step(game, wiring, {Action::MenuDown});
    EXPECT_EQ(game.screens.statsPage, 1u);

    step(game, wiring, {Action::MenuLeft});
    step(game, wiring, {Action::MenuRight});
    EXPECT_EQ(probe.adjusted, (std::vector<int>{-1, +1}));
    EXPECT_EQ(game.screens.statsPage, 1u) << "left and right are the page's, not the screen's";
}

// ── The mouse ─────────────────────────────────────────────────────────────────────────────────────

// (8) A click on a page arrow that is drawn turns the page as the pad's turn does - without offering the step to
// the page's own walk, so a page's rows are left where they are - and a click on one that is not drawn does nothing.
TEST(PageScreen, AClickOnAPageArrowTurnsThePage) {
    GameContext game;
    Probe       probe{2};
    probe.consumeWalk = true;  // a walk that would take every step
    const auto wiring = probe.wiring();
    open(game);

    mouse(game, wiring, mouseAt(kPageArrowX + 4, kPageUpY + 4, true));
    EXPECT_EQ(game.screens.statsPage, 0u) << "no page before the first, no up arrow";
    EXPECT_EQ(game.audioCues.square, kirpich::SquareSfxId::NONE);

    mouse(game, wiring, mouseAt(kPageArrowX + 4, kPageDownY + 4, true));
    EXPECT_EQ(game.screens.statsPage, 1u);
    EXPECT_EQ(game.audioCues.square, kirpich::SquareSfxId::TINK);
    EXPECT_TRUE(probe.walked.empty()) << "the arrow is the screen's turn, not the page's walk";

    mouse(game, wiring, mouseAt(kPageArrowX + 4, kPageDownY + 4, true));
    EXPECT_EQ(game.screens.statsPage, 1u) << "no page after the last, no down arrow";

    mouse(game, wiring, mouseAt(kPageArrowX, kPageUpY, true));
    EXPECT_EQ(game.screens.statsPage, 0u);
    EXPECT_EQ(probe.pointed, 0) << "a click an arrow took is not offered to the page";
}

// (9) The page's own mouse is offered every frame the arrows and the way back did not take, and when it takes the
// frame's click the buttons are not read.
TEST(PageScreen, ThePagesOwnMouseIsOfferedAfterTheArrows) {
    GameContext game;
    Probe       probe{3};
    const auto  wiring = probe.wiring();
    open(game);

    mouse(game, wiring, mouseAt(40, 60));
    EXPECT_EQ(probe.pointed, 1);

    probe.consumePoint  = true;
    game.joypad.pointer = mouseAt(40, 60, true);
    press(game, {Action::MenuDown});
    kirpich::systems::pageScreen(game, wiring);
    EXPECT_EQ(probe.pointed, 2);
    EXPECT_EQ(game.screens.statsPage, 0u) << "the page took the frame, so Down was not read";
}

// (10) The right button anywhere and a click on the back arrow go back as B does; the back arrow is drawn only
// while the mouse is over the picture.
TEST(PageScreen, TheMouseGoesBack) {
    for (const auto pointer : {mouseAt(90, 100, false, true), mouseAt(6, 6, true)}) {
        GameContext game;
        Probe       probe{2};
        const auto  wiring = probe.wiring();
        open(game);
        EXPECT_EQ(keyed(drawn(game, probe), "back-button"), kirpich::kFingerIsThePointer);

        mouse(game, wiring, mouseAt(60, 100));
        EXPECT_TRUE(keyed(drawn(game, probe), "back-button"));

        mouse(game, wiring, pointer);
        EXPECT_EQ(probe.backs, 1) << "x " << pointer.cursor.x;
    }
}

}  // namespace
