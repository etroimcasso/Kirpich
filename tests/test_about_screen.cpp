// The About page - behavioral tests over its logic (src/render/screens/about/about.h) and its picture
// (src/render/screens/about/screen.h): how it opens from the settings screen, how it is left, and what it draws.
//
// Device-free: the settings wiring is a plain value, and the atlas is the marked one the layer tests share.

#include <gtest/gtest.h>

#include <initializer_list>
#include <string>

#include <kirpich/action.h>
#include <kirpich/game_state.h>

#include "data/sfx.h"
#include "layer_test_support.h"
#include "render/components/page_arrows.h"  // kPageArrowX, kPageUpArrowY, kPageDownArrowY
#include "render/screens/about/about.h"
#include "render/screens/about/screen.h"
#include "retropp/input.h"
#include "state/screen_ui_state.h"
#include "state/settings.h"
#include "systems/game_context.h"
#include "systems/settings_screen.h"

namespace {

using kirpich::Action;
using kirpich::GameState;
using kirpich::SettingsRow;
using kirpich::systems::GameContext;
using kirpich::systems::PointerState;
using kirpich::systems::SettingsWiring;
using layer_test::contentOf;
using layer_test::keyed;
using layer_test::markedAtlas;
using layer_test::shows;

void press(GameContext& game, std::initializer_list<Action> as) {
    retropp::ActionSet s;
    for (const Action a : as) s.set(retropp::actionId(a), true);
    game.joypad.pressed = s;
    game.joypad.held    = s;
    game.audioCues      = kirpich::systems::AudioCues{};
}

// The settings screen on its first page, the cursor on `display`.
struct Open {
    kirpich::Settings settings{};
    SettingsWiring    wiring{.settings = &settings};
    GameContext       game;

    Open() {
        game.flow.gameState = GameState::TITLE_SCREEN;
        kirpich::systems::openSettings(game);
    }
};

}  // namespace

// Up on the settings screen's first row opens the About page, with the screen-change cue, and the cursor stays on
// the row it was opened from.
TEST(AboutScreen, UpOnTheFirstRowOpensIt) {
    Open o;
    press(o.game, {Action::MenuUp});
    kirpich::systems::settingsScreen(o.game, o.wiring);
    EXPECT_EQ(o.game.flow.gameState, GameState::ABOUT_SCREEN);
    EXPECT_EQ(o.game.screens.settingsRow, SettingsRow::DISPLAY);
    EXPECT_EQ(o.game.audioCues.square, kirpich::SquareSfxId::CHANGE_SCREEN);
}

// Down, B, the right button and a click on the down arrow each return to the settings screen on its first page, the cursor on `display`, with the screen-change cue.
TEST(AboutScreen, EveryWayBackReturnsToTheFirstRow) {
    using kirpich::render::kPageArrowX;
    using kirpich::render::kPageDownArrowY;
    const auto back = [](auto act) {
        Open o;
        kirpich::systems::openAboutScreen(o.game);
        press(o.game, {});
        act(o.game);
        kirpich::systems::aboutScreen(o.game, o.wiring);
        EXPECT_EQ(o.game.flow.gameState, GameState::SETTINGS);
        EXPECT_EQ(o.game.screens.settingsRow, SettingsRow::DISPLAY);
        EXPECT_EQ(o.game.audioCues.square, kirpich::SquareSfxId::CHANGE_SCREEN);
    };
    back([](GameContext& g) { press(g, {Action::MenuDown}); });
    back([](GameContext& g) { press(g, {Action::Back}); });
    back([](GameContext& g) { g.joypad.pointer = {.cursor = {80, 80}, .onScreen = true, .rightClicked = true}; });
    back([](GameContext& g) {
        g.joypad.pointer = {.cursor = {kPageArrowX + 3, kPageDownArrowY + 3}, .onScreen = true, .clicked = true};
    });
}

// Nothing else on the page takes a press or a click: Up, A, Start, Left, Right, a click on the text and a click in
// the top-left corner, where other screens draw a back arrow, stay put.
TEST(AboutScreen, NothingElseActs) {
    for (const Action a : {Action::MenuUp, Action::Confirm, Action::Start, Action::MenuLeft, Action::MenuRight}) {
        Open o;
        kirpich::systems::openAboutScreen(o.game);
        press(o.game, {a});
        kirpich::systems::aboutScreen(o.game, o.wiring);
        EXPECT_EQ(o.game.flow.gameState, GameState::ABOUT_SCREEN);
        EXPECT_EQ(o.game.audioCues.square, kirpich::SquareSfxId::NONE);
    }
    for (const kirpich::systems::PointerState click :
         {PointerState{.cursor = {80, 44}, .onScreen = true, .clicked = true},
          PointerState{.cursor = {6, 6}, .onScreen = true, .moved = true, .clicked = true}}) {
        Open o;
        kirpich::systems::openAboutScreen(o.game);
        press(o.game, {});
        o.game.joypad.pointer = click;
        kirpich::systems::aboutScreen(o.game, o.wiring);
        EXPECT_EQ(o.game.flow.gameState, GameState::ABOUT_SCREEN);
    }
}

// The page: `about` on the heading row, the lines centered one to a row from line 5 with the version handed in,
// the down arrow, and no up arrow and no back arrow.
TEST(AboutScreen, DrawsTheHeadingTheLinesAndTheDownArrow) {
    const auto atlas   = markedAtlas();
    const auto sprites = contentOf(kirpich::render::AboutScreen("1.0.0", atlas, 0));

    EXPECT_TRUE(shows(sprites, "about", 56, 16));
    EXPECT_TRUE(shows(sprites, "kirpich", 48, 40));
    EXPECT_TRUE(shows(sprites, "version 1.0.0", 24, 48));
    EXPECT_TRUE(shows(sprites, "(c) 2026", 48, 72));
    EXPECT_TRUE(shows(sprites, "etroimcasso", 32, 80));
    EXPECT_TRUE(shows(sprites, "licensed under the", 8, 96));
    EXPECT_TRUE(shows(sprites, "agpl-3.0", 48, 104));

    EXPECT_TRUE(layer_test::anyAt(sprites, kirpich::render::kPageArrowX, kirpich::render::kPageDownArrowY));
    EXPECT_FALSE(layer_test::anyAt(sprites, kirpich::render::kPageArrowX, kirpich::render::kPageUpArrowY));
    EXPECT_FALSE(keyed(sprites, "back-button")) << "its way back is its down arrow";
}

// The version line is the build's, whatever it is.
TEST(AboutScreen, TheVersionIsTheOneHandedIn) {
    EXPECT_EQ(kirpich::render::aboutLines("0.10.4")[1], "version 0.10.4");
    EXPECT_EQ(kirpich::render::aboutLines("1.0.0.1")[1], "version 1.0.0.1");
}
