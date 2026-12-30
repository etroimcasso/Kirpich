// The Display settings screen — behavioral tests over its logic (src/systems/display_settings_screen.h)
// and its components (src/render/screens/display_settings/, src/render/components/cell_grid.h,
// src/render/components/selector.h).
//
// Device-free. The logic is pure state over the game aggregate and the wiring's seams, and the
// components are pure functions returning primitives, so the atlas here is a plain value with
// distinguishable handles rather than anything uploaded. The screen is the port's own, so every
// asserted value comes from its stated contract rather than from tetris.asm.

#include <gtest/gtest.h>

#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

#include <kirpich/action.h>
#include <kirpich/char_tile.h>
#include <kirpich/game_state.h>

#include "render/screens/settings/screen.h"
#include "render/components/arrow.h"  // kSelectorTile
#include "render/components/glyphs.h"
#include "render/components/page_arrows.h"
#include "render/palettes.h"
#include "render/screens/display_settings/layout.h"
#include "render/screens/display_settings/row_options.h"
#include "render/screens/display_settings/screen.h"
#include "render/screens/dmg_screen/dmg_screen.h"
#include "retropp/input.h"
#include "state/display_settings_state.h"
#include "state/settings.h"
#include "systems/display_settings_screen.h"
#include "systems/game_context.h"
#include "systems/settings_screen.h"
#include "state/platform.h"

namespace {

using kirpich::Action;
using kirpich::DisplaySettingsRow;
using kirpich::GameState;
using kirpich::Settings;
using kirpich::SettingsRow;
using kirpich::render::TileAtlas;
using kirpich::systems::GameContext;
using kirpich::systems::SettingsWiring;

namespace layout = kirpich::render::display_settings;

constexpr std::uint8_t kPlayerRamp = 7;

// The interval the game's own selection screens blink their cursors on (tetris.asm:3597-3608).
constexpr std::uint8_t kBlinkFrames = 16;

// The first settings page's own cells, pinned here so the screen is held to them rather than to its
// own layout header: the label on column 3, the value on column 15, the arrows on 13 and 19, the
// rows on lines 5, 8, 11 and 14, the heading on line 2. The two wide rows put their value on column
// 11 and their left arrow on column 10, the rotation editor's selector shape.
constexpr int kLabelX         = 3 * 8;
constexpr int kValueX         = 15 * 8;
constexpr int kLeftArrowX     = 13 * 8;
constexpr int kRightArrowX    = 19 * 8;
constexpr int kWideValueX     = 11 * 8;
constexpr int kWideLeftArrowX = 10 * 8;
constexpr int kCursorX        = 1 * 8;
constexpr int kFirstLineY     = 5 * 8;
constexpr int kSecondLineY    = 8 * 8;
constexpr int kThirdLineY     = 11 * 8;
constexpr int kFourthLineY    = 14 * 8;
constexpr int kHeadingY    = 2 * 8;
constexpr int kHeadingX    = 6 * 8;  // "display" - seven cells, centered in twenty

TileAtlas makeAtlas() {
    TileAtlas atlas{
        .font             = static_cast<retropp::AtlasId>(11),
        .copyrightTitle   = static_cast<retropp::AtlasId>(22),
        .gameplay         = static_cast<retropp::AtlasId>(33),
        .multiplayerBuran = static_cast<retropp::AtlasId>(44),
    };
    const auto fill = [](kirpich::render::RampPalettes& set, std::size_t ramp) {
        const auto id = [ramp](int kind) {
            return static_cast<retropp::PaletteId>(1000 * kind + static_cast<int>(ramp));
        };
        set.font          = id(1);
        set.content       = id(2);
        set.fontDim       = id(3);
        set.fontSprite    = id(4);
        set.sprite0       = id(5);
        set.sprite1       = id(6);
        set.fontSpriteDim = id(7);
        set.spriteDim     = id(8);
    };
    for (std::size_t ramp = 0; ramp < kirpich::render::kShadeRampCount; ++ramp) {
        fill(atlas.palettes[ramp], ramp);
    }
    // The custom set, numbered as the index that selects it.
    fill(atlas.custom, kirpich::render::kCustomRamp);
    return atlas;
}

const TileAtlas kAtlas = makeAtlas();

retropp::ActionSet actionSet(std::initializer_list<Action> as) {
    retropp::ActionSet s;
    for (const Action a : as) {
        s.set(retropp::actionId(a), true);
    }
    return s;
}

// A one-frame press: the handlers read the pressed edge, which the dispatcher normally derives.
void press(GameContext& game, std::initializer_list<Action> as) {
    game.joypad.pressed = actionSet(as);
    game.joypad.held    = actionSet(as);
    game.audioCues      = kirpich::systems::AudioCues{};
}

// The wiring plus the counts its seams record, so a test can ask what fired.
struct Probe {
    Settings settings{.shadeRamp = kPlayerRamp};
    Settings lastApplied{};
    int      applied = 0;
    int      saved   = 0;

    SettingsWiring wiring() {
        return SettingsWiring{
            .settings = &settings,
            .apply    = [this](const Settings& s) { ++applied; lastApplied = s; },
            .save     = [this](const Settings&) { ++saved; },
        };
    }
};

// The settings screen opened from the title screen, with the cursor on its Display row and the
// Display screen opened from it.
GameContext openDisplay(const SettingsWiring& wiring) {
    GameContext game;
    game.flow.gameState = GameState::TITLE_SCREEN;
    kirpich::systems::openSettings(game);
    game.screens.settingsRow = SettingsRow::DISPLAY;
    press(game, {Action::Confirm});
    kirpich::systems::settingsScreen(game, wiring);
    return game;
}

std::span<const retropp::Sprite> contentOf(const kirpich::render::Layers& layers) {
    return std::get<retropp::SpriteContent>(layers[1].content).sprites;
}

std::optional<retropp::Sprite> named(std::span<const retropp::Sprite> sprites,
                                     std::string_view key) {
    for (const retropp::Sprite& s : sprites) {
        if (s.key.value == key) return s;
    }
    return std::nullopt;
}

// Whether the content draws `text` from (x, y), glyph for glyph, and nothing in the cell after it.
void expectText(std::span<const retropp::Sprite> content, std::string_view text, int x, int y) {
    const kirpich::render::Sprites expected =
        kirpich::render::Glyphs(text, x, y, 8, kAtlas, kPlayerRamp);
    ASSERT_FALSE(expected.empty()) << text;
    for (const retropp::Sprite& want : expected) {
        const auto got = named(content, want.key.value);
        ASSERT_TRUE(got.has_value()) << "\"" << text << "\" is missing a glyph at " << want.x;
        EXPECT_EQ(got->tile, want.tile) << "\"" << text << "\" at x " << want.x;
        EXPECT_EQ(got->y, y);
    }
    const int after = x + static_cast<int>(text.size()) * 8;
    EXPECT_FALSE(named(content, "glyph-" + std::to_string(after) + "-" + std::to_string(y)))
        << "something follows \"" << text << "\"";
}

kirpich::render::Layers draw(const Settings& s, DisplaySettingsRow row = DisplaySettingsRow::FULLSCREEN,
                             bool blinkOn = true, bool twoPlayerPicture = false) {
    const kirpich::DisplaySettingsState ui{.row = row};
    return kirpich::render::DisplaySettingsScreen(ui, s, twoPlayerPicture, blinkOn, kAtlas);
}

}  // namespace

// ── The logic ─────────────────────────────────────────────────────────────────────────────────────

// Opening puts the cursor on the first row whatever the last visit left, shows it, and arms the blink.
TEST(DisplaySettingsScreen, OpeningResetsTheRowAndArmsTheBlink) {
    GameContext game;
    game.displaySettings.row   = DisplaySettingsRow::WINDOW_SCALE;
    game.screens.cursorVisible = false;

    kirpich::systems::openDisplaySettings(game);

    EXPECT_EQ(game.displaySettings.row, DisplaySettingsRow::FULLSCREEN);
    EXPECT_TRUE(game.screens.cursorVisible);
    EXPECT_EQ(game.flow.timer1, kBlinkFrames);
    EXPECT_EQ(game.flow.gameState, GameState::DISPLAY_SETTINGS);
}

// The cursor walks the four rows and stops at the top. A move cues the menu move; the end stop moves
// nothing and says nothing. Down on the last row opens the DMG screen (DownFromAspectOpensTheDmgScreen).
TEST(DisplaySettingsScreen, TheCursorWalksEveryRowAndStopsAtTheTop) {
    Probe       probe;
    const auto  wiring = probe.wiring();
    GameContext game   = openDisplay(wiring);

    press(game, {Action::MenuUp});
    kirpich::systems::displaySettingsScreen(game, wiring);
    EXPECT_EQ(game.displaySettings.row, DisplaySettingsRow::FULLSCREEN);
    EXPECT_EQ(game.audioCues.square, kirpich::SquareSfxId::NONE) << "the top is an end stop";

    for (const DisplaySettingsRow row : {DisplaySettingsRow::WINDOW_SCALE,
                                         DisplaySettingsRow::SCALING, DisplaySettingsRow::ASPECT}) {
        press(game, {Action::MenuDown});
        kirpich::systems::displaySettingsScreen(game, wiring);
        EXPECT_EQ(game.displaySettings.row, row);
        EXPECT_EQ(game.audioCues.square, kirpich::SquareSfxId::TINK);
    }

    for (const DisplaySettingsRow row : {DisplaySettingsRow::SCALING,
                                         DisplaySettingsRow::WINDOW_SCALE,
                                         DisplaySettingsRow::FULLSCREEN}) {
        press(game, {Action::MenuUp});
        kirpich::systems::displaySettingsScreen(game, wiring);
        EXPECT_EQ(game.displaySettings.row, row);
        EXPECT_EQ(game.audioCues.square, kirpich::SquareSfxId::TINK);
    }

    EXPECT_EQ(probe.applied, 0) << "walking the rows changes no setting";
}

// Right turns fullscreen on and left turns it off, each change cued and reaching both seams in order.
// Pressing into the value already held is an end stop and fires nothing. Where the window is the screen the
// row reads on and is locked: neither direction changes the document, cues anything or fires a seam.
TEST(DisplaySettingsScreen, FullscreenTogglesAndFiresBothSeams) {
    Probe       probe;
    const auto  wiring = probe.wiring();
    GameContext game   = openDisplay(wiring);

    if (kirpich::kWindowIsTheScreen) {
        for (const Action direction : {Action::MenuRight, Action::MenuLeft}) {
            press(game, {direction});
            kirpich::systems::displaySettingsScreen(game, wiring);
            EXPECT_FALSE(probe.settings.fullscreen) << "the locked row leaves the document alone";
            EXPECT_EQ(game.audioCues.square, kirpich::SquareSfxId::NONE);
            EXPECT_EQ(probe.applied, 0) << "a locked row fires nothing";
            EXPECT_EQ(probe.saved, 0);
        }
        return;
    }

    press(game, {Action::MenuRight});
    kirpich::systems::displaySettingsScreen(game, wiring);
    EXPECT_TRUE(probe.settings.fullscreen);
    EXPECT_TRUE(probe.lastApplied.fullscreen);
    EXPECT_EQ(probe.applied, 1);
    EXPECT_EQ(probe.saved, 1);
    EXPECT_EQ(game.audioCues.square, kirpich::SquareSfxId::TINK);

    press(game, {Action::MenuRight});  // already on
    kirpich::systems::displaySettingsScreen(game, wiring);
    EXPECT_EQ(probe.applied, 1) << "an end stop must not re-apply";
    EXPECT_EQ(probe.saved, 1) << "an end stop must not re-save";
    EXPECT_EQ(game.audioCues.square, kirpich::SquareSfxId::NONE);

    press(game, {Action::MenuLeft});
    kirpich::systems::displaySettingsScreen(game, wiring);
    EXPECT_FALSE(probe.settings.fullscreen);
    EXPECT_EQ(probe.applied, 2);
    EXPECT_EQ(probe.saved, 2);

    EXPECT_EQ(probe.settings.windowScale, kirpich::kDefaultWindowScale)
        << "the fullscreen row leaves the size alone";
}

// The size row steps through every scale the build offers, both ways, and stops at both ends. Where the
// window is the screen there is no window to size, and the row is locked.
TEST(DisplaySettingsScreen, SizeStepsEveryScaleAndStopsAtBothEnds) {
    Probe       probe;
    const auto  wiring = probe.wiring();
    GameContext game   = openDisplay(wiring);

    press(game, {Action::MenuDown});
    kirpich::systems::displaySettingsScreen(game, wiring);
    ASSERT_EQ(game.displaySettings.row, DisplaySettingsRow::WINDOW_SCALE);

    if (kirpich::kWindowIsTheScreen) {
        for (const Action direction : {Action::MenuRight, Action::MenuLeft}) {
            press(game, {direction});
            kirpich::systems::displaySettingsScreen(game, wiring);
            EXPECT_EQ(probe.settings.windowScale, kirpich::kDefaultWindowScale) << "the locked size does not move";
            EXPECT_EQ(game.audioCues.square, kirpich::SquareSfxId::NONE);
            EXPECT_EQ(probe.applied, 0) << "a locked row fires nothing";
        }
        return;
    }

    for (int scale = kirpich::kDefaultWindowScale; scale < kirpich::kMaxWindowScale; ++scale) {
        press(game, {Action::MenuRight});
        kirpich::systems::displaySettingsScreen(game, wiring);
        EXPECT_EQ(probe.settings.windowScale, scale + 1);
        EXPECT_EQ(game.audioCues.square, kirpich::SquareSfxId::TINK);
    }
    const int appliedAtCeiling = probe.applied;
    press(game, {Action::MenuRight});
    kirpich::systems::displaySettingsScreen(game, wiring);
    EXPECT_EQ(probe.settings.windowScale, kirpich::kMaxWindowScale);
    EXPECT_EQ(probe.applied, appliedAtCeiling) << "the ceiling is an end stop";

    for (int scale = kirpich::kMaxWindowScale; scale > kirpich::kMinWindowScale; --scale) {
        press(game, {Action::MenuLeft});
        kirpich::systems::displaySettingsScreen(game, wiring);
        EXPECT_EQ(probe.settings.windowScale, scale - 1);
    }
    const int appliedAtFloor = probe.applied;
    press(game, {Action::MenuLeft});
    kirpich::systems::displaySettingsScreen(game, wiring);
    EXPECT_EQ(probe.settings.windowScale, kirpich::kMinWindowScale);
    EXPECT_EQ(probe.applied, appliedAtFloor) << "the floor is an end stop";
    EXPECT_FALSE(probe.settings.fullscreen) << "the size row leaves fullscreen alone";

    // Fullscreen the size is locked: neither direction changes it, nothing is cued, and neither seam
    // fires.
    probe.settings.fullscreen = true;
    for (const Action direction : {Action::MenuRight, Action::MenuLeft}) {
        press(game, {direction});
        kirpich::systems::displaySettingsScreen(game, wiring);
        EXPECT_EQ(probe.settings.windowScale, kirpich::kMinWindowScale)
            << "the locked size does not move";
        EXPECT_EQ(game.audioCues.square, kirpich::SquareSfxId::NONE);
        EXPECT_EQ(probe.applied, appliedAtFloor) << "a locked row fires nothing";
    }
}

namespace {

// Walk the cursor down to `row` from the first row.
void walkTo(GameContext& game, const SettingsWiring& wiring, DisplaySettingsRow row) {
    while (game.displaySettings.row != row) {
        press(game, {Action::MenuDown});
        kirpich::systems::displaySettingsScreen(game, wiring);
    }
}

}  // namespace

// Fullscreen, Right sets the scaling to integer and left sets it back to fit, each change cued and
// reaching both seams. Pressing into the value already held is an end stop and fires nothing. It
// leaves the other three settings alone. In a window the scaling is locked and takes no change.
TEST(DisplaySettingsScreen, ScalingTogglesAndFiresBothSeams) {
    Probe       probe;
    probe.settings.fullscreen = true;
    const auto  wiring = probe.wiring();
    GameContext game   = openDisplay(wiring);
    walkTo(game, wiring, DisplaySettingsRow::SCALING);
    ASSERT_EQ(probe.settings.scaling, kirpich::FullscreenScaling::FIT);

    press(game, {Action::MenuRight});
    kirpich::systems::displaySettingsScreen(game, wiring);
    EXPECT_EQ(probe.settings.scaling, kirpich::FullscreenScaling::INTEGER);
    EXPECT_EQ(probe.lastApplied.scaling, kirpich::FullscreenScaling::INTEGER);
    EXPECT_EQ(probe.applied, 1);
    EXPECT_EQ(probe.saved, 1);
    EXPECT_EQ(game.audioCues.square, kirpich::SquareSfxId::TINK);

    press(game, {Action::MenuRight});  // already integer
    kirpich::systems::displaySettingsScreen(game, wiring);
    EXPECT_EQ(probe.applied, 1) << "an end stop must not re-apply";
    EXPECT_EQ(probe.saved, 1) << "an end stop must not re-save";
    EXPECT_EQ(game.audioCues.square, kirpich::SquareSfxId::NONE);

    press(game, {Action::MenuLeft});
    kirpich::systems::displaySettingsScreen(game, wiring);
    EXPECT_EQ(probe.settings.scaling, kirpich::FullscreenScaling::FIT);
    EXPECT_EQ(probe.applied, 2);
    EXPECT_EQ(probe.saved, 2);

    EXPECT_TRUE(probe.settings.fullscreen) << "the scaling row leaves fullscreen alone";
    EXPECT_EQ(probe.settings.windowScale, kirpich::kDefaultWindowScale);
    EXPECT_EQ(probe.settings.aspect, kirpich::FullscreenAspect::SQUARE);

    // Integer locks the aspect but does not change it: a wide aspect is still wide underneath, and fit
    // brings it back.
    probe.settings.aspect = kirpich::FullscreenAspect::WIDE;
    press(game, {Action::MenuRight});
    kirpich::systems::displaySettingsScreen(game, wiring);
    EXPECT_EQ(probe.settings.scaling, kirpich::FullscreenScaling::INTEGER);
    EXPECT_EQ(probe.settings.aspect, kirpich::FullscreenAspect::WIDE)
        << "integer locks the aspect, it does not move it";
    press(game, {Action::MenuLeft});
    kirpich::systems::displaySettingsScreen(game, wiring);
    EXPECT_EQ(probe.settings.scaling, kirpich::FullscreenScaling::FIT);
    EXPECT_EQ(probe.settings.aspect, kirpich::FullscreenAspect::WIDE);

    // In a window the scaling is locked: neither direction changes it, nothing is cued, and neither
    // seam fires. Where the window is the screen a document that asks for a window is drawn fullscreen,
    // and the scaling stays open.
    probe.settings.fullscreen = false;
    const int appliedBefore = probe.applied;
    if (kirpich::kWindowIsTheScreen) {
        press(game, {Action::MenuRight});
        kirpich::systems::displaySettingsScreen(game, wiring);
        EXPECT_EQ(probe.settings.scaling, kirpich::FullscreenScaling::INTEGER);
        EXPECT_EQ(probe.applied, appliedBefore + 1);
        return;
    }
    for (const Action direction : {Action::MenuRight, Action::MenuLeft}) {
        press(game, {direction});
        kirpich::systems::displaySettingsScreen(game, wiring);
        EXPECT_EQ(probe.settings.scaling, kirpich::FullscreenScaling::FIT)
            << "the locked scaling does not move";
        EXPECT_EQ(game.audioCues.square, kirpich::SquareSfxId::NONE);
        EXPECT_EQ(probe.applied, appliedBefore) << "a locked row fires nothing";
    }
}

// Right sets the aspect to wide and left sets it back to square, the same way. It works windowed and
// at fit alike, and it leaves the other three settings alone.
TEST(DisplaySettingsScreen, AspectTogglesAndFiresBothSeams) {
    Probe       probe;
    const auto  wiring = probe.wiring();
    GameContext game   = openDisplay(wiring);
    walkTo(game, wiring, DisplaySettingsRow::ASPECT);
    ASSERT_EQ(probe.settings.aspect, kirpich::FullscreenAspect::SQUARE);

    press(game, {Action::MenuRight});
    kirpich::systems::displaySettingsScreen(game, wiring);
    EXPECT_EQ(probe.settings.aspect, kirpich::FullscreenAspect::WIDE);
    EXPECT_EQ(probe.lastApplied.aspect, kirpich::FullscreenAspect::WIDE);
    EXPECT_EQ(probe.applied, 1);
    EXPECT_EQ(probe.saved, 1);
    EXPECT_EQ(game.audioCues.square, kirpich::SquareSfxId::TINK);

    press(game, {Action::MenuRight});  // already wide
    kirpich::systems::displaySettingsScreen(game, wiring);
    EXPECT_EQ(probe.applied, 1) << "an end stop must not re-apply";
    EXPECT_EQ(probe.saved, 1) << "an end stop must not re-save";
    EXPECT_EQ(game.audioCues.square, kirpich::SquareSfxId::NONE);

    press(game, {Action::MenuLeft});
    kirpich::systems::displaySettingsScreen(game, wiring);
    EXPECT_EQ(probe.settings.aspect, kirpich::FullscreenAspect::SQUARE);
    EXPECT_EQ(probe.applied, 2);
    EXPECT_EQ(probe.saved, 2);

    EXPECT_FALSE(probe.settings.fullscreen) << "the aspect row leaves fullscreen alone";
    EXPECT_EQ(probe.settings.windowScale, kirpich::kDefaultWindowScale);
    EXPECT_EQ(probe.settings.scaling, kirpich::FullscreenScaling::FIT);

    // Fullscreen at integer the aspect is locked: neither direction changes it, nothing is cued, and
    // neither seam fires.
    probe.settings.fullscreen = true;
    probe.settings.scaling    = kirpich::FullscreenScaling::INTEGER;
    for (const Action direction : {Action::MenuRight, Action::MenuLeft}) {
        for (const kirpich::FullscreenAspect held :
             {kirpich::FullscreenAspect::SQUARE, kirpich::FullscreenAspect::WIDE}) {
            probe.settings.aspect = held;
            press(game, {direction});
            kirpich::systems::displaySettingsScreen(game, wiring);
            EXPECT_EQ(probe.settings.aspect, held) << "the locked aspect does not move";
            EXPECT_EQ(probe.settings.scaling, kirpich::FullscreenScaling::INTEGER);
            EXPECT_EQ(game.audioCues.square, kirpich::SquareSfxId::NONE);
            EXPECT_EQ(probe.applied, 2) << "a locked row fires nothing";
            EXPECT_EQ(probe.saved, 2);
        }
    }

    // In a window the scaling is locked and never reaches the aspect, so the aspect is open even while
    // the scaling holds integer. Where the window is the screen the document is drawn fullscreen, and
    // integer keeps the aspect locked.
    probe.settings.fullscreen = false;
    probe.settings.aspect     = kirpich::FullscreenAspect::SQUARE;
    press(game, {Action::MenuRight});
    kirpich::systems::displaySettingsScreen(game, wiring);
    EXPECT_EQ(probe.settings.aspect, kirpich::kWindowIsTheScreen ? kirpich::FullscreenAspect::SQUARE
                                                                 : kirpich::FullscreenAspect::WIDE)
        << "a window's aspect is open at integer";
    EXPECT_EQ(probe.applied, kirpich::kWindowIsTheScreen ? 2 : 3);
}

// A locked row is drawn dimmed - its label and value faded, in the same places - with no arrows,
// because its value cannot move. Fullscreen at integer that is the aspect row; in a window it is the
// scaling row, and the aspect is drawn bright whatever the scaling holds.
TEST(DisplaySettingsScreen, LockedRowsAreDimmedAndArrowless) {
    using kirpich::FullscreenAspect;
    using kirpich::FullscreenScaling;
    for (const FullscreenAspect aspect : {FullscreenAspect::SQUARE, FullscreenAspect::WIDE}) {
        const std::string_view word = aspect == FullscreenAspect::SQUARE ? "square" : "wide";

        const auto locked = contentOf(draw(Settings{.fullscreen = true,
                                                    .shadeRamp  = kPlayerRamp,
                                                    .scaling    = FullscreenScaling::INTEGER,
                                                    .aspect     = aspect}));
        for (const auto& [text, x] : {std::pair{std::string_view{"aspect"}, kLabelX},
                                      std::pair{word, kWideValueX}}) {
            const kirpich::render::Sprites dim =
                kirpich::render::DimGlyphs(text, x, kFourthLineY, 8, kAtlas, kPlayerRamp);
            ASSERT_FALSE(dim.empty());
            for (const retropp::Sprite& want : dim) {
                const auto got = named(locked, want.key.value);
                ASSERT_TRUE(got.has_value()) << text << " at " << want.x;
                EXPECT_EQ(got->tile, want.tile) << text;
                EXPECT_EQ(got->palette, kAtlas.palettes[kPlayerRamp].fontSpriteDim)
                    << text << " is drawn faded";
            }
        }
        EXPECT_FALSE(named(locked, "aspect-left")) << "a locked row has no arrows";
        EXPECT_FALSE(named(locked, "aspect-right")) << "a locked row has no arrows";

        const auto open = contentOf(draw(Settings{.fullscreen = true,
                                                  .shadeRamp  = kPlayerRamp,
                                                  .scaling    = FullscreenScaling::FIT,
                                                  .aspect     = aspect}));
        const auto label = named(open, "glyph-" + std::to_string(kLabelX) + "-" +
                                           std::to_string(kFourthLineY));
        ASSERT_TRUE(label.has_value());
        EXPECT_EQ(label->palette, kAtlas.palettes[kPlayerRamp].fontSprite) << "fit draws it bright";
        EXPECT_TRUE(named(open, aspect == FullscreenAspect::SQUARE ? "aspect-right"
                                                                   : "aspect-left"));
    }

    // Where the window is the screen a document that asks for a window is drawn as the fullscreen one is,
    // and the window's own rows are locked - Fullscreen reading on, Wndw Size dimmed - whatever it holds.
    if (kirpich::kWindowIsTheScreen) {
        for (const FullscreenScaling scaling : {FullscreenScaling::FIT, FullscreenScaling::INTEGER}) {
            const auto windowed = contentOf(draw(
                Settings{.fullscreen = false, .shadeRamp = kPlayerRamp, .scaling = scaling, .aspect = FullscreenAspect::SQUARE}));
            const auto drawnFullscreen = contentOf(draw(
                Settings{.fullscreen = true, .shadeRamp = kPlayerRamp, .scaling = scaling, .aspect = FullscreenAspect::SQUARE}));
            ASSERT_EQ(windowed.size(), drawnFullscreen.size());
            for (std::size_t i = 0; i < windowed.size(); ++i) {
                EXPECT_EQ(windowed[i].key.value, drawnFullscreen[i].key.value);
                EXPECT_EQ(windowed[i].tile, drawnFullscreen[i].tile) << windowed[i].key.value;
                EXPECT_EQ(windowed[i].palette, drawnFullscreen[i].palette) << windowed[i].key.value;
            }
            EXPECT_FALSE(named(windowed, "fullscreen-left"));
            EXPECT_FALSE(named(windowed, "fullscreen-right"));
            EXPECT_FALSE(named(windowed, "wndw size-left"));
            EXPECT_FALSE(named(windowed, "wndw size-right"));
        }
        return;
    }

    // In a window: the scaling row dimmed and arrowless whatever it holds, the aspect row bright with
    // its arrow even at integer.
    for (const FullscreenScaling scaling : {FullscreenScaling::FIT, FullscreenScaling::INTEGER}) {
        const std::string_view word = scaling == FullscreenScaling::FIT ? "fit" : "integer";
        const auto windowed = contentOf(draw(Settings{.fullscreen = false,
                                                      .shadeRamp  = kPlayerRamp,
                                                      .scaling    = scaling,
                                                      .aspect     = FullscreenAspect::SQUARE}));
        for (const auto& [text, x] : {std::pair{std::string_view{"scaling"}, kLabelX},
                                      std::pair{word, kWideValueX}}) {
            for (const retropp::Sprite& want :
                 kirpich::render::DimGlyphs(text, x, kThirdLineY, 8, kAtlas, kPlayerRamp)) {
                const auto got = named(windowed, want.key.value);
                ASSERT_TRUE(got.has_value()) << text << " at " << want.x;
                EXPECT_EQ(got->palette, kAtlas.palettes[kPlayerRamp].fontSpriteDim)
                    << text << " is drawn faded in a window";
            }
        }
        EXPECT_FALSE(named(windowed, "scaling-left"));
        EXPECT_FALSE(named(windowed, "scaling-right"));

        const auto aspectLabel = named(windowed, "glyph-" + std::to_string(kLabelX) + "-" +
                                                     std::to_string(kFourthLineY));
        ASSERT_TRUE(aspectLabel.has_value());
        EXPECT_EQ(aspectLabel->palette, kAtlas.palettes[kPlayerRamp].fontSprite)
            << "a window's aspect is open at " << word;
        EXPECT_TRUE(named(windowed, "aspect-right"));
    }

    // Fullscreen: the size row dimmed and arrowless; in a window it is bright with its arrows.
    const Settings sized{.fullscreen  = true,
                         .windowScale = kirpich::kMinWindowScale + 1,
                         .shadeRamp   = kPlayerRamp};
    const auto fullscreen = contentOf(draw(sized));
    for (const auto& [text, x] : {std::pair{std::string_view{"wndw size"}, kLabelX},
                                  std::pair{std::string_view{"2x"}, kValueX}}) {
        for (const retropp::Sprite& want :
             kirpich::render::DimGlyphs(text, x, kSecondLineY, 8, kAtlas, kPlayerRamp)) {
            if (want.key.value.empty()) continue;
            const auto got = named(fullscreen, want.key.value);
            ASSERT_TRUE(got.has_value()) << text << " at " << want.x;
            EXPECT_EQ(got->palette, kAtlas.palettes[kPlayerRamp].fontSpriteDim)
                << text << " is drawn faded fullscreen";
        }
    }
    EXPECT_FALSE(named(fullscreen, "wndw size-left"));
    EXPECT_FALSE(named(fullscreen, "wndw size-right"));

    Settings windowedSize = sized;
    windowedSize.fullscreen = false;
    const auto windowedContent = contentOf(draw(windowedSize));
    const auto sizeLabel = named(windowedContent, "glyph-" + std::to_string(kLabelX) + "-" +
                                                      std::to_string(kSecondLineY));
    ASSERT_TRUE(sizeLabel.has_value());
    EXPECT_EQ(sizeLabel->palette, kAtlas.palettes[kPlayerRamp].fontSprite);
    EXPECT_TRUE(named(windowedContent, "wndw size-left"));
    EXPECT_TRUE(named(windowedContent, "wndw size-right"));
}

// In the two-player picture the aspect has nothing to choose: over a two-player pause its row takes no
// change, cues nothing and fires neither seam, and it is drawn dimmed with no arrows, in a window and
// fullscreen at fit, where the Game Boy's picture leaves it open.
TEST(DisplaySettingsScreen, TheAspectIsLockedInTheTwoPlayerPicture) {
    using kirpich::FullscreenAspect;
    Probe       probe;
    const auto  wiring = probe.wiring();
    GameContext game   = openDisplay(wiring);
    walkTo(game, wiring, DisplaySettingsRow::ASPECT);
    game.screens.settingsReturn = GameState::TWO_PLAYER_GAME;

    for (const bool fullscreen : {false, true}) {
        probe.settings.fullscreen = fullscreen;
        EXPECT_FALSE(kirpich::aspectLocked(probe.settings));
        EXPECT_TRUE(kirpich::aspectLocked(probe.settings, /*twoPlayerPicture=*/true));
        for (const Action direction : {Action::MenuRight, Action::MenuLeft}) {
            press(game, {direction});
            kirpich::systems::displaySettingsScreen(game, wiring);
            EXPECT_EQ(probe.settings.aspect, FullscreenAspect::SQUARE);
            EXPECT_EQ(game.audioCues.square, kirpich::SquareSfxId::NONE);
            EXPECT_EQ(probe.applied, 0);
            EXPECT_EQ(probe.saved, 0);
        }

        const auto content =
            contentOf(draw(probe.settings, DisplaySettingsRow::ASPECT, true, /*twoPlayerPicture=*/true));
        for (const retropp::Sprite& want :
             kirpich::render::DimGlyphs("aspect", kLabelX, kFourthLineY, 8, kAtlas, kPlayerRamp)) {
            const auto got = named(content, want.key.value);
            ASSERT_TRUE(got.has_value());
            EXPECT_EQ(got->palette, kAtlas.palettes[kPlayerRamp].fontSpriteDim);
        }
        EXPECT_FALSE(named(content, "aspect-left"));
        EXPECT_FALSE(named(content, "aspect-right"));
    }
}

// Where the window is the screen, the Fullscreen row reads on and is locked, whatever the stored setting holds: the
// picture is fullscreen there and the row has nothing to choose.
TEST(DisplaySettingsScreen, WhereTheWindowIsTheScreenFullscreenReadsOnAndIsLocked) {
    for (const bool stored : {false, true}) {
        Settings s;
        s.fullscreen = stored;
        EXPECT_EQ(kirpich::displayRowOptions(s, DisplaySettingsRow::FULLSCREEN, false, /*windowIsScreen=*/true),
                  (kirpich::DisplayRowOptions{.index = 1, .count = 2, .locked = true}))
            << "stored " << stored;
        EXPECT_EQ(kirpich::displayRowOptions(s, DisplaySettingsRow::FULLSCREEN, false, /*windowIsScreen=*/false),
                  (kirpich::DisplayRowOptions{.index = stored ? 1 : 0, .count = 2, .locked = false}))
            << "on the desktop the row reads the setting: stored " << stored;
    }
}

// Where the window is the screen, the rows lock as they do fullscreen: the window size locked, the scaling live, and
// the aspect live at fit and locked at integer.
TEST(DisplaySettingsScreen, WhereTheWindowIsTheScreenTheRowsLockAsFullscreen) {
    using kirpich::FullscreenScaling;
    Settings fit;
    fit.scaling = FullscreenScaling::FIT;
    EXPECT_TRUE(kirpich::windowScaleLocked(fit, /*windowIsScreen=*/true));
    EXPECT_FALSE(kirpich::scalingLocked(fit, /*windowIsScreen=*/true));
    EXPECT_FALSE(kirpich::aspectLocked(fit, false, /*windowIsScreen=*/true));
    EXPECT_TRUE(kirpich::displayRowOptions(fit, DisplaySettingsRow::WINDOW_SCALE, false, true).locked);
    EXPECT_FALSE(kirpich::displayRowOptions(fit, DisplaySettingsRow::SCALING, false, true).locked);
    EXPECT_FALSE(kirpich::displayRowOptions(fit, DisplaySettingsRow::ASPECT, false, true).locked);

    Settings integer;
    integer.scaling = FullscreenScaling::INTEGER;
    EXPECT_TRUE(kirpich::aspectLocked(integer, false, /*windowIsScreen=*/true));
    EXPECT_TRUE(kirpich::displayRowOptions(integer, DisplaySettingsRow::ASPECT, false, true).locked);
    EXPECT_FALSE(kirpich::aspectLocked(integer, false, /*windowIsScreen=*/false))
        << "in a window the scaling never reaches the aspect";
}

// B goes back to the settings screen, painted again, with its cursor on the Display row.
TEST(DisplaySettingsScreen, BackReturnsToTheSettingsScreenOnItsRow) {
    Probe       probe;
    const auto  wiring = probe.wiring();
    GameContext game   = openDisplay(wiring);
    ASSERT_EQ(game.flow.gameState, GameState::DISPLAY_SETTINGS);

    press(game, {Action::MenuDown});
    kirpich::systems::displaySettingsScreen(game, wiring);
    press(game, {Action::Back});
    kirpich::systems::displaySettingsScreen(game, wiring);

    EXPECT_EQ(game.flow.gameState, GameState::SETTINGS);
    EXPECT_EQ(game.screens.settingsRow, SettingsRow::DISPLAY);
    EXPECT_EQ(game.audioCues.square, kirpich::SquareSfxId::CHANGE_SCREEN);
    // The settings screen is the one drawn, with its cursor shown on that row.
    EXPECT_TRUE(kirpich::render::settingsScreenShown(game.flow.gameState));
    EXPECT_TRUE(game.screens.cursorVisible);
}

// Down on the last row opens the DMG screen below, with the screen-change cue and no setting changed;
// Up on the DMG screen's first row comes back onto the last row.
TEST(DisplaySettingsScreen, DownFromAspectOpensTheDmgScreen) {
    Probe       probe;
    const auto  wiring = probe.wiring();
    GameContext game   = openDisplay(wiring);
    walkTo(game, wiring, DisplaySettingsRow::ASPECT);

    press(game, {Action::MenuDown});
    kirpich::systems::displaySettingsScreen(game, wiring);
    EXPECT_EQ(game.flow.gameState, GameState::DMG_SCREEN);
    EXPECT_EQ(game.dmgScreen.row, kirpich::DmgScreenRow::ENABLED);
    EXPECT_EQ(game.audioCues.square, kirpich::SquareSfxId::CHANGE_SCREEN);
    EXPECT_EQ(probe.applied, 0) << "opening the DMG screen changes no setting";

    press(game, {Action::MenuUp});
    kirpich::systems::dmgScreen(game, wiring);
    EXPECT_EQ(game.flow.gameState, GameState::DISPLAY_SETTINGS);
    EXPECT_EQ(game.displaySettings.row, DisplaySettingsRow::ASPECT);
}

// ── The components ────────────────────────────────────────────────────────────────────────────────

// The down page arrow stands at the foot of the screen, saying the DMG screen is below, whatever the
// settings; there is no up arrow.
TEST(DisplaySettingsScreen, TheDownArrowStandsAtTheFoot) {
    for (const Settings& s : {Settings{.shadeRamp = kPlayerRamp},
                              Settings{.fullscreen = true,
                                       .shadeRamp  = kPlayerRamp,
                                       .scaling    = kirpich::FullscreenScaling::INTEGER}}) {
        const auto content = contentOf(draw(s));
        const auto down    = named(content, "display-down");
        ASSERT_TRUE(down.has_value());
        EXPECT_EQ(down->x, 80);
        EXPECT_EQ(down->y, 128);
        EXPECT_EQ(down->rotation, retropp::Rotation::Rot90);
        EXPECT_EQ(down->z, 100);
        EXPECT_FALSE(named(content, "display-up"));

        // It is the shared page arrow, sprite for sprite.
        const kirpich::render::Sprites expected =
            kirpich::render::PageArrows("display", false, true, kAtlas, kPlayerRamp);
        ASSERT_EQ(expected.size(), 1u);
        EXPECT_EQ(down->tile, expected.front().tile);
        EXPECT_EQ(down->atlas, expected.front().atlas);
        EXPECT_EQ(down->palette, expected.front().palette);
        EXPECT_EQ(down->x, expected.front().x);
        EXPECT_EQ(down->y, expected.front().y);
    }
}

TEST(DisplaySettingsScreen, TheScreenIsABackdropAndItsContent) {
    const kirpich::render::Layers layers = draw(Settings{.shadeRamp = kPlayerRamp});

    ASSERT_EQ(layers.size(), 2u) << "a backdrop of tiles, and everything else over it";
    EXPECT_EQ(layers[0].z, 0);
    EXPECT_LT(layers[0].z, layers[1].z) << "the content draws over the backdrop";
    EXPECT_TRUE(std::holds_alternative<retropp::TileContent>(layers[0].content));
    EXPECT_TRUE(std::holds_alternative<retropp::SpriteContent>(layers[1].content));
}

// The heading, the labels and the values stand on the first settings page's own cells, so the screen
// reads as that page does.
TEST(DisplaySettingsScreen, TheTextStandsOnTheSettingsPagesCells) {
    const kirpich::render::Layers layers =
        draw(Settings{.fullscreen = false, .windowScale = 4, .shadeRamp = kPlayerRamp});
    const auto content = contentOf(layers);

    expectText(content, "display", kHeadingX, kHeadingY);
    expectText(content, "fullscreen", kLabelX, kFirstLineY);
    expectText(content, kirpich::kWindowIsTheScreen ? "on" : "off", kValueX, kFirstLineY);
    expectText(content, "wndw size", kLabelX, kSecondLineY);
    expectText(content, "4x", kValueX, kSecondLineY);
    expectText(content, "scaling", kLabelX, kThirdLineY);
    expectText(content, "fit", kWideValueX, kThirdLineY);
    expectText(content, "aspect", kLabelX, kFourthLineY);
    expectText(content, "square", kWideValueX, kFourthLineY);

    EXPECT_EQ(layout::kHeadingX, kHeadingX);
    EXPECT_EQ(layout::kHeadingY, kHeadingY);
}

// An arrow stands where the value can still move and nowhere else: fullscreen off has only its right
// arrow, on only its left; the size has both between its ends and loses one at each end. The left
// arrow is the selector flipped.
TEST(DisplaySettingsScreen, ArrowsStandOnlyWhereTheValueCanMove) {
    const auto selector = kirpich::render::resolveSpriteTile(
        kirpich::render::kSelectorTile, kirpich::TileSheet::COPYRIGHT_TITLE, false, kAtlas,
        kPlayerRamp);

    const auto arrows = [](const Settings& s, std::string_view label) {
        const auto content = contentOf(draw(s));
        return std::pair{named(content, std::string{label} + "-left"),
                         named(content, std::string{label} + "-right")};
    };

    auto [left, right] = arrows(Settings{.fullscreen = false, .shadeRamp = kPlayerRamp}, "fullscreen");
    if (kirpich::kWindowIsTheScreen) {
        // The Fullscreen and Wndw Size rows are locked where the window is the screen: no arrows, whatever
        // the document holds.
        EXPECT_FALSE(left);
        EXPECT_FALSE(right);
        for (const Settings& held : {Settings{.fullscreen = true, .shadeRamp = kPlayerRamp},
                                     Settings{.windowScale = kirpich::kMinWindowScale, .shadeRamp = kPlayerRamp},
                                     Settings{.windowScale = kirpich::kMaxWindowScale, .shadeRamp = kPlayerRamp}}) {
            for (const std::string_view row : {std::string_view{"fullscreen"}, std::string_view{"wndw size"}}) {
                std::tie(left, right) = arrows(held, row);
                EXPECT_FALSE(left) << row;
                EXPECT_FALSE(right) << row;
            }
        }
    } else {
    EXPECT_FALSE(left) << "off cannot go further off";
    ASSERT_TRUE(right);
    EXPECT_EQ(right->tile, selector.cell);
    EXPECT_EQ(right->x, kRightArrowX);
    EXPECT_EQ(right->y, kFirstLineY);
    EXPECT_FALSE(right->flipX);

    std::tie(left, right) = arrows(Settings{.fullscreen = true, .shadeRamp = kPlayerRamp}, "fullscreen");
    ASSERT_TRUE(left);
    EXPECT_FALSE(right) << "on cannot go further on";
    EXPECT_EQ(left->tile, selector.cell);
    EXPECT_EQ(left->x, kLeftArrowX);
    EXPECT_TRUE(left->flipX) << "the left arrow is the selector flipped, not a second tile";

    std::tie(left, right) =
        arrows(Settings{.windowScale = kirpich::kMinWindowScale, .shadeRamp = kPlayerRamp}, "wndw size");
    EXPECT_FALSE(left);
    EXPECT_TRUE(right);

    std::tie(left, right) =
        arrows(Settings{.windowScale = kirpich::kMaxWindowScale, .shadeRamp = kPlayerRamp}, "wndw size");
    EXPECT_TRUE(left);
    EXPECT_FALSE(right);

    std::tie(left, right) = arrows(
        Settings{.windowScale = kirpich::kMinWindowScale + 1, .shadeRamp = kPlayerRamp}, "wndw size");
    EXPECT_TRUE(left);
    EXPECT_TRUE(right);
    }

    // The wide rows: the left arrow on column 10, the right arrow on the same column as every other
    // row's.
    using kirpich::FullscreenAspect;
    using kirpich::FullscreenScaling;
    for (const auto& [label, y] : {std::pair{std::string_view{"scaling"}, kThirdLineY}, std::pair{std::string_view{"aspect"}, kFourthLineY}}) {
        const bool scalingRow = label == "scaling";
        // Fullscreen, where the scaling row is open.
        const Settings first =
            scalingRow ? Settings{.fullscreen = true,
                                  .shadeRamp  = kPlayerRamp,
                                  .scaling    = FullscreenScaling::FIT}
                       : Settings{.shadeRamp = kPlayerRamp, .aspect = FullscreenAspect::SQUARE};
        const Settings second =
            scalingRow ? Settings{.fullscreen = true,
                                  .shadeRamp  = kPlayerRamp,
                                  .scaling    = FullscreenScaling::INTEGER}
                       : Settings{.shadeRamp = kPlayerRamp, .aspect = FullscreenAspect::WIDE};

        std::tie(left, right) = arrows(first, label);
        EXPECT_FALSE(left) << label << ": the first value cannot go further left";
        ASSERT_TRUE(right) << label;
        EXPECT_EQ(right->tile, selector.cell);
        EXPECT_EQ(right->x, kRightArrowX) << label;
        EXPECT_EQ(right->y, y);
        EXPECT_FALSE(right->flipX);

        std::tie(left, right) = arrows(second, label);
        ASSERT_TRUE(left) << label;
        EXPECT_FALSE(right) << label << ": the second value cannot go further right";
        EXPECT_EQ(left->tile, selector.cell);
        EXPECT_EQ(left->x, kWideLeftArrowX) << label;
        EXPECT_EQ(left->y, y);
        EXPECT_TRUE(left->flipX);
    }
}

// The values are read from the settings the screen is handed each frame, so a change made from
// outside the screen - the fullscreen shortcut - is what the screen shows.
TEST(DisplaySettingsScreen, TheScreenDrawsTheSettingsItIsHanded) {
    Settings s{.fullscreen = false, .shadeRamp = kPlayerRamp};
    expectText(contentOf(draw(s)), kirpich::kWindowIsTheScreen ? "on" : "off", kValueX, kFirstLineY);

    s.fullscreen = true;
    expectText(contentOf(draw(s)), "on", kValueX, kFirstLineY);

    s.scaling = kirpich::FullscreenScaling::INTEGER;
    expectText(contentOf(draw(s)), "integer", kWideValueX, kThirdLineY);

    s.scaling = kirpich::FullscreenScaling::FIT;
    s.aspect  = kirpich::FullscreenAspect::WIDE;
    expectText(contentOf(draw(s)), "wide", kWideValueX, kFourthLineY);
}

// The screen is drawn in the palette the game is drawn in: the custom set while a custom palette is in
// use, the chosen ramp's otherwise.
TEST(DisplaySettingsScreen, TheScreenDrawsThroughThePaletteInUse) {
    const auto check = [](const Settings& s, const kirpich::render::RampPalettes& set,
                          const char* what) {
        const auto layers   = draw(s);
        const auto& backdrop = std::get<retropp::TileContent>(layers[0].content).cells;
        ASSERT_FALSE(backdrop.empty()) << what;
        EXPECT_EQ(backdrop[0].palette, set.content) << what << ": the backdrop";
        for (const retropp::Sprite& sprite : contentOf(layers)) {
            if (sprite.key.value.starts_with("glyph-")) {
                // A locked row's glyphs are faded through the same set's dim palette.
                EXPECT_TRUE(sprite.palette == set.fontSprite || sprite.palette == set.fontSpriteDim)
                    << what << ": " << sprite.key.value;
            } else {
                EXPECT_EQ(sprite.palette, set.sprite0) << what << ": " << sprite.key.value;
            }
        }
    };
    check(Settings{.shadeRamp = kPlayerRamp, .customPalette = true}, kAtlas.custom, "custom in use");
    check(Settings{.shadeRamp = kPlayerRamp}, kAtlas.palettes[kPlayerRamp], "the ramp");
}

// The cursor is a hyphen on column 1 of the row it is on, and it is gone while the blink is off.
TEST(DisplaySettingsScreen, TheCursorMarksItsRowAndIsGoneWithTheBlinkOff) {
    const Settings s{.shadeRamp = kPlayerRamp};
    const auto     hyphen = kirpich::render::Glyphs("-", kCursorX, kFirstLineY, 8, kAtlas,
                                                    kPlayerRamp)
                            .front()
                            .tile;

    const auto cursorAt = [](const kirpich::render::Layers& layers, int y) {
        return named(contentOf(layers), "glyph-" + std::to_string(kCursorX) + "-" + std::to_string(y));
    };

    auto on = draw(s, DisplaySettingsRow::FULLSCREEN, true);
    ASSERT_TRUE(cursorAt(on, kFirstLineY));
    EXPECT_EQ(cursorAt(on, kFirstLineY)->tile, hyphen);
    EXPECT_FALSE(cursorAt(on, kSecondLineY));

    on = draw(s, DisplaySettingsRow::WINDOW_SCALE, true);
    EXPECT_FALSE(cursorAt(on, kFirstLineY));
    EXPECT_TRUE(cursorAt(on, kSecondLineY));

    on = draw(s, DisplaySettingsRow::SCALING, true);
    EXPECT_FALSE(cursorAt(on, kSecondLineY));
    EXPECT_TRUE(cursorAt(on, kThirdLineY));
    EXPECT_FALSE(cursorAt(on, kFourthLineY));

    on = draw(s, DisplaySettingsRow::ASPECT, true);
    EXPECT_FALSE(cursorAt(on, kThirdLineY));
    EXPECT_TRUE(cursorAt(on, kFourthLineY));

    const auto off = draw(s, DisplaySettingsRow::ASPECT, false);
    EXPECT_FALSE(cursorAt(off, kFirstLineY));
    EXPECT_FALSE(cursorAt(off, kSecondLineY));
    EXPECT_FALSE(cursorAt(off, kThirdLineY));
    EXPECT_FALSE(cursorAt(off, kFourthLineY));
}

// Within one frame no two objects share a name, which is what the renderer requires.
TEST(DisplaySettingsScreen, NoTwoObjectsInAFrameShareAName) {
    using kirpich::FullscreenAspect;
    using kirpich::FullscreenScaling;
    for (const bool fullscreen : {false, true}) {
        for (const FullscreenScaling scaling : {FullscreenScaling::FIT, FullscreenScaling::INTEGER}) {
            for (const FullscreenAspect aspect :
                 {FullscreenAspect::SQUARE, FullscreenAspect::WIDE}) {
                for (const DisplaySettingsRow row :
                     {DisplaySettingsRow::FULLSCREEN, DisplaySettingsRow::WINDOW_SCALE,
                      DisplaySettingsRow::SCALING, DisplaySettingsRow::ASPECT}) {
                    const auto layers = draw(Settings{.fullscreen  = fullscreen,
                                                      .windowScale = kirpich::kMinWindowScale + 1,
                                                      .shadeRamp   = kPlayerRamp,
                                                      .scaling     = scaling,
                                                      .aspect      = aspect},
                                             row, true);
                    std::vector<std::string> keys;
                    for (const retropp::Sprite& s : contentOf(layers)) {
                        keys.push_back(s.key.value);
                    }
                    for (std::size_t i = 0; i < keys.size(); ++i) {
                        for (std::size_t j = i + 1; j < keys.size(); ++j) {
                            EXPECT_NE(keys[i], keys[j]) << "two objects are named " << keys[i];
                        }
                    }
                }
            }
        }
    }
}

// ── The mouse ─────────────────────────────────────────────────────────────────────────────────────

namespace {

// One frame of the screen with the mouse doing `mouse` and nothing pressed.
void mouseFrame(GameContext& game, const SettingsWiring& wiring, kirpich::systems::PointerState mouse) {
    press(game, {});
    game.joypad.pointer = mouse;
    kirpich::systems::displaySettingsScreen(game, wiring);
}

kirpich::systems::PointerState moveTo(int x, int y) {
    return {.cursor = {x, y}, .onScreen = true, .moved = true};
}

kirpich::systems::PointerState clickAt(int x, int y) {
    return {.cursor = {x, y}, .onScreen = true, .moved = true, .clicked = true};
}

}  // namespace

// The back arrow is drawn while the mouse is over the picture and not otherwise; the screen finds the mouse as it
// opens, unless it is at the corner a mouse that has never moved reports, and from its first move after.
TEST(DisplaySettingsScreen, TheBackArrowIsDrawnWhileTheMouseIsHere) {
    const Settings s{.shadeRamp = kPlayerRamp};
    EXPECT_FALSE(named(contentOf(kirpich::render::DisplaySettingsScreen({}, s, false, true, kAtlas)), "back-button"));
    EXPECT_TRUE(named(contentOf(kirpich::render::DisplaySettingsScreen({.mouseHere = true}, s, false, true, kAtlas)),
                      "back-button"));

    Probe       probe;
    const auto  wiring = probe.wiring();
    GameContext game   = openDisplay(wiring);
    EXPECT_EQ(game.displaySettings.mouseHere, kirpich::kFingerIsThePointer) << "a mouse that has never moved";

    game.joypad.pointer = moveTo(60, 100);
    kirpich::systems::openDisplaySettings(game);
    EXPECT_TRUE(game.displaySettings.mouseHere) << "a mouse already over the picture";

    game.joypad.pointer = {};
    kirpich::systems::openDisplaySettings(game);
    ASSERT_EQ(game.displaySettings.mouseHere, kirpich::kFingerIsThePointer);
    mouseFrame(game, wiring, moveTo(60, 20));
    EXPECT_TRUE(game.displaySettings.mouseHere) << "its first move";
    mouseFrame(game, wiring, {.cursor = {60, 20}, .onScreen = false});
    EXPECT_EQ(game.displaySettings.mouseHere, kirpich::kFingerIsThePointer) << "off the picture";
}

// The back arrow and the right button each go back to the settings screen on its Display row, as B does.
TEST(DisplaySettingsScreen, TheMouseGoesBackByTheBackArrowOrTheRightButton) {
    Probe      probe;
    const auto wiring = probe.wiring();
    for (const kirpich::systems::PointerState mouse :
         {clickAt(6, 6), kirpich::systems::PointerState{.cursor = {100, 100}, .onScreen = true, .rightClicked = true}}) {
        GameContext game = openDisplay(wiring);
        walkTo(game, wiring, DisplaySettingsRow::SCALING);
        mouseFrame(game, wiring, mouse);
        EXPECT_EQ(game.flow.gameState, GameState::SETTINGS) << mouse.cursor.x;
        EXPECT_EQ(game.screens.settingsRow, SettingsRow::DISPLAY);
        EXPECT_EQ(game.audioCues.square, kirpich::SquareSfxId::CHANGE_SCREEN);
    }
    EXPECT_EQ(probe.applied, 0);
}

// Moving the mouse onto a row puts the cursor there, shown, and changes nothing. A row holds its whole pitch, the line
// above its own to the line below, so the rows touch; nothing above the first's or below the last's.
TEST(DisplaySettingsScreen, TheMouseMovesTheCursorOntoARow) {
    Probe       probe;
    const auto  wiring = probe.wiring();
    GameContext game   = openDisplay(wiring);
    mouseFrame(game, wiring, moveTo(30, kThirdLineY - 8));
    EXPECT_EQ(game.displaySettings.row, DisplaySettingsRow::SCALING);
    EXPECT_TRUE(game.screens.cursorVisible);
    mouseFrame(game, wiring, moveTo(150, kSecondLineY + 15));
    EXPECT_EQ(game.displaySettings.row, DisplaySettingsRow::WINDOW_SCALE);
    mouseFrame(game, wiring, moveTo(0, kFourthLineY + 15));
    EXPECT_EQ(game.displaySettings.row, DisplaySettingsRow::ASPECT);
    mouseFrame(game, wiring, moveTo(30, kFirstLineY - 9));
    EXPECT_EQ(game.displaySettings.row, DisplaySettingsRow::ASPECT) << "above the first row's band";
    mouseFrame(game, wiring, moveTo(30, kFourthLineY + 16));
    EXPECT_EQ(game.displaySettings.row, DisplaySettingsRow::ASPECT) << "below the last row's band";
    EXPECT_EQ(probe.applied, 0);
}

// A click on a row's words cycles it to its next option, from the last back to the first; a click on one of its
// arrows steps it that way, and on the arrow's column at the end of the range does nothing. Where the window is the
// screen the Fullscreen and Wndw Size rows are locked, and a click on either changes nothing.
TEST(DisplaySettingsScreen, AClickOnTheWordsCyclesTheRowAndAnArrowStepsIt) {
    Probe       probe;
    const auto  wiring = probe.wiring();
    GameContext game   = openDisplay(wiring);

    if (kirpich::kWindowIsTheScreen) {
        for (const int y : {kFirstLineY, kSecondLineY}) {
            for (const int x : {kLabelX, kValueX, kLeftArrowX, kRightArrowX}) {
                mouseFrame(game, wiring, clickAt(x, y));
                EXPECT_FALSE(probe.settings.fullscreen) << x << "," << y;
                EXPECT_EQ(probe.settings.windowScale, kirpich::kDefaultWindowScale) << x << "," << y;
                EXPECT_EQ(game.audioCues.square, kirpich::SquareSfxId::NONE) << x << "," << y;
            }
        }
        EXPECT_EQ(probe.applied, 0);
    } else {
    mouseFrame(game, wiring, clickAt(kLabelX, kFirstLineY));
    EXPECT_TRUE(probe.settings.fullscreen);
    EXPECT_EQ(game.audioCues.square, kirpich::SquareSfxId::TINK);
    mouseFrame(game, wiring, clickAt(kValueX, kFirstLineY + 7));
    EXPECT_FALSE(probe.settings.fullscreen) << "from on, the last, back to off";
    EXPECT_EQ(probe.applied, 2);

    mouseFrame(game, wiring, clickAt(kRightArrowX, kSecondLineY));
    EXPECT_EQ(game.displaySettings.row, DisplaySettingsRow::WINDOW_SCALE);
    EXPECT_EQ(probe.settings.windowScale, kirpich::kDefaultWindowScale + 1) << "the right arrow steps up";
    mouseFrame(game, wiring, clickAt(kLeftArrowX, kSecondLineY));
    EXPECT_EQ(probe.settings.windowScale, kirpich::kDefaultWindowScale) << "the left arrow steps down";

    probe.settings.windowScale = kirpich::kMaxWindowScale;
    const int applied          = probe.applied;
    mouseFrame(game, wiring, clickAt(kRightArrowX + 4, kSecondLineY));
    EXPECT_EQ(probe.settings.windowScale, kirpich::kMaxWindowScale) << "the right arrow at the last is its end stop";
    EXPECT_EQ(probe.applied, applied);
    EXPECT_EQ(game.audioCues.square, kirpich::SquareSfxId::NONE);
    mouseFrame(game, wiring, clickAt(kValueX, kSecondLineY));
    EXPECT_EQ(probe.settings.windowScale, kirpich::kMinWindowScale) << "the words, round to the first";
    }

    probe.settings.fullscreen = true;  // the scaling opens fullscreen
    mouseFrame(game, wiring, clickAt(kWideValueX, kThirdLineY));
    EXPECT_EQ(game.displaySettings.row, DisplaySettingsRow::SCALING);
    EXPECT_EQ(probe.settings.scaling, kirpich::FullscreenScaling::INTEGER);
    mouseFrame(game, wiring, clickAt(kWideLeftArrowX, kThirdLineY));
    EXPECT_EQ(probe.settings.scaling, kirpich::FullscreenScaling::FIT) << "the wide row's left arrow";
}

// A click on a locked row puts the cursor there and changes nothing, cueing nothing.
TEST(DisplaySettingsScreen, AClickOnALockedRowChangesNothing) {
    Probe probe;
    probe.settings.fullscreen = true;  // the size is locked
    const auto  wiring        = probe.wiring();
    GameContext game          = openDisplay(wiring);
    for (const int x : {kLabelX, kValueX, kLeftArrowX, kRightArrowX}) {
        mouseFrame(game, wiring, clickAt(x, kSecondLineY));
        EXPECT_EQ(game.displaySettings.row, DisplaySettingsRow::WINDOW_SCALE);
        EXPECT_EQ(probe.settings.windowScale, kirpich::kDefaultWindowScale) << x;
        EXPECT_EQ(game.audioCues.square, kirpich::SquareSfxId::NONE) << x;
    }
    EXPECT_EQ(probe.applied, 0);
}

// A click on the down arrow opens the DMG screen, as Down on the last row does; a click where an up arrow would stand
// does nothing, since the screen draws none.
TEST(DisplaySettingsScreen, AClickOnTheDownArrowOpensTheDmgScreen) {
    Probe       probe;
    const auto  wiring = probe.wiring();
    GameContext game   = openDisplay(wiring);

    mouseFrame(game, wiring, clickAt(kirpich::render::kPageArrowX + 2, kirpich::render::kPageUpArrowY + 2));
    EXPECT_EQ(game.flow.gameState, GameState::DISPLAY_SETTINGS);
    EXPECT_EQ(game.displaySettings.row, DisplaySettingsRow::FULLSCREEN);
    EXPECT_EQ(game.audioCues.square, kirpich::SquareSfxId::NONE);

    mouseFrame(game, wiring, clickAt(kirpich::render::kPageArrowX + 2, kirpich::render::kPageDownArrowY + 2));
    EXPECT_EQ(game.flow.gameState, GameState::DMG_SCREEN);
    EXPECT_EQ(game.audioCues.square, kirpich::SquareSfxId::CHANGE_SCREEN);
    EXPECT_EQ(probe.applied, 0);
}
