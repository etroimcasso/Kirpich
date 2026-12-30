// The mode screen — behavioral tests over its logic (src/systems/mode_screen.h) and its picture
// (src/render/screens/mode_screen/screen.h).
//
// Device-free: the handler is pure logic over the game-state aggregate and the wiring's seams, and the
// picture is read back from the layers the screen function returns.

#include <gtest/gtest.h>

#include <array>
#include <initializer_list>
#include <string_view>

#include <kirpich/action.h>
#include <kirpich/game_state.h>

#include "layer_test_support.h"
#include "render/components/glyphs.h"
#include "render/screens/mode_screen/screen.h"
#include "retropp/input.h"
#include "systems/game_context.h"
#include "systems/mode_screen.h"
#include "systems/settings_screen.h"
#include "state/platform.h"

namespace {

using kirpich::Action;
using kirpich::GameState;
using kirpich::systems::GameContext;
using kirpich::systems::ModeScreenWiring;
using kirpich::systems::SettingsWiring;
using layer_test::anyAt;
using layer_test::arrowAt;
using layer_test::contentOf;
using layer_test::has;
using layer_test::keyed;
using layer_test::markedAtlas;
using layer_test::mouseAt;
using layer_test::shows;
using layer_test::Sprites;

constexpr int kTitleY      = 16;   // line 2
constexpr int kEnableY     = 40;   // line 5
constexpr int kBodyFirstY  = 56;   // line 7
constexpr int kLastLineY   = 136;  // line 17, the screen's last
constexpr int kLabelX      = 24;
constexpr int kValueX      = 120;
constexpr int kLeftArrowX  = 104;
constexpr int kRightArrowX = 152;
constexpr int kCursorX     = 8;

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

// The new-modes screen's shape: a title, a flag, a body that fills the eleven rows, and a seam that counts.
struct Probe {
    bool on      = false;
    int  changed = 0;

    static constexpr std::array<std::string_view, 12> kBody{
        "first", "", "third", "", "", "", "", "", "", "", "eleventh", "twelfth"};

    ModeScreenWiring wiring() {
        return ModeScreenWiring{.content = {.title = "new modes", .body = kBody},
                                .enabled = &on,
                                .changed = [this] { ++changed; }};
    }
};

Sprites drawn(const GameContext& game, const ModeScreenWiring& wiring) {
    return contentOf(kirpich::render::ModeScreen(game.screens, wiring, game.screens.cursorVisible, markedAtlas(), 0));
}

// (1) Opening shows the screen at once: the title centered on the heading row, the enable row off with only its
// right arrow, the body centered one line to a row down to the screen's last row and no further, the cursor on the
// enable row, no page arrows - and it writes neither the map nor the objects.
TEST(ModeScreen, OpeningShowsTheScreen) {
    GameContext game;
    Probe       probe;
    const auto  wiring = probe.wiring();
    game.engine.oam[3] = kirpich::OamEntry{.y = 0x40, .x = 0x40, .tile = 0x21};
    const auto oamBefore = game.engine.oam;
    const auto mapBefore = game.display.map;

    kirpich::systems::openModeScreen(game);
    EXPECT_EQ(game.flow.gameState, GameState::MODE_SCREEN);
    EXPECT_TRUE(game.screens.cursorVisible);
    EXPECT_EQ(game.flow.timer1, kirpich::systems::kScreenBlinkFrames);
    EXPECT_EQ(game.engine.oam, oamBefore);
    EXPECT_EQ(game.display.map, mapBefore);

    const Sprites sprites = drawn(game, wiring);
    EXPECT_TRUE(shows(sprites, "new modes", 40, kTitleY)) << "nine cells, centered in twenty: column 5";
    EXPECT_TRUE(shows(sprites, "enable", kLabelX, kEnableY));
    EXPECT_TRUE(shows(sprites, "off", kValueX, kEnableY));
    EXPECT_TRUE(arrowAt(sprites, kRightArrowX, kEnableY));
    EXPECT_FALSE(arrowAt(sprites, kLeftArrowX, kEnableY));
    EXPECT_TRUE(shows(sprites, "first", 56, kBodyFirstY));
    EXPECT_TRUE(shows(sprites, "third", 56, kBodyFirstY + 16));
    EXPECT_TRUE(shows(sprites, "eleventh", 48, kLastLineY)) << "the eleventh line stands on the last row";
    EXPECT_FALSE(anyAt(sprites, 48, kLastLineY + 8)) << "the twelfth is past the screen and not drawn";
    EXPECT_TRUE(shows(sprites, "-", kCursorX, kEnableY));
    EXPECT_FALSE(keyed(sprites, "mode-up") || keyed(sprites, "carousel-up") || keyed(sprites, "carousel-down"))
        << "the mode screen has no sibling, so no page arrows";
}

// (2) Right and Left turn the mode on and off with the menu move and the seam, a press toward the value held doing
// nothing; B returns to the settings screen.
TEST(ModeScreen, LeftAndRightToggleAndBReturns) {
    GameContext game;
    Probe       probe;
    const auto  wiring = probe.wiring();
    kirpich::Settings    settings;
    const SettingsWiring settingsWiring{.settings = &settings};
    game.flow.gameState = GameState::TITLE_SCREEN;
    kirpich::systems::openSettings(game);
    kirpich::systems::openModeScreen(game);

    press(game, {Action::MenuRight});
    kirpich::systems::modeScreen(game, wiring, settingsWiring);
    EXPECT_TRUE(probe.on);
    EXPECT_EQ(probe.changed, 1);
    EXPECT_EQ(game.audioCues.square, kirpich::SquareSfxId::TINK);
    EXPECT_TRUE(shows(drawn(game, wiring), "on", kValueX, kEnableY));

    game.audioCues = kirpich::systems::AudioCues{};
    press(game, {Action::MenuRight});
    kirpich::systems::modeScreen(game, wiring, settingsWiring);
    EXPECT_EQ(probe.changed, 1) << "already on";
    EXPECT_EQ(game.audioCues.square, kirpich::SquareSfxId::NONE);

    press(game, {Action::MenuLeft});
    kirpich::systems::modeScreen(game, wiring, settingsWiring);
    EXPECT_FALSE(probe.on);
    EXPECT_EQ(probe.changed, 2);

    press(game, {Action::Back});
    kirpich::systems::modeScreen(game, wiring, settingsWiring);
    EXPECT_EQ(game.flow.gameState, GameState::SETTINGS);
}

// (3) The mouse: moving onto the enable row shows the cursor, a click on it turns the mode to its other value, the
// back arrow is drawn while the mouse is here, and the right button and the back arrow return as B does.
TEST(ModeScreen, TheMouseTogglesAndReturns) {
    GameContext game;
    Probe       probe;
    const auto  wiring = probe.wiring();
    kirpich::Settings    settings;
    const SettingsWiring settingsWiring{.settings = &settings};
    game.flow.gameState = GameState::TITLE_SCREEN;
    kirpich::systems::openSettings(game);
    kirpich::systems::openModeScreen(game);
    press(game, {});
    EXPECT_EQ(keyed(drawn(game, wiring), "back-button"), kirpich::kFingerIsThePointer);

    game.screens.cursorVisible = false;
    game.joypad.pointer        = mouseAt(kLabelX, kEnableY);
    kirpich::systems::modeScreen(game, wiring, settingsWiring);
    EXPECT_TRUE(game.screens.cursorVisible);
    EXPECT_TRUE(keyed(drawn(game, wiring), "back-button"));

    game.joypad.pointer = mouseAt(kValueX, kEnableY + 4, true);
    kirpich::systems::modeScreen(game, wiring, settingsWiring);
    EXPECT_TRUE(probe.on);
    EXPECT_EQ(probe.changed, 1);

    game.joypad.pointer = mouseAt(kLabelX, kBodyFirstY + 8, true);  // the body
    kirpich::systems::modeScreen(game, wiring, settingsWiring);
    EXPECT_TRUE(probe.on);
    EXPECT_EQ(probe.changed, 1);

    for (const auto mouse : {mouseAt(90, 100, false, true), mouseAt(6, 6, true)}) {
        kirpich::systems::openModeScreen(game);
        game.joypad.pointer = mouse;
        kirpich::systems::modeScreen(game, wiring, settingsWiring);
        EXPECT_EQ(game.flow.gameState, GameState::SETTINGS) << "x " << mouse.cursor.x;
    }
}

// (4) A preview the wiring carries is drawn with the screen, handed the screen's tile art and ramp.
TEST(ModeScreen, APreviewIsDrawnWithTheScreen) {
    GameContext game;
    Probe       probe;
    auto        wiring = probe.wiring();
    int         seenRamp = -1;
    wiring.preview = [&seenRamp](const kirpich::render::TileAtlas& atlas, std::uint8_t ramp) {
        seenRamp = ramp;
        return kirpich::render::Glyphs("x", 72, 100, 8, atlas, ramp);
    };
    kirpich::systems::openModeScreen(game);
    const Sprites sprites =
        contentOf(kirpich::render::ModeScreen(game.screens, wiring, true, markedAtlas(), 2));
    EXPECT_EQ(seenRamp, 2);
    EXPECT_TRUE(has(sprites, kirpich::render::Glyphs("x", 72, 100, 8, markedAtlas(), 2)));
}

}  // namespace
