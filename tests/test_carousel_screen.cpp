// The carousel screen — behavioral tests over its logic (src/systems/carousel_screen.h) and its picture
// (src/render/screens/carousel/screen.h), with the fixes instance's state standing in for any instance's.
//
// Device-free: the handler is pure logic over the game-state aggregate and the wiring's seams, and the
// picture is read back from the layers the screen function returns. The screen is the port's own, so every
// asserted value comes from the surface's stated contract.

#include <gtest/gtest.h>

#include <array>
#include <cstdint>
#include <initializer_list>
#include <string_view>

#include <kirpich/action.h>
#include <kirpich/game_state.h>

#include "layer_test_support.h"
#include "render/components/glyphs.h"
#include "render/components/page_arrows.h"
#include "render/screens/carousel/screen.h"
#include "render/screens/settings/layout.h"
#include "render/screens/settings/screen.h"
#include "retropp/input.h"
#include "state/display_state.h"
#include "state/screen_ui_state.h"
#include "systems/carousel_screen.h"
#include "systems/game_context.h"
#include "systems/game_state_dispatcher.h"
#include "systems/settings_screen.h"
#include "state/platform.h"

namespace {

using kirpich::Action;
using kirpich::GameState;
using kirpich::systems::CarouselOption;
using kirpich::systems::CarouselWiring;
using kirpich::systems::GameContext;
using kirpich::systems::SettingsWiring;
using layer_test::anyAt;
using layer_test::arrowAt;
using layer_test::contentOf;
using layer_test::has;
using layer_test::keyed;
using layer_test::markedAtlas;
using layer_test::mouseAt;
using layer_test::onLine;
using layer_test::shows;
using layer_test::Sprites;

// The layout the screen draws, pinned here in pixels so a move shows up as a test change rather than silently.
constexpr int kTitleY      = 16;   // the heading row, line 2
constexpr int kEnableY     = 40;   // the settings screen's first row, line 5
constexpr int kBodyFirstY  = 56;   // line 7
constexpr int kLabelX      = 24;   // column 3
constexpr int kValueX      = 120;  // column 15
constexpr int kLeftArrowX  = 104;  // column 13
constexpr int kRightArrowX = 152;  // column 19
constexpr int kCursorX     = 8;    // column 1
constexpr int kPageArrowX  = 80;   // column 10
constexpr int kPageUpY     = 8;    // line 1, above the title
constexpr int kPageDownY   = 128;  // line 16, below the body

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

// A two-option instance whose flags and change count the tests can watch.
struct Probe {
    bool first  = false;
    bool second = false;
    int  changed = 0;

    static constexpr std::array<std::string_view, 2> kFirstBody{"one line", "two line"};
    static constexpr std::array<std::string_view, 1> kSecondBody{"other prose"};

    std::array<CarouselOption, 2> options{
        CarouselOption{.title = "alpha", .body = kFirstBody, .enabled = &first},
        CarouselOption{.title = "beta", .body = kSecondBody, .enabled = &second},
    };

    CarouselWiring wiring() {
        return CarouselWiring{.options = options, .changed = [this] { ++changed; }};
    }
};

// A context sitting on the carousel, opened the way the settings screen opens it.
void open(GameContext& game) {
    kirpich::systems::openCarouselScreen(game, GameState::FIXES_SCREEN);
}

// What the carousel draws for `game` with `wiring` behind it.
Sprites drawn(const GameContext& game, const CarouselWiring& wiring) {
    return contentOf(kirpich::render::CarouselScreen(game.screens, wiring, game.screens.cursorVisible,
                                                     markedAtlas(), 0));
}

// (1) Opening shows the FIRST option's whole screen at once: its title centered on the heading row, the enable row
// in the settings screen's geometry with the value off and only the right arrow, the body centered from its first
// line, the cursor on the enable row and nowhere else, the down arrow - and nothing anywhere else. It starts at the
// first option even when a previous visit left the index elsewhere, and writes neither the map nor the objects.
TEST(CarouselScreen, OpeningShowsTheFirstOptionsScreen) {
    GameContext game;
    Probe       probe;
    const auto  wiring = probe.wiring();

    game.screens.carouselOption = 1;  // a stale index from an earlier visit
    game.engine.oam[5]          = kirpich::OamEntry{.y = 0x40, .x = 0x40, .tile = 0x21};
    game.display.map[3][3]      = 0x2A;
    const auto oamBefore        = game.engine.oam;
    const auto mapBefore        = game.display.map;
    open(game);

    EXPECT_EQ(game.flow.gameState, GameState::FIXES_SCREEN);
    EXPECT_EQ(game.screens.carouselOption, 0u);
    EXPECT_EQ(game.engine.oam, oamBefore) << "the screen places no objects";
    EXPECT_EQ(game.display.map, mapBefore) << "the screen writes no map";

    const Sprites sprites = drawn(game, wiring);
    const auto    atlas   = markedAtlas();
    // "alpha" is five cells, centered in twenty: column 7. "one line" is eight: column 6.
    const Sprites parts[] = {
        kirpich::render::Glyphs("alpha", 56, kTitleY, 8, atlas, 0),
        kirpich::render::Glyphs("enable", kLabelX, kEnableY, 8, atlas, 0),
        kirpich::render::Glyphs("off", kValueX, kEnableY, 8, atlas, 0),
        kirpich::render::Glyphs("one line", 48, kBodyFirstY, 8, atlas, 0),
        kirpich::render::Glyphs("two line", 48, kBodyFirstY + 8, 8, atlas, 0),
        kirpich::render::Glyphs("-", kCursorX, kEnableY, 8, atlas, 0),
        kirpich::render::PageArrows("carousel", false, true, atlas, 0),
    };
    std::size_t expected = 0;
    for (const Sprites& part : parts) {
        EXPECT_TRUE(has(sprites, part));
        expected += part.size();
    }
    EXPECT_TRUE(arrowAt(sprites, kRightArrowX, kEnableY)) << "on is reachable, so the right arrow is";
    EXPECT_FALSE(arrowAt(sprites, kLeftArrowX, kEnableY)) << "off has no left arrow";
    EXPECT_EQ(sprites.size(), expected + 1 + (kirpich::kFingerIsThePointer ? 1u : 0u))
        << "nothing is drawn but these, the right arrow and, where a finger is the pointer, the back arrow";
}

// (2) Right turns the shown option on and left turns it off - the flag, the sound, the seam, the value and the
// arrows all move together, and a press toward the value already held is an end stop that fires none of them.
TEST(CarouselScreen, LeftAndRightToggleTheShownOption) {
    GameContext game;
    Probe       probe;
    const auto  wiring = probe.wiring();
    open(game);

    const SettingsWiring settings{};
    press(game, {Action::MenuRight});
    kirpich::systems::carouselScreen(game, wiring, settings);
    EXPECT_TRUE(probe.first);
    EXPECT_FALSE(probe.second) << "the option on show is the one that toggles";
    EXPECT_EQ(probe.changed, 1);
    EXPECT_EQ(game.audioCues.square, kirpich::SquareSfxId::TINK);
    {
        const Sprites sprites = drawn(game, wiring);
        EXPECT_TRUE(shows(sprites, "on", kValueX, kEnableY));
        EXPECT_FALSE(anyAt(sprites, kValueX + 16, kEnableY)) << "the value's third cell is empty, or on reads onf";
        EXPECT_TRUE(arrowAt(sprites, kLeftArrowX, kEnableY)) << "off is reachable now";
        EXPECT_FALSE(arrowAt(sprites, kRightArrowX, kEnableY)) << "and on is not";
    }

    // The end stop: already on, right says and does nothing.
    game.audioCues = kirpich::systems::AudioCues{};
    press(game, {Action::MenuRight});
    kirpich::systems::carouselScreen(game, wiring, settings);
    EXPECT_TRUE(probe.first);
    EXPECT_EQ(probe.changed, 1);
    EXPECT_EQ(game.audioCues.square, kirpich::SquareSfxId::NONE);

    game.audioCues = kirpich::systems::AudioCues{};
    press(game, {Action::MenuLeft});
    kirpich::systems::carouselScreen(game, wiring, settings);
    EXPECT_FALSE(probe.first);
    EXPECT_EQ(probe.changed, 2);
    EXPECT_EQ(game.audioCues.square, kirpich::SquareSfxId::TINK);
}

// (3) Down moves to the next option and the WHOLE screen changes - a different option is a different screen, so the
// new title and body stand where the old ones stood and nothing of the old ones is left - and each end of the walk is
// an end stop that moves nothing and says nothing.
TEST(CarouselScreen, UpAndDownWalkTheOptions) {
    GameContext game;
    Probe       probe;
    probe.second       = true;  // so the move must change the value too
    const auto  wiring = probe.wiring();
    open(game);

    const SettingsWiring settings{};

    // The top end stop: up from the first option is a silent no-op.
    press(game, {Action::MenuUp});
    kirpich::systems::carouselScreen(game, wiring, settings);
    EXPECT_EQ(game.screens.carouselOption, 0u);
    EXPECT_EQ(game.audioCues.square, kirpich::SquareSfxId::NONE);

    game.audioCues = kirpich::systems::AudioCues{};
    press(game, {Action::MenuDown});
    kirpich::systems::carouselScreen(game, wiring, settings);
    EXPECT_EQ(game.screens.carouselOption, 1u);
    EXPECT_EQ(game.audioCues.square, kirpich::SquareSfxId::TINK);

    {
        const Sprites sprites = drawn(game, wiring);
        // "beta" is four cells, centered in twenty: column 8 - and nothing stands where "alpha" began.
        EXPECT_TRUE(shows(sprites, "beta", 64, kTitleY));
        EXPECT_FALSE(anyAt(sprites, 56, kTitleY));
        // The second option's body stands where the first one's stood: "other prose", eleven cells, column 4.
        EXPECT_TRUE(shows(sprites, "other prose", 32, kBodyFirstY));
        // ...and its own value: the second flag was seeded on.
        EXPECT_TRUE(shows(sprites, "on", kValueX, kEnableY));
        EXPECT_EQ(onLine(sprites, kBodyFirstY + 8), 0u) << "the first option's second body line is gone";
    }

    // The bottom end stop.
    game.audioCues = kirpich::systems::AudioCues{};
    press(game, {Action::MenuDown});
    kirpich::systems::carouselScreen(game, wiring, settings);
    EXPECT_EQ(game.screens.carouselOption, 1u);
    EXPECT_EQ(game.audioCues.square, kirpich::SquareSfxId::NONE);

    // And back up, with the first option's screen returning whole.
    game.audioCues = kirpich::systems::AudioCues{};
    press(game, {Action::MenuUp});
    kirpich::systems::carouselScreen(game, wiring, settings);
    EXPECT_EQ(game.screens.carouselOption, 0u);
    EXPECT_EQ(game.audioCues.square, kirpich::SquareSfxId::TINK);
    EXPECT_TRUE(shows(drawn(game, wiring), "alpha", 56, kTitleY));
}

// (4) Left and right act on the option ON SHOW: after a move, the toggle reaches the second flag and leaves the
// first alone.
TEST(CarouselScreen, TheToggleFollowsTheWalk) {
    GameContext game;
    Probe       probe;
    const auto  wiring = probe.wiring();
    open(game);

    const SettingsWiring settings{};
    press(game, {Action::MenuDown});
    kirpich::systems::carouselScreen(game, wiring, settings);
    press(game, {Action::MenuRight});
    kirpich::systems::carouselScreen(game, wiring, settings);

    EXPECT_FALSE(probe.first);
    EXPECT_TRUE(probe.second);
    EXPECT_EQ(probe.changed, 1);
}

// (5) The option arrows follow the walk under the range-end law, and they are the game's own selector stood on end
// - up ABOVE the title (outside what the option owns, so it cannot read as the description scrolling) and down below
// the body, in the ramp's object palette. With one option neither is drawn.
TEST(CarouselScreen, OptionArrowsFollowTheRangeEndLaw) {
    const auto atlas    = markedAtlas();
    const auto selector = kirpich::render::resolveSpriteTile(kirpich::kSelectorTile,
                                                             kirpich::TileSheet::COPYRIGHT_TITLE, false, atlas, 0);
    const std::array<CarouselOption, 3> three{};
    const std::array<CarouselOption, 1> one{};

    kirpich::ScreenUiState ui;
    const auto arrowsOf = [&](const CarouselWiring& wiring, std::uint8_t ramp = 0) {
        Sprites arrows;
        for (const retropp::Sprite& s : contentOf(kirpich::render::CarouselScreen(ui, wiring, false, atlas, ramp))) {
            if (s.key.value.starts_with("carousel-")) arrows.push_back(s);
        }
        return arrows;
    };

    // One option: nowhere to go, nothing drawn.
    EXPECT_TRUE(arrowsOf(CarouselWiring{.options = one}).empty());

    // The first of three: only down, below the body.
    {
        const Sprites arrows = arrowsOf(CarouselWiring{.options = three});
        ASSERT_EQ(arrows.size(), 1u);
        EXPECT_EQ(arrows[0].key.value, "carousel-down");
        EXPECT_EQ(arrows[0].tile, selector.cell) << "the game's own selector, not a new shape";
        EXPECT_EQ(arrows[0].rotation, retropp::Rotation::Rot90);
        EXPECT_EQ(arrows[0].y, kPageDownY);
    }

    // The middle: both, with up standing ABOVE the title row.
    ui.carouselOption = 1;
    {
        const Sprites arrows = arrowsOf(CarouselWiring{.options = three});
        ASSERT_EQ(arrows.size(), 2u);
        EXPECT_EQ(arrows[0].key.value, "carousel-up");
        EXPECT_EQ(arrows[0].rotation, retropp::Rotation::Rot270);
        EXPECT_EQ(arrows[0].y, kPageUpY);
        EXPECT_LT(arrows[0].y, kTitleY) << "the up arrow sits above the title, or it reads as the description scrolling";
        EXPECT_EQ(arrows[1].rotation, retropp::Rotation::Rot90);
    }

    // The last: only up.
    ui.carouselOption = 2;
    {
        const Sprites arrows = arrowsOf(CarouselWiring{.options = three});
        ASSERT_EQ(arrows.size(), 1u);
        EXPECT_EQ(arrows[0].rotation, retropp::Rotation::Rot270);
    }

    // Whichever ramp is on, an arrow is colored by that ramp's object palette.
    for (std::uint8_t ramp = 0; ramp < kirpich::render::kShadeRampCount; ++ramp) {
        const Sprites arrows = arrowsOf(CarouselWiring{.options = three}, ramp);
        ASSERT_EQ(arrows.size(), 1u);
        EXPECT_EQ(arrows[0].palette, static_cast<retropp::PaletteId>(70 + ramp)) << "ramp " << +ramp;
    }
}

// (6) B goes back to the settings screen, which is drawn over this one.
TEST(CarouselScreen, BackReturnsToTheSettingsScreen) {
    GameContext game;
    Probe       probe;
    const auto  wiring = probe.wiring();

    // Enter the way a player does, so the settings screen has a caller to return toward.
    kirpich::Settings    settings;
    const SettingsWiring settingsWiring{.settings = &settings};
    game.flow.gameState = GameState::TITLE_SCREEN;
    kirpich::systems::openSettings(game);
    open(game);

    press(game, {Action::Back});
    kirpich::systems::carouselScreen(game, wiring, settingsWiring);

    EXPECT_EQ(game.flow.gameState, GameState::SETTINGS);
    EXPECT_TRUE(kirpich::render::settingsScreenShown(game.flow.gameState));

    // The settings screen's heading, "settings 1", is what is drawn: the page the cursor is on.
    namespace layout = kirpich::render::settings_screen;
    const kirpich::render::TileAtlas atlas;
    const auto layers  = kirpich::render::SettingsScreen(game.screens, settings, false, false, true, atlas, 0);
    const auto heading = kirpich::render::Glyphs("settings 1", layout::titleX(0), layout::kTitleY,
                                                 layout::kPitch, atlas, 0);
    EXPECT_TRUE(has(contentOf(layers), heading));
}

// (7) Each screen-opening row on the settings screen's second page opens its own screen at once - by the right arrow
// it carries, and by Confirm and Start - and each lands on its own: the ghost row on the ghost screen, the fixes row
// on the fixes screen, and the new-modes row on the mode screen it has always opened.
TEST(CarouselScreen, TheOpeningRowsEachOpenTheirOwnScreen) {
    kirpich::Settings    settings;
    const SettingsWiring settingsWiring{.settings = &settings};

    struct Opener {
        kirpich::SettingsRow row;
        GameState            state;
    };
    for (const Opener opener : {Opener{kirpich::SettingsRow::GHOST_PIECE, GameState::GHOST_SCREEN},
                                Opener{kirpich::SettingsRow::FIXES, GameState::FIXES_SCREEN},
                                Opener{kirpich::SettingsRow::NEW_MODES, GameState::MODE_SCREEN}}) {
        for (const Action action : {Action::MenuRight, Action::Confirm, Action::Start}) {
            GameContext game;
            game.flow.gameState = GameState::TITLE_SCREEN;
            kirpich::systems::openSettings(game);

            game.screens.settingsRow   = opener.row;
            game.screens.cursorVisible = false;
            game.flow.timer1           = 3;  // mid-blink, so the opening has to arm it
            press(game, {action});
            kirpich::systems::settingsScreen(game, settingsWiring);

            EXPECT_EQ(game.flow.gameState, opener.state)
                << "row " << static_cast<int>(opener.row) << " action " << static_cast<int>(action);
            EXPECT_EQ(game.audioCues.square, kirpich::SquareSfxId::CHANGE_SCREEN);
            EXPECT_TRUE(game.screens.cursorVisible) << "the cursor is shown as the screen opens";
            EXPECT_EQ(game.flow.timer1, kirpich::systems::kScreenBlinkFrames) << "with the blink armed";
        }
    }
}

// ── The mouse ─────────────────────────────────────────────────────────────────────────────────────

// (8) The back arrow is drawn only while the mouse is over the picture: not on opening with a mouse that has never
// moved, from the first move over the picture, and not once it has left.
TEST(CarouselScreen, TheBackArrowIsDrawnOnlyWhileTheMouseIsHere) {
    GameContext game;
    Probe       probe;
    const auto  wiring = probe.wiring();
    open(game);
    EXPECT_EQ(keyed(drawn(game, wiring), "back-button"), kirpich::kFingerIsThePointer);

    press(game, {});
    game.joypad.pointer = mouseAt(60, 100);
    kirpich::systems::carouselScreen(game, wiring, SettingsWiring{});
    EXPECT_TRUE(keyed(drawn(game, wiring), "back-button"));

    game.joypad.pointer = kirpich::systems::PointerState{};
    kirpich::systems::carouselScreen(game, wiring, SettingsWiring{});
    EXPECT_EQ(keyed(drawn(game, wiring), "back-button"), kirpich::kFingerIsThePointer);
}

// (9) The right button anywhere over the picture, and a click on the back arrow, return to the settings screen as B
// does.
TEST(CarouselScreen, TheRightButtonAndTheBackArrowReturn) {
    for (const auto mouse : {mouseAt(90, 100, false, true), mouseAt(6, 6, true)}) {
        GameContext game;
        Probe       probe;
        const auto  wiring = probe.wiring();
        kirpich::Settings    settings;
        const SettingsWiring settingsWiring{.settings = &settings};
        game.flow.gameState = GameState::TITLE_SCREEN;
        kirpich::systems::openSettings(game);
        open(game);

        press(game, {});
        game.joypad.pointer = mouse;
        kirpich::systems::carouselScreen(game, wiring, settingsWiring);
        EXPECT_EQ(game.flow.gameState, GameState::SETTINGS) << "x " << mouse.cursor.x;
        EXPECT_FALSE(probe.first) << "the click did not reach the option";
    }
}

// (10) A click on a page arrow that is drawn moves to the option that way, as Up and Down do; a click on one that is
// not drawn does nothing and says nothing.
TEST(CarouselScreen, AClickOnAnOptionArrowMoves) {
    GameContext game;
    Probe       probe;
    const auto  wiring = probe.wiring();
    open(game);
    const SettingsWiring settings{};
    press(game, {});

    game.joypad.pointer = mouseAt(kPageArrowX + 3, kPageUpY + 3, true);
    kirpich::systems::carouselScreen(game, wiring, settings);
    EXPECT_EQ(game.screens.carouselOption, 0u) << "no option above the first, and no up arrow";
    EXPECT_EQ(game.audioCues.square, kirpich::SquareSfxId::NONE);

    game.joypad.pointer = mouseAt(kPageArrowX + 3, kPageDownY + 3, true);
    kirpich::systems::carouselScreen(game, wiring, settings);
    EXPECT_EQ(game.screens.carouselOption, 1u);
    EXPECT_EQ(game.audioCues.square, kirpich::SquareSfxId::TINK);

    game.audioCues      = kirpich::systems::AudioCues{};
    game.joypad.pointer = mouseAt(kPageArrowX + 3, kPageDownY + 3, true);
    kirpich::systems::carouselScreen(game, wiring, settings);
    EXPECT_EQ(game.screens.carouselOption, 1u) << "the down arrow is not drawn on the last option";
    EXPECT_EQ(game.audioCues.square, kirpich::SquareSfxId::NONE);

    game.joypad.pointer = mouseAt(kPageArrowX, kPageUpY, true);
    kirpich::systems::carouselScreen(game, wiring, settings);
    EXPECT_EQ(game.screens.carouselOption, 0u);
    EXPECT_FALSE(probe.first) << "an arrow moves; it does not toggle";
}

// (11) Moving onto the enable row shows the cursor at once; a click on its words turns the option to its other
// value and fires the seam once; a click on an arrow's column steps that way, doing nothing at the end it names;
// the band reaches the line above the row; a click off the band does nothing.
TEST(CarouselScreen, AClickOnTheEnableRowTogglesIt) {
    GameContext game;
    Probe       probe;
    const auto  wiring = probe.wiring();
    open(game);
    const SettingsWiring settings{};
    press(game, {});

    game.screens.cursorVisible = false;
    game.joypad.pointer        = mouseAt(kLabelX, kEnableY + 10);
    kirpich::systems::carouselScreen(game, wiring, settings);
    EXPECT_TRUE(game.screens.cursorVisible) << "moving onto the row shows the cursor";
    EXPECT_FALSE(probe.first) << "moving is not clicking";

    game.joypad.pointer = mouseAt(kLabelX, kEnableY, true);
    kirpich::systems::carouselScreen(game, wiring, settings);
    EXPECT_TRUE(probe.first);
    EXPECT_EQ(probe.changed, 1);
    EXPECT_EQ(game.audioCues.square, kirpich::SquareSfxId::TINK);

    game.joypad.pointer = mouseAt(kRightArrowX + 4, kEnableY, true);  // on already: the right arrow's end stop
    kirpich::systems::carouselScreen(game, wiring, settings);
    EXPECT_TRUE(probe.first) << "an arrow steps; it does not wrap";
    EXPECT_EQ(probe.changed, 1);

    game.joypad.pointer = mouseAt(kLeftArrowX + 4, kEnableY - 8, true);  // the band's top line, at the left arrow
    kirpich::systems::carouselScreen(game, wiring, settings);
    EXPECT_FALSE(probe.first) << "the left arrow steps to off";
    EXPECT_EQ(probe.changed, 2);

    game.joypad.pointer = mouseAt(kLabelX, kBodyFirstY, true);  // the body, below the band
    kirpich::systems::carouselScreen(game, wiring, settings);
    EXPECT_FALSE(probe.first);
    EXPECT_EQ(probe.changed, 2);
}

// (12) A visit to a carousel through the real handlers leaves the caller's map and objects exactly as they were -
// the title screen's and a paused round's: the carousel writes into neither while it is up.
TEST(CarouselScreen, AVisitLeavesTheCallerUntouched) {
    for (const GameState caller : {GameState::TITLE_SCREEN, GameState::NORMAL_GAMEPLAY}) {
        kirpich::Settings                   settings;
        const SettingsWiring                settingsWiring{.settings = &settings};
        kirpich::systems::GameStateDispatcher dispatcher;
        kirpich::systems::installSettingsHandlers(dispatcher, settingsWiring);
        Probe probe;
        kirpich::systems::installCarouselHandlers(dispatcher, GameState::GHOST_SCREEN, probe.wiring(),
                                                  settingsWiring);

        GameContext game;
        game.flow.gameState    = caller;
        game.display.map[4][7] = 0x2B;
        game.engine.oam[2]     = kirpich::OamEntry{.y = 0x30, .x = 0x50, .tile = 0x12};
        const auto mapBefore   = game.display.displayedMap();
        const auto oamBefore   = game.engine.oam;

        kirpich::systems::openSettings(game);
        game.screens.settingsRow = kirpich::SettingsRow::GHOST_PIECE;
        dispatcher.tick(game, retropp::ActionSet{});
        dispatcher.tick(game, actionSet({Action::Confirm}));
        ASSERT_EQ(game.flow.gameState, GameState::GHOST_SCREEN);
        dispatcher.tick(game, retropp::ActionSet{});
        dispatcher.tick(game, actionSet({Action::MenuRight}));
        EXPECT_EQ(game.display.displayedMap(), mapBefore) << "nothing painted the caller's map";
        dispatcher.tick(game, retropp::ActionSet{});
        dispatcher.tick(game, actionSet({Action::Back}));
        ASSERT_EQ(game.flow.gameState, GameState::SETTINGS);
        kirpich::systems::closeSettings(game);

        EXPECT_EQ(game.flow.gameState, caller);
        EXPECT_EQ(game.display.displayedMap(), mapBefore);
        EXPECT_EQ(game.engine.oam, oamBefore);
        EXPECT_TRUE(probe.first) << "the visit did what it was for";
    }
}

}  // namespace
