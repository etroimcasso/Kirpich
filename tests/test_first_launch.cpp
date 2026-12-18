// The first-launch screen - behavioral tests over the presets (src/state/settings_preset.h), the screen's
// logic (src/render/screens/first_launch/first_launch.h), its picture (src/render/screens/first_launch/
// screen.h), and the question mark it draws (src/render/glyph_extras.h).
//
// The logic reaches the settings only through its wiring, so every case drives the handler with settings of
// its own and records what apply and save were handed. The picture is a pure function over the screen's
// state, so the atlas is a plain value with distinguishable handles. The store cases run on a SaveStore
// rooted at a temporary directory.

#include <gtest/gtest.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <initializer_list>
#include <optional>
#include <span>
#include <string_view>
#include <variant>
#include <vector>

#include <kirpich/action.h>
#include <kirpich/game_state.h>

#include "data/sfx.h"
#include "render/components/glyphs.h"
#include "render/components/notice_lines.h"
#include "render/glyph_extras.h"
#include "render/screens/first_launch/first_launch.h"
#include "render/screens/first_launch/layout.h"
#include "render/screens/first_launch/screen.h"
#include "render/tile_atlas.h"
#include "retropp/input.h"
#include "retropp/save_store.h"
#include "state/settings.h"
#include "state/settings_preset.h"
#include "state/stats_persistence.h"
#include "systems/game_context.h"
#include "systems/game_state_dispatcher.h"
#include "systems/settings_screen.h"

namespace {

namespace sys    = kirpich::systems;
namespace layout = kirpich::render::first_launch;
using kirpich::Action;
using kirpich::DmgEnabled;
using kirpich::GameState;
using kirpich::Settings;
using kirpich::SettingsPreset;
using kirpich::SquareSfxId;
using kirpich::render::Glyphs;
using sys::GameContext;

// Settings far from the defaults in everything a preset leaves alone.
Settings lived() {
    return Settings{
        .fullscreen      = true,
        .windowScale     = 2,
        .shadeRamp       = 5,
        .customPalette   = true,
        .paletteRotation = kirpich::PaletteRotation::RAINBOW,
        .scaling         = kirpich::FullscreenScaling::INTEGER,
        .aspect          = kirpich::FullscreenAspect::WIDE,
        .dmg             = {.enabled  = DmgEnabled::CUSTOM,
                            .custom   = {.tint = false, .ghost = true, .grid = false, .shadow = true,
                                         .texture = false},
                            .contrast = 7},
    };
}

// The player's settings, and every value the wiring was asked to apply and to save.
struct Player {
    Settings              settings;
    std::vector<Settings> applied;
    std::vector<Settings> saved;

    sys::SettingsWiring wiring() {
        return {.settings = &settings,
                .apply    = [this](const Settings& s) { applied.push_back(s); },
                .save     = [this](const Settings& s) { saved.push_back(s); }};
    }
};

retropp::ActionSet actionSet(std::initializer_list<Action> as) {
    retropp::ActionSet s;
    for (const Action a : as) s.set(retropp::actionId(a), true);
    return s;
}

// One frame of the screen, with `as` newly pressed (and held) and the mouse as given, which is off the
// picture unless it is.
void frame(GameContext& game, const sys::SettingsWiring& w, std::initializer_list<Action> as = {},
           sys::PointerState mouse = {}) {
    game.joypad.pointer = mouse;
    game.joypad.pressed = actionSet(as);
    game.joypad.held    = actionSet(as);
    game.audioCues      = sys::AudioCues{};
    sys::firstLaunchScreen(game, w);
}

GameContext opened() {
    GameContext game;
    sys::openFirstLaunch(game);
    return game;
}

// The mouse over the middle of `choice`'s words, moved there this frame and clicked when `click`.
sys::PointerState over(SettingsPreset choice, bool click) {
    return {.cursor   = {layout::kChoiceX + 4, layout::choiceY(choice) + 4},
            .onScreen = true,
            .moved    = true,
            .clicked  = click};
}

// ── The pictures' atlas ─────────────────────────────────────────────────────────────────────────

constexpr std::uint8_t kRamp = 3;

kirpich::render::TileAtlas makeAtlas() {
    kirpich::render::TileAtlas atlas{
        .font             = static_cast<retropp::AtlasId>(11),
        .copyrightTitle   = static_cast<retropp::AtlasId>(22),
        .gameplay         = static_cast<retropp::AtlasId>(33),
        .multiplayerBuran = static_cast<retropp::AtlasId>(44),
    };
    atlas.glyphExtras = static_cast<retropp::AtlasId>(55);
    for (std::size_t ramp = 0; ramp < kirpich::render::kShadeRampCount; ++ramp) {
        auto&      set = atlas.palettes[ramp];
        const auto id  = [ramp](int kind) { return static_cast<retropp::PaletteId>(1000 * kind + ramp); };
        set.font               = id(1);
        set.content            = id(2);
        set.fontSprite         = id(4);
        set.sprite0            = id(5);
        set.fontSpriteDim      = id(7);
        set.fontSpriteSelected = id(9);
    }
    return atlas;
}

const kirpich::render::TileAtlas kAtlas = makeAtlas();

std::vector<retropp::Sprite> contentOf(const kirpich::FirstLaunchState& ui, bool blinkOn) {
    const auto layers  = kirpich::render::FirstLaunchScreen(ui, blinkOn, kAtlas, kRamp);
    const auto sprites = std::get<retropp::SpriteContent>(layers.at(1).content).sprites;
    return {sprites.begin(), sprites.end()};
}

bool drawn(std::span<const retropp::Sprite> content, const kirpich::render::Sprites& expected) {
    return !expected.empty() &&
           std::all_of(expected.begin(), expected.end(), [&](const retropp::Sprite& want) {
               return std::any_of(content.begin(), content.end(), [&](const retropp::Sprite& got) {
                   return got.key.value == want.key.value && got.tile == want.tile &&
                          got.atlas == want.atlas && got.palette == want.palette && got.x == want.x &&
                          got.y == want.y;
               });
           });
}

}  // namespace

// ── The presets ─────────────────────────────────────────────────────────────────────────────────

TEST(FirstLaunch, PuristSwitchesEveryEnhancementOffAndDrawsTheWholeDmgLook) {
    Settings s = lived();
    s.ghostPiece = s.newModes = s.fixAudio = s.showStats = s.nameDigits = true;
    kirpich::applySettingsPreset(s, SettingsPreset::PURIST);
    EXPECT_FALSE(s.ghostPiece);
    EXPECT_FALSE(s.newModes);
    EXPECT_FALSE(s.fixAudio);
    EXPECT_FALSE(s.showStats);
    EXPECT_FALSE(s.nameDigits);
    EXPECT_EQ(s.dmg.enabled, DmgEnabled::ALL);
}

TEST(FirstLaunch, OriginalSwitchesEveryEnhancementAndTheDmgLookOff) {
    Settings s = lived();
    s.ghostPiece = s.newModes = s.fixAudio = s.showStats = s.nameDigits = true;
    kirpich::applySettingsPreset(s, SettingsPreset::ORIGINAL);
    EXPECT_FALSE(s.ghostPiece);
    EXPECT_FALSE(s.newModes);
    EXPECT_FALSE(s.fixAudio);
    EXPECT_FALSE(s.showStats);
    EXPECT_FALSE(s.nameDigits);
    EXPECT_EQ(s.dmg.enabled, DmgEnabled::OFF);
}

TEST(FirstLaunch, EnhancedSwitchesEveryEnhancementOnAndTheDmgLookOff) {
    Settings s = lived();
    kirpich::applySettingsPreset(s, SettingsPreset::ENHANCED);
    EXPECT_TRUE(s.ghostPiece);
    EXPECT_TRUE(s.newModes);
    EXPECT_TRUE(s.fixAudio);
    EXPECT_TRUE(s.showStats);
    EXPECT_TRUE(s.nameDigits);
    EXPECT_EQ(s.dmg.enabled, DmgEnabled::OFF);
}

// A preset touches the five enhancements and whether the DMG look is drawn, and nothing else: the window, the
// palette, the rotation, the fill and the DMG look's own parts and contrast keep what they had.
TEST(FirstLaunch, APresetLeavesEveryOtherSettingAlone) {
    for (const SettingsPreset preset :
         {SettingsPreset::PURIST, SettingsPreset::ORIGINAL, SettingsPreset::ENHANCED}) {
        Settings s = lived();
        kirpich::applySettingsPreset(s, preset);
        Settings expected     = lived();
        expected.ghostPiece   = s.ghostPiece;
        expected.newModes     = s.newModes;
        expected.fixAudio     = s.fixAudio;
        expected.showStats    = s.showStats;
        expected.nameDigits   = s.nameDigits;
        expected.dmg.enabled  = s.dmg.enabled;
        EXPECT_EQ(s, expected) << static_cast<int>(preset);
    }
}

// The defaults are the original preset's values, so a run that ends on the question loses nothing.
TEST(FirstLaunch, TheDefaultsAreTheOriginalPreset) {
    Settings s;
    kirpich::applySettingsPreset(s, SettingsPreset::ORIGINAL);
    EXPECT_EQ(s, Settings{});
}

// ── Which launch asks ───────────────────────────────────────────────────────────────────────────

TEST(FirstLaunch, OnlyAStoreWithNeitherSettingsNorStatisticsIsAFirstLaunch) {
    const std::filesystem::path root = std::filesystem::temp_directory_path() / "kirpich_first_launch";

    std::filesystem::remove_all(root);
    {
        const auto store = retropp::SaveStore::atPath(root);
        EXPECT_TRUE(sys::isFirstLaunch(store)) << "an empty store";
    }

    std::filesystem::remove_all(root);
    {
        auto store = retropp::SaveStore::atPath(root);
        ASSERT_TRUE(kirpich::saveSettings(Settings{}, store));
        EXPECT_FALSE(sys::isFirstLaunch(store)) << "the settings alone";
    }

    std::filesystem::remove_all(root);
    {
        auto store = retropp::SaveStore::atPath(root);
        ASSERT_TRUE(kirpich::saveStats(kirpich::StatsState{}, store));
        EXPECT_FALSE(sys::isFirstLaunch(store)) << "the statistics alone";
    }

    std::filesystem::remove_all(root);
}

// ── The screen's logic ──────────────────────────────────────────────────────────────────────────

TEST(FirstLaunch, TheScreenOpensOnOriginalWithItsCursorShown) {
    GameContext game;
    game.firstLaunch.choice = SettingsPreset::ENHANCED;
    sys::openFirstLaunch(game);
    EXPECT_EQ(game.flow.gameState, GameState::FIRST_LAUNCH);
    EXPECT_EQ(game.firstLaunch.choice, SettingsPreset::ORIGINAL);
    EXPECT_TRUE(game.screens.cursorVisible);
    EXPECT_EQ(game.flow.timer1, sys::kScreenBlinkFrames);
    EXPECT_EQ(game.audioCues.square, SquareSfxId::NONE) << "opening cues nothing";
}

TEST(FirstLaunch, UpAndDownWalkTheChoicesAndStopAtEitherEnd) {
    Player     player;
    const auto w    = player.wiring();
    GameContext game = opened();

    frame(game, w, {Action::MenuUp});
    EXPECT_EQ(game.firstLaunch.choice, SettingsPreset::PURIST);
    EXPECT_EQ(game.audioCues.square, SquareSfxId::TINK);
    frame(game, w, {Action::MenuUp});
    EXPECT_EQ(game.firstLaunch.choice, SettingsPreset::PURIST);
    EXPECT_EQ(game.audioCues.square, SquareSfxId::NONE) << "an end stop says nothing";

    frame(game, w, {Action::MenuDown});
    frame(game, w, {Action::MenuDown});
    EXPECT_EQ(game.firstLaunch.choice, SettingsPreset::ENHANCED);
    EXPECT_EQ(game.audioCues.square, SquareSfxId::TINK);
    frame(game, w, {Action::MenuDown});
    EXPECT_EQ(game.firstLaunch.choice, SettingsPreset::ENHANCED);
    EXPECT_EQ(game.audioCues.square, SquareSfxId::NONE);

    EXPECT_EQ(game.flow.gameState, GameState::FIRST_LAUNCH);
    EXPECT_TRUE(player.saved.empty()) << "moving the cursor saves nothing";
}

// A or Start applies the choice's preset, puts it into effect, saves it, and goes on to the copyright screen.
TEST(FirstLaunch, AOrStartAppliesTheChoiceAndGoesOnToTheCopyrightScreen) {
    for (const Action press : {Action::Confirm, Action::Start}) {
        for (const SettingsPreset choice :
             {SettingsPreset::PURIST, SettingsPreset::ORIGINAL, SettingsPreset::ENHANCED}) {
            Player player;
            player.settings = lived();
            const auto w    = player.wiring();
            GameContext game = opened();
            game.firstLaunch.choice = choice;

            frame(game, w, {press});

            Settings expected = lived();
            kirpich::applySettingsPreset(expected, choice);
            EXPECT_EQ(player.settings, expected);
            ASSERT_EQ(player.applied.size(), 1u);
            EXPECT_EQ(player.applied.front(), expected);
            ASSERT_EQ(player.saved.size(), 1u);
            EXPECT_EQ(player.saved.front(), expected);
            EXPECT_EQ(game.flow.gameState, GameState::INIT_COPYRIGHT);
            EXPECT_EQ(game.audioCues.square, SquareSfxId::CHANGE_SCREEN);
        }
    }
}

// A player who presses A without reading gets the original preset.
TEST(FirstLaunch, PressingAtOnceTakesOriginal) {
    Player player;
    player.settings.ghostPiece = true;
    const auto w    = player.wiring();
    GameContext game = opened();
    frame(game, w, {Action::Confirm});
    EXPECT_FALSE(player.settings.ghostPiece);
    EXPECT_EQ(player.settings.dmg.enabled, DmgEnabled::OFF);
}

TEST(FirstLaunch, BAndTheRightButtonDoNothing) {
    Player     player;
    const auto w    = player.wiring();
    GameContext game = opened();
    frame(game, w, {Action::Back});
    frame(game, w, {}, {.cursor = {80, 72}, .onScreen = true, .rightClicked = true});
    EXPECT_EQ(game.flow.gameState, GameState::FIRST_LAUNCH);
    EXPECT_EQ(game.firstLaunch.choice, SettingsPreset::ORIGINAL);
    EXPECT_TRUE(player.saved.empty());
}

TEST(FirstLaunch, TheMouseMovesTheCursorOntoAChoiceAndItsClickChoosesIt) {
    Player     player;
    const auto w    = player.wiring();
    GameContext game = opened();

    game.screens.cursorVisible = false;
    frame(game, w, {}, over(SettingsPreset::PURIST, false));
    EXPECT_EQ(game.firstLaunch.choice, SettingsPreset::PURIST);
    EXPECT_TRUE(game.screens.cursorVisible) << "shown at once";
    EXPECT_EQ(game.flow.gameState, GameState::FIRST_LAUNCH);

    frame(game, w, {}, over(SettingsPreset::ENHANCED, true));
    EXPECT_EQ(game.flow.gameState, GameState::INIT_COPYRIGHT);
    ASSERT_EQ(player.saved.size(), 1u);
    EXPECT_TRUE(player.saved.front().ghostPiece) << "enhanced was chosen";
}

TEST(FirstLaunch, AClickOnNoChoiceDoesNothing) {
    Player     player;
    const auto w    = player.wiring();
    GameContext game = opened();
    frame(game, w, {}, {.cursor = {80, layout::kStatementY}, .onScreen = true, .moved = true, .clicked = true});
    EXPECT_EQ(game.flow.gameState, GameState::FIRST_LAUNCH);
    EXPECT_EQ(game.firstLaunch.choice, SettingsPreset::ORIGINAL);
    EXPECT_TRUE(player.saved.empty());
}

TEST(FirstLaunch, EachChoiceIsAsHighAsItsPitchAndTheRowsMeet) {
    for (int i = 0; i < kirpich::kSettingsPresetCount; ++i) {
        const auto choice = static_cast<SettingsPreset>(i);
        const int  y      = layout::choiceY(choice);
        EXPECT_EQ(layout::choiceAt(0, y), choice);
        EXPECT_EQ(layout::choiceAt(layout::kScreenWidth - 1, y + 7), choice);
    }
    const int top = layout::choiceY(SettingsPreset::PURIST) - 1;
    EXPECT_EQ(layout::choiceAt(80, top), SettingsPreset::PURIST);
    EXPECT_EQ(layout::choiceAt(80, top - 1), std::nullopt);
    EXPECT_EQ(layout::choiceAt(80, top + layout::kChoicePitch), SettingsPreset::ORIGINAL);
    EXPECT_EQ(layout::choiceAt(-1, layout::kChoiceY), std::nullopt);
}

TEST(FirstLaunch, TheHandlerIsInstalledInItsSlot) {
    static_assert(static_cast<std::size_t>(GameState::FIRST_LAUNCH) < sys::kGameStateCount);
    Player                   player;
    sys::GameStateDispatcher dispatcher;
    sys::installFirstLaunch(dispatcher, player.wiring());
    GameContext game = opened();
    dispatcher.tick(game, actionSet({Action::Confirm}));
    EXPECT_EQ(game.flow.gameState, GameState::INIT_COPYRIGHT);
    EXPECT_EQ(player.saved.size(), 1u);
}

// ── The picture ─────────────────────────────────────────────────────────────────────────────────

TEST(FirstLaunch, TheWordsWrapToTheLinesTheLayoutLeavesThem) {
    const std::array statement{layout::kStatement};
    const std::array question{layout::kQuestion};
    EXPECT_EQ(kirpich::render::noticeLineCount(statement, layout::kLineWidth), layout::kStatementLines);
    EXPECT_EQ(kirpich::render::noticeLineCount(question, layout::kLineWidth), layout::kQuestionLines);
}

TEST(FirstLaunch, ThePictureDrawsTheWordsAndTheThreeChoices) {
    const auto content = contentOf(kirpich::FirstLaunchState{}, true);
    EXPECT_TRUE(drawn(content, Glyphs("kirpich provides the", 0, 16, 8, kAtlas, kRamp)));
    EXPECT_TRUE(drawn(content, Glyphs("enhancements.", 28, 48, 8, kAtlas, kRamp)));
    EXPECT_TRUE(drawn(content, Glyphs("how do you prefer", 12, 68, 8, kAtlas, kRamp)));
    EXPECT_TRUE(drawn(content, Glyphs("your game?", 40, 76, 8, kAtlas, kRamp)));
    EXPECT_TRUE(drawn(content, Glyphs("purist", 48, 100, 8, kAtlas, kRamp)));
    EXPECT_TRUE(drawn(content, Glyphs("original", 48, 111, 8, kAtlas, kRamp)));
    EXPECT_TRUE(drawn(content, Glyphs("enhanced", 48, 122, 8, kAtlas, kRamp)));
}

TEST(FirstLaunch, TheCursorStandsBeforeItsChoiceWhileTheBlinkIsOn) {
    kirpich::FirstLaunchState ui;
    EXPECT_TRUE(drawn(contentOf(ui, true), Glyphs("-", 32, 111, 8, kAtlas, kRamp)));
    ui.choice = SettingsPreset::PURIST;
    EXPECT_TRUE(drawn(contentOf(ui, true), Glyphs("-", 32, 100, 8, kAtlas, kRamp)));

    const auto off = contentOf(ui, false);
    EXPECT_FALSE(std::any_of(off.begin(), off.end(), [](const retropp::Sprite& s) {
        return s.x == layout::kCursorX && s.y == layout::choiceY(SettingsPreset::PURIST);
    }));
}

TEST(FirstLaunch, TheScreenIsUpOnlyInItsState) {
    EXPECT_TRUE(kirpich::render::firstLaunchShown(GameState::FIRST_LAUNCH));
    EXPECT_FALSE(kirpich::render::firstLaunchShown(GameState::INIT_COPYRIGHT));
    EXPECT_FALSE(kirpich::render::firstLaunchShown(GameState::COPYRIGHT_SCREEN));
}

// ── The question mark ───────────────────────────────────────────────────────────────────────────

TEST(FirstLaunch, AQuestionMarkDrawsFromTheExtrasSheet) {
    const auto mark = Glyphs("?", 8, 16, 8, kAtlas, kRamp);
    ASSERT_EQ(mark.size(), 1u);
    EXPECT_EQ(mark.front().atlas, kAtlas.glyphExtras);
    EXPECT_EQ(mark.front().tile, kirpich::render::kQuestionGlyphCell);
    EXPECT_EQ(mark.front().palette, kAtlas.palettes[kRamp].fontSprite);
}

// Its cell holds its art: ink at the top of the curve and on the dot, a hole beside them.
TEST(FirstLaunch, TheQuestionMarksCellHoldsItsArt) {
    const auto sheet = kirpich::render::glyphExtraSheet();
    const auto at    = [&sheet](int row, int col) {
        return sheet[static_cast<std::size_t>(row * kirpich::render::kGlyphExtraSheetWidth +
                                              kirpich::render::kQuestionGlyphCell * 8 + col)];
    };
    EXPECT_EQ(at(1, 2), 0) << "the curve's top";
    EXPECT_EQ(at(6, 3), 0) << "the dot";
    EXPECT_EQ(at(5, 3), 1) << "the gap above the dot";
    EXPECT_EQ(at(0, 0), 1);
}
