// The settings screen and its confirm — behavioral tests over src/systems/settings_screen.h and the
// screen's picture, src/render/screens/settings/screen.h.
//
// Device-free: the two handlers are pure logic over the game-state aggregate and the wiring's seams,
// and the picture is a pure function from that state to layers, read back with no renderer. These screens are the port's own, so every asserted value comes from the surface's stated
// contract rather than from tetris.asm — with two exceptions that do come from the cartridge and are
// asserted as such: the blink interval the selection screens use, and the title screen's own
// player-count laws, which the third item must leave alone.

#include <gtest/gtest.h>

#include <array>
#include <cstdint>
#include <initializer_list>
#include <string>
#include <string_view>
#include <utility>
#include <variant>

#include <kirpich/action.h>
#include <kirpich/char_tile.h>
#include <kirpich/game_state.h>

#include "render/components/back_button.h"
#include "render/components/glyphs.h"
#include "render/glyph_extras.h"
#include "render/palettes.h"
#include "render/screens/settings/layout.h"
#include "render/screens/settings/reset_confirm.h"
#include "render/screens/settings/screen.h"
#include "render/tile_atlas.h"
#include "retropp/input.h"
#include "state/demo_state.h"
#include "state/display_state.h"
#include "state/high_score_state.h"
#include "state/screen_ui_state.h"
#include "state/settings.h"
#include "systems/game_context.h"
#include "systems/game_state_dispatcher.h"
#include "systems/enhancement_screens.h"
#include "systems/gameplay.h"
#include "systems/input.h"
#include "systems/picture.h"
#include "systems/settings_screen.h"
#include "systems/title_screens.h"
#include "state/platform.h"

namespace {

using kirpich::BackgroundMap;
using kirpich::CharTile;
using kirpich::ScreenUiState;
using kirpich::DisplayedMap;
using kirpich::GameState;
using kirpich::HighScoreState;
using kirpich::Action;
using kirpich::Settings;
using kirpich::SettingsRow;
using kirpich::systems::GameContext;
using kirpich::systems::GameStateDispatcher;
using kirpich::systems::PointerState;
using kirpich::systems::SettingsWiring;
using kirpich::render::Sprites;
using kirpich::render::TileAtlas;
using kirpich::render::kShadeRampCount;
namespace layout = kirpich::render::settings_screen;

// Where the screen draws, in pixels, pinned here so a move shows up as a test change rather than silently.
constexpr int kTitleY        = 16;  // the heading row, line 2
constexpr int kSettingsX     = 40;  // "settings 1" - ten cells, centered in twenty
constexpr int kEnhancementsX = 24;  // "enhancements 1" - fourteen cells
constexpr int kFirstY        = 40;  // a page's first row, line 5
constexpr int kSecondY       = 64;  // its second, line 8
constexpr int kThirdY        = 88;  // its third, line 11
constexpr int kFourthY       = 112; // its fourth, line 14
constexpr int kLabelX        = 24;  // column 3
constexpr int kCursorX       = 8;   // column 1
constexpr int kValueX        = 120; // column 15, where a value would start
constexpr int kLeftArrowX    = 104; // column 13
constexpr int kRightArrowX   = 152; // column 19
constexpr int kPageArrowX    = 80;  // column 10
constexpr int kPageUpY       = 8;   // line 1, above the heading
constexpr int kPageDownY     = 128; // line 16
constexpr int kScreenRows    = 18;
constexpr int kScreenCols    = 20;

// The confirm's lines and its answers' columns, in pixels.
constexpr int kConfirmTitleY  = 16;
constexpr int kConfirmFirstY  = 40;
constexpr int kConfirmSecondY = 56;
constexpr int kConfirmAnswerY = 88;
constexpr int kNoX            = 48;
constexpr int kYesX           = 96;

// The interval the game's own selection screens blink their cursors on (tetris.asm:3597-3608).
constexpr std::uint8_t kBlinkFrames = 16;

// The handles the test atlas gives its sheets and palettes: recognizable, so a wrong sheet or palette is
// loud, and the plain font told apart from the dimmed.
TileAtlas markedAtlas() {
    TileAtlas atlas;
    atlas.copyrightTitle = static_cast<retropp::AtlasId>(22);
    atlas.glyphExtras    = static_cast<retropp::AtlasId>(55);
    for (std::size_t ramp = 0; ramp < kShadeRampCount; ++ramp) {
        atlas.palettes[ramp].sprite0       = static_cast<retropp::PaletteId>(70 + ramp);
        atlas.palettes[ramp].fontSprite    = static_cast<retropp::PaletteId>(100 + ramp);
        atlas.palettes[ramp].fontSpriteDim = static_cast<retropp::PaletteId>(300 + ramp);
    }
    return atlas;
}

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
}

// The wiring plus the counts its seams record, so a test can ask what fired.
struct Probe {
    Settings settings{};
    Settings lastApplied{};
    int      applied           = 0;
    int      saved             = 0;
    int      savedScores       = 0;
    int      savedStats        = 0;
    int      savedAchievements = 0;

    SettingsWiring wiring() {
        return SettingsWiring{
            .settings = &settings,
            .apply    = [this](const Settings& s) { ++applied; lastApplied = s; },
            .save     = [this](const Settings&) { ++saved; },
            .saveScores = [this](const HighScoreState&) { ++savedScores; },
            .saveStats  = [this](const kirpich::StatsState&) { ++savedStats; },
            .saveAchievements =
                [this](const kirpich::AchievementState&) { ++savedAchievements; },
            // A controller is connected, so the Controls row opens its screen on every platform - where the
            // window is the screen it waits for one (controlsRowLocked).
            .padConnected = [] { return true; },
        };
    }
};

// A context sitting on the settings screen, opened from `from`.
void openFrom(GameContext& game, const SettingsWiring&, GameState from) {
    game.flow.gameState = from;
    kirpich::systems::openSettings(game);
}

// What the settings screen draws for `game`, with `settings` behind it: its content layer's sprites. The cursor
// blinks as the game's blink phase says, and the ghost row locks as the screen's place over a round says.
Sprites drawn(const GameContext& game, const Settings& settings, const TileAtlas& atlas = markedAtlas(),
              std::uint8_t ramp = 0) {
    const auto layers = kirpich::render::SettingsScreen(game.screens, settings,
                                                        kirpich::systems::settingsOverTwoPlayerRound(game),
                                                        /*controlsLocked=*/false, game.screens.cursorVisible, atlas,
                                                        ramp);
    const auto sprites = std::get<retropp::SpriteContent>(layers.at(1).content).sprites;
    return Sprites(sprites.begin(), sprites.end());
}

// Whether every one of `wanted` is among `sprites`: the same place, the same art, the same palette.
bool has(const Sprites& sprites, const Sprites& wanted) {
    for (const retropp::Sprite& w : wanted) {
        bool found = false;
        for (const retropp::Sprite& s : sprites) {
            found = found || (s.x == w.x && s.y == w.y && s.tile == w.tile && s.atlas == w.atlas &&
                              s.palette == w.palette && s.rotation == w.rotation);
        }
        if (!found) return false;
    }
    return !wanted.empty();
}

// Whether `text` is drawn from (x, y), plain or dimmed.
bool shows(const Sprites& sprites, std::string_view text, int x, int y) {
    return has(sprites, kirpich::render::Glyphs(text, x, y, 8, markedAtlas(), 0));
}
bool showsDim(const Sprites& sprites, std::string_view text, int x, int y) {
    return has(sprites, kirpich::render::DimGlyphs(text, x, y, 8, markedAtlas(), 0));
}

// Whether anything is drawn with its corner at (x, y), and how much is drawn on the line at y.
bool anyAt(const Sprites& sprites, int x, int y) {
    for (const retropp::Sprite& s : sprites) {
        if (s.x == x && s.y == y) return true;
    }
    return false;
}
std::size_t onLine(const Sprites& sprites, int y) {
    std::size_t n = 0;
    for (const retropp::Sprite& s : sprites) {
        n += s.y == y ? 1 : 0;
    }
    return n;
}

// Whether an arrow - the game's own selector, from the copyright-and-title art - is drawn with its corner at (x, y).
// A label's glyph may stand where an arrow would: "name digits" reaches the left arrow's column.
bool arrowAt(const Sprites& sprites, int x, int y) {
    const auto selector = kirpich::render::resolveSpriteTile(0x58, kirpich::TileSheet::COPYRIGHT_TITLE, false,
                                                             markedAtlas(), 0);
    for (const retropp::Sprite& s : sprites) {
        if (s.x == x && s.y == y && s.tile == selector.cell && s.atlas == selector.atlas) return true;
    }
    return false;
}

// The cursor's hyphen drawn on the line at y.
bool cursorOn(const Sprites& sprites, int y) { return shows(sprites, "-", kCursorX, y); }

// The mouse over (x, y) this frame: moved there, or clicked there with the left or the right button.
PointerState mouseAt(int x, int y, bool clicked = false, bool rightClicked = false) {
    return PointerState{.cursor       = {x, y},
                        .onScreen     = true,
                        .moved        = !clicked && !rightClicked,
                        .clicked      = clicked,
                        .rightClicked = rightClicked};
}

// Whether the confirm that is up draws `text` from (x, y).
bool confirmShows(const GameContext& game, std::string_view text, int x, int y, bool blinkOn = true) {
    const kirpich::render::TileAtlas atlas;
    const auto layers  = kirpich::render::ResetConfirm(game.screens, blinkOn, atlas, 0);
    const auto sprites = std::get<retropp::SpriteContent>(layers.at(1).content).sprites;
    const auto wanted  = kirpich::render::Glyphs(text, x, y, 8, atlas, 0);
    for (const retropp::Sprite& glyph : wanted) {
        bool found = false;
        for (const retropp::Sprite& s : sprites) {
            found = found || (s.x == glyph.x && s.y == glyph.y && s.tile == glyph.tile);
        }
        if (!found) return false;
    }
    return !wanted.empty();
}

// ── Opening ───────────────────────────────────────────────────────────────────────────────────────

// (1) Opening records whichever state asked for the screen, so the same screen returns to either
// caller, and enters the screen at once. It paints nothing.
TEST(SettingsScreen, OpeningRemembersTheCaller) {
    for (const GameState caller : {GameState::TITLE_SCREEN, GameState::NORMAL_GAMEPLAY}) {
        GameContext game;
        game.flow.gameState = caller;
        const BackgroundMap before = game.display.map;

        kirpich::systems::openSettings(game);

        EXPECT_EQ(game.flow.gameState, GameState::SETTINGS);
        EXPECT_TRUE(kirpich::render::settingsScreenShown(game.flow.gameState));
        EXPECT_EQ(game.screens.settingsReturn, caller);
        EXPECT_TRUE(game.screens.settingsOpen);
        EXPECT_EQ(game.audioCues.square, kirpich::SquareSfxId::CHANGE_SCREEN);
        EXPECT_TRUE(game.display.map == before) << "opening must not paint";
    }
}

// ── The screen itself ─────────────────────────────────────────────────────────────────────────────

// (2) Opening saves the caller's frame timer and enters the screen's own state with the cursor at the
// top - in one call, on the caller's tick. It writes nothing into the map, the object buffer or the
// tile sheet: the caller's picture stays as it was, under the screen's layers.
TEST(SettingsScreen, OpeningSavesTheTimerAndTheDemoGateAndEntersAtOnce) {
    GameContext game;
    Probe       probe;
    const auto  wiring = probe.wiring();

    // A recognisable caller screen and a live object.
    game.display.map[0][0]  = 0x77;
    game.display.map[17][19] = 0x88;
    game.engine.oam[0].tile = 0x58;
    game.engine.oam[0].y    = 0x80;
    game.flow.timer1        = 99;
    game.display.sheet      = kirpich::TileSheet::GAMEPLAY;
    game.screens.cursorVisible = false;
    const BackgroundMap callerMap = game.display.map;

    openFrom(game, wiring, GameState::TITLE_SCREEN);

    EXPECT_EQ(game.screens.savedTimer1, 99);

    // The caller's picture is left as it was: its objects, its art and its map.
    EXPECT_EQ(game.engine.oam[0].tile, 0x58);
    EXPECT_EQ(game.engine.oam[0].y, 0x80);
    EXPECT_EQ(game.display.sheet, kirpich::TileSheet::GAMEPLAY);
    EXPECT_TRUE(game.display.map == callerMap);

    EXPECT_EQ(game.screens.settingsRow, SettingsRow::DISPLAY);
    EXPECT_TRUE(game.screens.cursorVisible);
    EXPECT_EQ(game.flow.timer1, kBlinkFrames);
    EXPECT_EQ(game.flow.gameState, GameState::SETTINGS);
}

// (3) The drawn screen, sprite for sprite: the title, the four labels, a right arrow on each row that
// opens a screen, the cursor on the first row, the two page arrows (up to the About page) - and nothing else. No row carries a
// value, since the values live on the screens the rows open. The count is what catches a stray.
TEST(SettingsScreen, DrawnLayoutIsExact) {
    GameContext game;
    Probe       probe;
    probe.settings = Settings{.fullscreen = true, .windowScale = 4};
    const auto wiring = probe.wiring();

    openFrom(game, wiring, GameState::TITLE_SCREEN);
    const Sprites    sprites = drawn(game, probe.settings);
    const TileAtlas  atlas   = markedAtlas();

    // The header names the page as well as the screen; the font has no slash, so a space stands in.
    EXPECT_TRUE(shows(sprites, "settings 1", kSettingsX, kTitleY));
    EXPECT_TRUE(shows(sprites, "display", kLabelX, kFirstY));
    EXPECT_TRUE(shows(sprites, "palette", kLabelX, kSecondY));
    EXPECT_TRUE(shows(sprites, "controls", kLabelX, kThirdY));
    EXPECT_TRUE(shows(sprites, "exit game", kLabelX, kFourthY));

    EXPECT_TRUE(cursorOn(sprites, kFirstY));
    EXPECT_FALSE(cursorOn(sprites, kSecondY));
    EXPECT_FALSE(cursorOn(sprites, kThirdY));
    EXPECT_FALSE(cursorOn(sprites, kFourthY));

    for (const int y : {kFirstY, kSecondY, kThirdY}) {
        EXPECT_TRUE(arrowAt(sprites, kRightArrowX, y)) << "an opener's arrow, line at " << y;
    }
    EXPECT_FALSE(arrowAt(sprites, kRightArrowX, kFourthY)) << "the exit opens no screen";
    EXPECT_TRUE(anyAt(sprites, kPageArrowX, kPageDownY));
    EXPECT_TRUE(anyAt(sprites, kPageArrowX, kPageUpY)) << "the About page stands above the first page";

    // Everything drawn is accounted for. A space draws nothing, so "settings 1" is nine glyphs and
    // "exit game" eight.
    const auto glyphs = [&atlas](std::string_view text) {
        return kirpich::render::Glyphs(text, 0, 0, 8, atlas, 0).size();
    };
    const std::size_t expected = glyphs("settings 1") + glyphs("display") + glyphs("palette") +
                                 glyphs("controls") + glyphs("exit game") + 3 /* arrows */ +
                                 1 /* cursor */ + 2 /* page arrows */ +
                                 (kirpich::kFingerIsThePointer ? 1u : 0u) /* the back arrow, a finger here */;
    EXPECT_EQ(sprites.size(), expected);
    EXPECT_FALSE(anyAt(sprites, kValueX, kFirstY)) << "no row carries a value";
}

// (4) The cursor walks every row, stopping at the last and opening the About page from the first, turning the
// page when it crosses between them. A move says so; an end stop does not. The page turn is what the labels prove: crossing onto
// the second page must draw the second page's labels, not merely move the cursor.
TEST(SettingsScreen, CursorWalksAndStopsAtBothEnds) {
    GameContext game;
    Probe       probe;
    const auto  wiring = probe.wiring();
    openFrom(game, wiring, GameState::TITLE_SCREEN);

    const auto step = [&](Action action) {
        game.audioCues = kirpich::systems::AudioCues{};
        press(game, {action});
        kirpich::systems::settingsScreen(game, wiring);
        game.screens.cursorVisible = true;  // read the cursor whatever the blink is doing
    };
    const auto now = [&] { return drawn(game, probe.settings); };

    step(Action::MenuDown);
    EXPECT_EQ(game.screens.settingsRow, SettingsRow::PALETTE);
    EXPECT_EQ(game.audioCues.square, kirpich::SquareSfxId::TINK);
    EXPECT_TRUE(cursorOn(now(), kSecondY));

    step(Action::MenuDown);
    EXPECT_EQ(game.screens.settingsRow, SettingsRow::CONTROLS);
    EXPECT_EQ(game.audioCues.square, kirpich::SquareSfxId::TINK);
    EXPECT_TRUE(cursorOn(now(), kThirdY));

    step(Action::MenuDown);
    EXPECT_EQ(game.screens.settingsRow, SettingsRow::EXIT_GAME);
    EXPECT_EQ(game.audioCues.square, kirpich::SquareSfxId::TINK);
    EXPECT_TRUE(cursorOn(now(), kFourthY));

    // Down again crosses onto the second page: all four of its labels are drawn, the first page's
    // are gone, and the header counts up. The ghost row is the one the cursor lands on, above the new
    // modes, the fixes and the stats.
    step(Action::MenuDown);
    EXPECT_EQ(game.screens.settingsRow, SettingsRow::GHOST_PIECE);
    EXPECT_EQ(game.audioCues.square, kirpich::SquareSfxId::TINK);
    {
        const Sprites sprites = now();
        EXPECT_TRUE(shows(sprites, "ghost", kLabelX, kFirstY));
        EXPECT_TRUE(shows(sprites, "new modes", kLabelX, kSecondY));
        EXPECT_TRUE(shows(sprites, "fixes", kLabelX, kThirdY));
        EXPECT_TRUE(shows(sprites, "stats", kLabelX, kFourthY));
        EXPECT_FALSE(shows(sprites, "display", kLabelX, kFirstY));
        EXPECT_FALSE(shows(sprites, "exit game", kLabelX, kFourthY));
        EXPECT_TRUE(cursorOn(sprites, kFirstY));
        EXPECT_FALSE(cursorOn(sprites, kSecondY));
        EXPECT_FALSE(cursorOn(sprites, kThirdY));
        EXPECT_FALSE(cursorOn(sprites, kFourthY));
        // The second page is named for what it holds, and its own family counts from one.
        EXPECT_TRUE(shows(sprites, "enhancements 1", kEnhancementsX, kTitleY));
        // Every row on this page opens a screen; none carries an inline value - the ghost switch
        // lives on the ghost row's own screen, and the stats switch on the stats row's.
        for (const int y : {kFirstY, kSecondY, kThirdY, kFourthY}) {
            EXPECT_FALSE(anyAt(sprites, kValueX, y)) << "line at " << y;
        }
    }

    step(Action::MenuDown);
    EXPECT_EQ(game.screens.settingsRow, SettingsRow::NEW_MODES);
    EXPECT_EQ(game.audioCues.square, kirpich::SquareSfxId::TINK);
    EXPECT_TRUE(cursorOn(now(), kSecondY));

    step(Action::MenuDown);
    EXPECT_EQ(game.screens.settingsRow, SettingsRow::FIXES);
    EXPECT_EQ(game.audioCues.square, kirpich::SquareSfxId::TINK);
    EXPECT_TRUE(cursorOn(now(), kThirdY));

    step(Action::MenuDown);
    EXPECT_EQ(game.screens.settingsRow, SettingsRow::STATS);
    EXPECT_EQ(game.audioCues.square, kirpich::SquareSfxId::TINK);
    EXPECT_TRUE(cursorOn(now(), kFourthY));

    // Down again crosses onto the third page, which holds the name-digits row alone: its label on the
    // first line with the cursor on it, and the other three lines empty - the second page's rows are
    // gone.
    step(Action::MenuDown);
    EXPECT_EQ(game.screens.settingsRow, SettingsRow::NAME_DIGITS);
    EXPECT_EQ(game.audioCues.square, kirpich::SquareSfxId::TINK);
    {
        const Sprites sprites = now();
        EXPECT_TRUE(shows(sprites, "name digits", kLabelX, kFirstY));
        EXPECT_TRUE(cursorOn(sprites, kFirstY));
        for (const int y : {kSecondY, kThirdY, kFourthY}) {
            EXPECT_EQ(onLine(sprites, y), 0u) << "line at " << y;
        }
        EXPECT_TRUE(shows(sprites, "enhancements 2", kEnhancementsX, kTitleY));
    }

    // Down again crosses onto the last page, which is the four resets. The page is full, so
    // emptiness cannot say the earlier pages' rows are gone - the labels do, and more strongly: every
    // one of the four lines reads a reset rather than the row that stood there.
    step(Action::MenuDown);
    EXPECT_EQ(game.screens.settingsRow, SettingsRow::RESET_SCORES);
    EXPECT_EQ(game.audioCues.square, kirpich::SquareSfxId::TINK);
    {
        const Sprites sprites = now();
        EXPECT_TRUE(shows(sprites, "reset scores", kLabelX, kFirstY));
        EXPECT_TRUE(shows(sprites, "reset stats", kLabelX, kSecondY));
        EXPECT_TRUE(shows(sprites, "reset achvmnts", kLabelX, kThirdY));
        EXPECT_TRUE(shows(sprites, "reset all", kLabelX, kFourthY));
        EXPECT_TRUE(cursorOn(sprites, kFirstY));
        for (const int y : {kSecondY, kThirdY, kFourthY}) {
            EXPECT_FALSE(cursorOn(sprites, y)) << "one cursor on the page, line at " << y;
        }
        // The enhancements family counts up; the settings family is untouched by it.
        EXPECT_TRUE(shows(sprites, "enhancements 3", kEnhancementsX, kTitleY));
    }

    // Down through the rest of the reset page to its end stop.
    step(Action::MenuDown);
    EXPECT_EQ(game.screens.settingsRow, SettingsRow::RESET_STATS);
    step(Action::MenuDown);
    EXPECT_EQ(game.screens.settingsRow, SettingsRow::RESET_ACHIEVEMENTS);
    step(Action::MenuDown);
    EXPECT_EQ(game.screens.settingsRow, SettingsRow::RESET_ALL);

    step(Action::MenuDown);  // the bottom end stop
    EXPECT_EQ(game.screens.settingsRow, SettingsRow::RESET_ALL);
    EXPECT_EQ(game.audioCues.square, kirpich::SquareSfxId::NONE);

    // Back up, across all three page boundaries, to the top.
    for (int i = 0; i < 12; ++i) step(Action::MenuUp);
    EXPECT_EQ(game.screens.settingsRow, SettingsRow::DISPLAY);
    {
        const Sprites sprites = now();
        EXPECT_TRUE(shows(sprites, "settings 1", kSettingsX, kTitleY));
        EXPECT_TRUE(shows(sprites, "exit game", kLabelX, kFourthY));
    }

    step(Action::MenuUp);  // above the first row, the About page
    EXPECT_EQ(game.flow.gameState, GameState::ABOUT_SCREEN);
    EXPECT_EQ(game.screens.settingsRow, SettingsRow::DISPLAY) << "the row it returns to";
    EXPECT_EQ(game.audioCues.square, kirpich::SquareSfxId::CHANGE_SCREEN);
}

// (6c) The opener arrow is the game's own selector tile, pointing right, drawn from the
// copyright-and-title art it belongs to. Opening also selects that art for the object buffer, for the
// screens the rows open, and leaving puts the caller's back.
TEST(SettingsScreen, ScrollArrowsAreTheGamesOwnSelector) {
    constexpr std::uint8_t kSelectorTile = 0x58;

    GameContext game;
    Probe       probe;
    const auto  wiring = probe.wiring();
    const TileAtlas atlas = markedAtlas();

    // Enter from a paused round, which has the gameplay art loaded.
    game.display.sheet = kirpich::TileSheet::GAMEPLAY;
    openFrom(game, wiring, GameState::NORMAL_GAMEPLAY);
    EXPECT_EQ(game.display.sheet, kirpich::TileSheet::GAMEPLAY)
        << "the caller's art stays selected: the arrow names the art it is drawn from";

    // The row opens a screen, so it carries the right arrow and nothing to its left.
    const auto selector = kirpich::render::resolveSpriteTile(kSelectorTile, kirpich::TileSheet::COPYRIGHT_TITLE,
                                                             false, atlas, 0);
    Sprites sprites = drawn(game, probe.settings);
    EXPECT_FALSE(arrowAt(sprites, kLeftArrowX, kFirstY)) << "an opener has nothing to its left";
    bool right = false;
    for (const retropp::Sprite& s : sprites) {
        if (s.x != kRightArrowX || s.y != kFirstY) continue;
        right = true;
        EXPECT_EQ(s.tile, selector.cell) << "the game's own selector, not a new tile";
        EXPECT_EQ(s.atlas, selector.atlas);
        EXPECT_EQ(s.rotation, retropp::Rotation::None) << "the game's arrow already points right";
        EXPECT_FALSE(s.flipX);
    }
    EXPECT_TRUE(right);

    // The last page has no opener, and leaving finds the caller's art as it was.
    game.screens.settingsRow = SettingsRow::RESET_SCORES;
    sprites = drawn(game, probe.settings);
    for (const int y : {kFirstY, kSecondY, kThirdY, kFourthY}) {
        EXPECT_FALSE(arrowAt(sprites, kLeftArrowX, y));
        EXPECT_FALSE(arrowAt(sprites, kRightArrowX, y));
    }

    press(game, {Action::Back});
    kirpich::systems::settingsScreen(game, wiring);
    EXPECT_EQ(game.display.sheet, kirpich::TileSheet::GAMEPLAY) << "the caller's art is as it was";
}

// (6d) A row that opens a screen carries a right arrow, and every other row carries none - no row
// holds a value of its own, so none carries a left arrow either. Swept over every row on every page.
TEST(SettingsScreen, OnlyTheRowsThatOpenAScreenCarryAnArrow) {
    GameContext game;
    Probe       probe;
    const auto  wiring = probe.wiring();
    openFrom(game, wiring, GameState::TITLE_SCREEN);

    const auto opens = [](SettingsRow row) {
        switch (row) {
            case SettingsRow::DISPLAY:
            case SettingsRow::PALETTE:
            case SettingsRow::CONTROLS:
            case SettingsRow::GHOST_PIECE:
            case SettingsRow::NEW_MODES:
            case SettingsRow::FIXES:
            case SettingsRow::STATS:
            case SettingsRow::NAME_DIGITS:
                return true;
            default:
                return false;
        }
    };

    for (std::uint8_t i = 0; i < kirpich::kSettingsRowCount; ++i) {
        const auto row           = static_cast<SettingsRow>(i);
        game.screens.settingsRow = row;  // puts the row's page up
        const Sprites sprites    = drawn(game, probe.settings);
        const int     y          = layout::rowY(row);

        EXPECT_FALSE(arrowAt(sprites, kLeftArrowX, y)) << "row " << int{i} << " left";
        EXPECT_EQ(arrowAt(sprites, kRightArrowX, y), opens(row)) << "row " << int{i};
        EXPECT_EQ(kirpich::systems::settingsRowReach(row, probe.settings, false, false).right, opens(row));
        EXPECT_FALSE(kirpich::systems::settingsRowReach(row, probe.settings, false, false).left);
    }
}

// (7) Only the action rows act on Confirm and Start by opening the confirm. The rows that open a
// screen open that screen instead.
TEST(SettingsScreen, OnlyTheResetRowOpensTheConfirm) {
    for (const Action act : {Action::Confirm, Action::Start}) {
        GameContext game;
        Probe       probe;
        const auto  wiring = probe.wiring();
        openFrom(game, wiring, GameState::TITLE_SCREEN);

        for (const SettingsRow row :
             {SettingsRow::DISPLAY, SettingsRow::PALETTE, SettingsRow::CONTROLS}) {
            game.flow.gameState      = GameState::SETTINGS;
            game.screens.settingsRow = row;
            press(game, {act});
            kirpich::systems::settingsScreen(game, wiring);
            EXPECT_NE(game.flow.gameState, GameState::RESET_CONFIRM)
                << "row " << int(row) << " opened the confirm";
        }

        game.flow.gameState      = GameState::SETTINGS;
        game.screens.settingsRow = SettingsRow::RESET_SCORES;
        game.audioCues           = kirpich::systems::AudioCues{};
        press(game, {act});
        kirpich::systems::settingsScreen(game, wiring);
        EXPECT_EQ(game.flow.gameState, GameState::RESET_CONFIRM);
        EXPECT_EQ(game.audioCues.square, kirpich::SquareSfxId::CHANGE_SCREEN);
    }
}

// (7a) The Display and Palette rows open their screens on Right, Confirm and Start alike, with the
// screen-change cue. Each screen opens with its cursor shown and the blink armed, and the Display
// screen's cursor starts back on its first row whatever the last visit left.
TEST(SettingsScreen, DisplayAndPaletteRowsOpenTheirScreens) {
    struct Case {
        SettingsRow row;
        GameState   opens;
    };
    for (const Case c : {Case{SettingsRow::DISPLAY, GameState::DISPLAY_SETTINGS},
                         Case{SettingsRow::PALETTE, GameState::PALETTE_SETTINGS}}) {
        for (const Action act : {Action::MenuRight, Action::Confirm, Action::Start}) {
            GameContext game;
            Probe       probe;
            const auto  wiring = probe.wiring();
            openFrom(game, wiring, GameState::TITLE_SCREEN);

            game.screens.settingsRow   = c.row;
            game.screens.cursorVisible = false;
            game.flow.timer1           = 3;
            game.displaySettings.row   = kirpich::DisplaySettingsRow::WINDOW_SCALE;
            game.audioCues             = kirpich::systems::AudioCues{};
            press(game, {act});
            kirpich::systems::settingsScreen(game, wiring);

            EXPECT_EQ(game.flow.gameState, c.opens) << "row " << int(c.row);
            EXPECT_EQ(game.audioCues.square, kirpich::SquareSfxId::CHANGE_SCREEN);
            EXPECT_TRUE(game.screens.cursorVisible);
            EXPECT_EQ(game.flow.timer1, kBlinkFrames);
            EXPECT_EQ(game.screens.settingsRow, c.row) << "the row is kept for the way back";
            if (c.row == SettingsRow::DISPLAY) {
                EXPECT_EQ(game.displaySettings.row, kirpich::DisplaySettingsRow::FULLSCREEN);
            }
        }
    }
}

// (7a-iii) Over a paused two-player round the ghost row is locked, because the game's own rule decides
// the shadow there: its label dimmed, no arrow, and Right, Confirm and Start on it open nothing and
// cue nothing. The cursor still walks onto it.
TEST(SettingsScreen, TheGhostRowIsLockedOverATwoPlayerRound) {
    for (const Action act : {Action::MenuRight, Action::Confirm, Action::Start}) {
        GameContext game;
        Probe       probe;
        const auto  wiring = probe.wiring();
        openFrom(game, wiring, GameState::TWO_PLAYER_GAME);
        while (game.screens.settingsRow != SettingsRow::GHOST_PIECE) {
            press(game, {Action::MenuDown});
            kirpich::systems::settingsScreen(game, wiring);
        }
        const Sprites sprites = drawn(game, probe.settings);
        EXPECT_TRUE(showsDim(sprites, "ghost", kLabelX, kFirstY));
        EXPECT_FALSE(shows(sprites, "ghost", kLabelX, kFirstY)) << "the label is drawn dimmed, not plain";
        EXPECT_FALSE(arrowAt(sprites, kRightArrowX, kFirstY)) << "a locked row has no arrow";

        game.audioCues = kirpich::systems::AudioCues{};
        press(game, {act});
        kirpich::systems::settingsScreen(game, wiring);
        EXPECT_EQ(game.flow.gameState, GameState::SETTINGS) << "the locked row opens nothing";
        EXPECT_EQ(game.audioCues.square, kirpich::SquareSfxId::NONE);
    }
}

// (7a-iv) The three rows that lock, each on its own condition, and no other row on any.
TEST(SettingsScreen, OnlyThePaletteGhostAndControlsRowsLock) {
    Settings tinted;
    tinted.dmg.enabled = kirpich::DmgEnabled::ALL;
    for (std::uint8_t i = 0; i < kirpich::kSettingsRowCount; ++i) {
        const auto row = static_cast<SettingsRow>(i);
        using kirpich::systems::settingsRowLocked;
        EXPECT_FALSE(settingsRowLocked(row, Settings{}, false, false)) << "row " << int{i};
        EXPECT_EQ(settingsRowLocked(row, Settings{}, true, false), row == SettingsRow::GHOST_PIECE);
        EXPECT_EQ(settingsRowLocked(row, tinted, false, false), row == SettingsRow::PALETTE);
        EXPECT_EQ(settingsRowLocked(row, Settings{}, false, true), row == SettingsRow::CONTROLS);
    }
}

// (7a-iv) Where the window is the screen, the Controls row is locked while no controller is connected and live
// while one is.
TEST(SettingsScreen, TheControlsRowLocksWhereTheWindowIsTheScreenWithNoPad) {
    using kirpich::systems::controlsRowLocked;
    SettingsWiring wiring;
    EXPECT_TRUE(controlsRowLocked(wiring, /*windowIsScreen=*/true)) << "no controller asked about is none";
    wiring.padConnected = [] { return false; };
    EXPECT_TRUE(controlsRowLocked(wiring, /*windowIsScreen=*/true));
    EXPECT_FALSE(controlsRowLocked(wiring, /*windowIsScreen=*/false)) << "the desktop never locks it";
}

TEST(SettingsScreen, TheControlsRowIsLiveWhereTheWindowIsTheScreenWithAPad) {
    using kirpich::systems::controlsRowLocked;
    SettingsWiring wiring;
    wiring.padConnected = [] { return true; };
    EXPECT_FALSE(controlsRowLocked(wiring, /*windowIsScreen=*/true));
    EXPECT_FALSE(controlsRowLocked(wiring, /*windowIsScreen=*/false));
}

// (7a-ii) While the DMG look draws its tint the palette row is locked: its label is drawn dimmed, it
// carries no arrow, and Right, Confirm and Start on it open nothing and cue nothing. The cursor still
// walks onto it. With the tint not drawn the row is as before.
TEST(SettingsScreen, ThePaletteRowIsLockedWhileTheDmgTintIsDrawn) {

    for (const Action act : {Action::MenuRight, Action::Confirm, Action::Start}) {
        GameContext game;
        Probe       probe;
        probe.settings.dmg.enabled = kirpich::DmgEnabled::ALL;
        const auto wiring          = probe.wiring();
        openFrom(game, wiring, GameState::TITLE_SCREEN);

        const Sprites sprites = drawn(game, probe.settings);
        EXPECT_TRUE(showsDim(sprites, "palette", kLabelX, kSecondY));
        EXPECT_FALSE(shows(sprites, "palette", kLabelX, kSecondY)) << "the label is drawn dimmed, not plain";
        EXPECT_FALSE(arrowAt(sprites, kRightArrowX, kSecondY)) << "a locked row has no arrow";

        press(game, {Action::MenuDown});
        kirpich::systems::settingsScreen(game, wiring);
        ASSERT_EQ(game.screens.settingsRow, SettingsRow::PALETTE) << "the cursor walks onto it";
        EXPECT_FALSE(arrowAt(drawn(game, probe.settings), kRightArrowX, kSecondY)) << "still no arrow";

        game.audioCues = kirpich::systems::AudioCues{};
        press(game, {act});
        kirpich::systems::settingsScreen(game, wiring);
        EXPECT_EQ(game.flow.gameState, GameState::SETTINGS) << "the locked row opens nothing";
        EXPECT_EQ(game.audioCues.square, kirpich::SquareSfxId::NONE);
    }

    // The tint not drawn: the label is drawn plain and the arrow stands.
    GameContext game;
    Probe       probe;
    probe.settings.dmg = kirpich::DmgMode{.enabled = kirpich::DmgEnabled::CUSTOM,
                                          .custom  = {.tint = false}};
    const auto wiring  = probe.wiring();
    openFrom(game, wiring, GameState::TITLE_SCREEN);
    const Sprites sprites = drawn(game, probe.settings);
    EXPECT_TRUE(shows(sprites, "palette", kLabelX, kSecondY));
    EXPECT_TRUE(arrowAt(sprites, kRightArrowX, kSecondY));
}

// (7b) The controls row is on the page, and pressing anything on it opens nothing and says nothing.
TEST(SettingsScreen, TheControlsRowOpensItsScreen) {
    for (const Action act : {Action::MenuRight, Action::Confirm, Action::Start}) {
        GameContext game;
        Probe       probe;
        const auto  wiring = probe.wiring();
        openFrom(game, wiring, GameState::TITLE_SCREEN);

        // Whatever the last visit left, the screen opens on its first cell, idle.
        game.controlsScreen.row       = kirpich::ControlsRow::RESTORE_DEFAULTS;
        game.controlsScreen.column    = kirpich::ControlsColumn::CONTROLLER;
        game.controlsScreen.listening = true;
        game.screens.cursorVisible    = false;

        game.screens.settingsRow = SettingsRow::CONTROLS;
        press(game, {act});
        kirpich::systems::settingsScreen(game, wiring);

        EXPECT_EQ(game.flow.gameState, GameState::CONTROLS_SETTINGS) << "action " << int(act);
        EXPECT_EQ(game.audioCues.square, kirpich::SquareSfxId::CHANGE_SCREEN);
        EXPECT_EQ(game.controlsScreen, kirpich::ControlsScreenState{.mouseHere = kirpich::kFingerIsThePointer});
        EXPECT_TRUE(game.screens.cursorVisible);
        EXPECT_EQ(game.flow.timer1, kirpich::systems::kScreenBlinkFrames);
        EXPECT_EQ(probe.applied, 0);
        EXPECT_EQ(probe.saved, 0);
    }

    // Left is not a way in: the row has nothing to its left.
    GameContext game;
    Probe       probe;
    const auto  wiring = probe.wiring();
    openFrom(game, wiring, GameState::TITLE_SCREEN);
    game.screens.settingsRow = SettingsRow::CONTROLS;
    press(game, {Action::MenuLeft});
    kirpich::systems::settingsScreen(game, wiring);
    EXPECT_EQ(game.flow.gameState, GameState::SETTINGS);
}

// (7c) The pages are declared, not divided: four of them, beginning at the display row, the ghost
// row, the name-digits row and the first reset, each row on its page at its place counted from the
// page's first row, and none holding more than a page has lines. The name-digits row opens its own
// screen on Right, Confirm and Start.
TEST(SettingsScreen, ThePageBreaksAreDeclared) {
    EXPECT_EQ(kirpich::kSettingsPageCount, 4);
    EXPECT_EQ(kirpich::kSettingsRowCount, 13);

    struct Place {
        SettingsRow  row;
        std::uint8_t page;
        std::uint8_t within;
    };
    const Place places[] = {
        {SettingsRow::DISPLAY, 0, 0},      {SettingsRow::PALETTE, 0, 1},
        {SettingsRow::CONTROLS, 0, 2},     {SettingsRow::EXIT_GAME, 0, 3},
        {SettingsRow::GHOST_PIECE, 1, 0},  {SettingsRow::NEW_MODES, 1, 1},
        {SettingsRow::FIXES, 1, 2},        {SettingsRow::STATS, 1, 3},
        {SettingsRow::NAME_DIGITS, 2, 0},  {SettingsRow::RESET_SCORES, 3, 0},
        {SettingsRow::RESET_STATS, 3, 1},  {SettingsRow::RESET_ACHIEVEMENTS, 3, 2},
        {SettingsRow::RESET_ALL, 3, 3},
    };
    ASSERT_EQ(std::size(places), std::size_t{kirpich::kSettingsRowCount});

    std::array<int, 4> perPage{};
    for (const Place& p : places) {
        EXPECT_EQ(kirpich::settingsPageOf(p.row), p.page) << "row " << int(p.row);
        EXPECT_EQ(kirpich::settingsRowWithinPage(p.row), p.within) << "row " << int(p.row);
        ++perPage[p.page];
    }
    for (std::size_t page = 0; page < perPage.size(); ++page) {
        EXPECT_LE(perPage[page], int{kirpich::kSettingsRowsPerPage}) << "page " << page;
        EXPECT_EQ(kirpich::kSettingsFirstRowOfPage[page],
                  page == 0   ? SettingsRow::DISPLAY
                  : page == 1 ? SettingsRow::GHOST_PIECE
                  : page == 2 ? SettingsRow::NAME_DIGITS
                              : SettingsRow::RESET_SCORES);
    }

    for (const Action act : {Action::MenuRight, Action::Confirm, Action::Start}) {
        GameContext game;
        Probe       probe;
        const auto  wiring = probe.wiring();
        openFrom(game, wiring, GameState::TITLE_SCREEN);
        game.screens.settingsRow = SettingsRow::NAME_DIGITS;
        press(game, {act});
        kirpich::systems::settingsScreen(game, wiring);
        EXPECT_EQ(game.flow.gameState, GameState::NAME_DIGITS_SCREEN) << "action " << int(act);
        EXPECT_EQ(game.audioCues.square, kirpich::SquareSfxId::CHANGE_SCREEN);
    }
}

// (8) The cursor blinks on the frame timer, composed through the dispatcher so the timer is
// decremented the way a real frame decrements it: it holds for the interval, then toggles.
TEST(SettingsScreen, CursorBlinksOnTheFrameTimer) {
    GameContext         game;
    GameStateDispatcher dispatcher;
    Probe               probe;
    kirpich::systems::installSettingsHandlers(dispatcher, probe.wiring());

    game.flow.gameState = GameState::TITLE_SCREEN;
    kirpich::systems::openSettings(game);
    ASSERT_EQ(game.flow.gameState, GameState::SETTINGS);
    ASSERT_TRUE(game.screens.cursorVisible);

    // The interval holds the cursor as it is.
    for (int frame = 0; frame < kBlinkFrames; ++frame) {
        dispatcher.tick(game, retropp::ActionSet{});
        EXPECT_TRUE(game.screens.cursorVisible) << "frame " << frame;
        EXPECT_TRUE(cursorOn(drawn(game, probe.settings), kFirstY)) << "frame " << frame;
    }

    // The frame the timer reaches zero, it toggles and the cursor is not drawn.
    dispatcher.tick(game, retropp::ActionSet{});
    EXPECT_FALSE(game.screens.cursorVisible);
    EXPECT_FALSE(cursorOn(drawn(game, probe.settings), kFirstY));
}

// ── The confirm ───────────────────────────────────────────────────────────────────────────────────

// (9) The confirm asks its two-line question, opens on "no", and moves between the two words. It writes nothing into
// the map.
TEST(SettingsScreen, ConfirmAsksAndOpensOnNo) {
    GameContext game;
    Probe       probe;
    const auto  wiring = probe.wiring();
    openFrom(game, wiring, GameState::TITLE_SCREEN);

    const BackgroundMap settings = game.display.map;
    game.screens.confirmRight    = true;  // a previous visit left it on yes
    kirpich::systems::openResetConfirm(game, kirpich::ConfirmAction::ERASE_SCORES);

    EXPECT_FALSE(game.screens.confirmRight) << "the confirm must open on no every time";
    EXPECT_EQ(game.flow.gameState, GameState::RESET_CONFIRM);
    EXPECT_EQ(game.flow.timer1, kBlinkFrames);

    EXPECT_TRUE(confirmShows(game, "reset scores", 32, kConfirmTitleY));
    EXPECT_TRUE(confirmShows(game, "erase all", 40, kConfirmFirstY));
    EXPECT_TRUE(confirmShows(game, "high scores", 32, kConfirmSecondY));
    EXPECT_TRUE(confirmShows(game, "no", kNoX, kConfirmAnswerY));
    EXPECT_TRUE(confirmShows(game, "yes", kYesX, kConfirmAnswerY));
    EXPECT_TRUE(confirmShows(game, "-", kNoX - 16, kConfirmAnswerY));
    EXPECT_FALSE(confirmShows(game, "-", kYesX - 16, kConfirmAnswerY));
    EXPECT_FALSE(confirmShows(game, "-", kNoX - 16, kConfirmAnswerY, false)) << "it blinks";

    // Right moves to yes and the cursor goes with it; left comes back.
    press(game, {Action::MenuRight});
    kirpich::systems::resetConfirmScreen(game, wiring);
    EXPECT_TRUE(game.screens.confirmRight);
    EXPECT_TRUE(confirmShows(game, "-", kYesX - 16, kConfirmAnswerY));
    EXPECT_FALSE(confirmShows(game, "-", kNoX - 16, kConfirmAnswerY));

    press(game, {Action::MenuLeft});
    kirpich::systems::resetConfirmScreen(game, wiring);
    EXPECT_FALSE(game.screens.confirmRight);
    EXPECT_EQ(game.display.map, settings);
}

// (10) Yes clears both tables and writes them out; no and Back leave every score alone. Every path
// goes back to the settings screen, which is drawn again.
TEST(SettingsScreen, ConfirmActsOnYesAndOnlyOnYes) {
    const auto populated = [] {
        HighScoreState scores;
        scores.typeA[3][0].score = 12345;
        scores.typeA[3][0].name  = {CharTile::LETTER_A, CharTile::LETTER_B, CharTile::LETTER_C,
                                    CharTile::SPACE,    CharTile::SPACE,    CharTile::SPACE};
        scores.typeB[2][1][0].score = 6789;
        return scores;
    };

    // Yes: both tables go, and the cleared state is written out.
    {
        GameContext game;
        Probe       probe;
        const auto  wiring = probe.wiring();
        openFrom(game, wiring, GameState::TITLE_SCREEN);
        game.highScores = populated();
        kirpich::systems::openResetConfirm(game, kirpich::ConfirmAction::ERASE_SCORES);

        press(game, {Action::MenuRight});
        kirpich::systems::resetConfirmScreen(game, wiring);
        press(game, {Action::Confirm});
        kirpich::systems::resetConfirmScreen(game, wiring);

        EXPECT_EQ(game.highScores.typeA[3][0].score, 0u);
        EXPECT_EQ(game.highScores.typeA[3][0].name[0], CharTile::DIGIT_0);
        EXPECT_EQ(game.highScores.typeB[2][1][0].score, 0u);
        EXPECT_EQ(probe.savedScores, 1);
        EXPECT_EQ(game.flow.gameState, GameState::SETTINGS);
        // The settings screen is back, not the question.
        EXPECT_TRUE(kirpich::render::settingsScreenShown(game.flow.gameState));
        EXPECT_FALSE(kirpich::render::resetConfirmShown(game.flow.gameState));
        EXPECT_TRUE(shows(drawn(game, probe.settings), "palette", kLabelX, kSecondY));
    }

    // No, and Back: the scores survive and nothing is written.
    for (const Action act : {Action::Confirm, Action::Back}) {
        GameContext game;
        Probe       probe;
        const auto  wiring = probe.wiring();
        openFrom(game, wiring, GameState::TITLE_SCREEN);
        game.highScores = populated();
        kirpich::systems::openResetConfirm(game, kirpich::ConfirmAction::ERASE_SCORES);

        press(game, {act});
        kirpich::systems::resetConfirmScreen(game, wiring);

        EXPECT_EQ(game.highScores.typeA[3][0].score, 12345u);
        EXPECT_EQ(game.highScores.typeB[2][1][0].score, 6789u);
        EXPECT_EQ(probe.savedScores, 0);
        EXPECT_EQ(game.flow.gameState, GameState::SETTINGS);
    }
}

// (10a-ii) Each reset row clears its own record and leaves the other two alone - they are kept in
// separate documents, and the rows exist because wanting one gone is not wanting all three. The
// all-in row is the three of them at once.
TEST(SettingsScreen, EachResetRowClearsItsOwnRecordAndNoOther) {
    struct Case {
        SettingsRow row;
        bool        scores;
        bool        stats;
        bool        achievements;
    };
    const Case cases[] = {
        {SettingsRow::RESET_SCORES, true, false, false},
        {SettingsRow::RESET_STATS, false, true, false},
        {SettingsRow::RESET_ACHIEVEMENTS, false, false, true},
        {SettingsRow::RESET_ALL, true, true, true},
    };

    for (const Case& c : cases) {
        GameContext game;
        Probe       probe;
        const auto  wiring = probe.wiring();
        openFrom(game, wiring, GameState::TITLE_SCREEN);

        game.highScores.typeA[3][0].score = 12345u;
        game.stats.typeA[3].rounds        = 7u;
        game.stats.applicationSeconds     = 900u;
        game.achievements.unlocked[0]     = {.unlocked = true, .datePacked = 20260911u};

        // Open the confirm the way the row does, so the row-to-question mapping is exercised too.
        game.screens.settingsRow = c.row;
        press(game, {Action::Confirm});
        kirpich::systems::settingsScreen(game, wiring);
        ASSERT_EQ(game.flow.gameState, GameState::RESET_CONFIRM) << "row " << int(c.row);

        press(game, {Action::MenuRight});
        kirpich::systems::resetConfirmScreen(game, wiring);
        press(game, {Action::Confirm});
        kirpich::systems::resetConfirmScreen(game, wiring);

        const auto tag = [&c](const char* what) {
            return std::string{what} + " for row " + std::to_string(int(c.row));
        };

        EXPECT_EQ(game.highScores.typeA[3][0].score, c.scores ? 0u : 12345u) << tag("scores");
        EXPECT_EQ(probe.savedScores, c.scores ? 1 : 0) << tag("score writes");

        EXPECT_EQ(game.stats.typeA[3].rounds, c.stats ? 0u : 7u) << tag("stats");
        EXPECT_EQ(game.stats.applicationSeconds, c.stats ? 0u : 900u) << tag("play time");
        EXPECT_EQ(probe.savedStats, c.stats ? 1 : 0) << tag("stat writes");

        EXPECT_EQ(game.achievements.unlocked[0].unlocked, !c.achievements) << tag("badges");
        EXPECT_EQ(probe.savedAchievements, c.achievements ? 1 : 0) << tag("badge writes");
    }
}

// (10a-iii) Erasing the statistics keeps the point the application clock was last banked from. A
// cleared stamp reads as the epoch, so the next bank counts the whole monotonic clock as time just
// played and puts it straight back into the total the player asked to empty.
TEST(SettingsScreen, ErasingStatsKeepsTheClocksBankingPoint) {
    GameContext game;
    Probe       probe;
    const auto  wiring = probe.wiring();
    openFrom(game, wiring, GameState::TITLE_SCREEN);

    constexpr std::uint64_t kStamp = 900u * 1'000'000'000u;
    game.stats.applicationSeconds     = 900u;
    game.stats.applicationStampNanos  = kStamp;
    game.stats.applicationBankedNanos = 500u;

    game.screens.settingsRow = SettingsRow::RESET_STATS;
    press(game, {Action::Confirm});
    kirpich::systems::settingsScreen(game, wiring);
    press(game, {Action::MenuRight});
    kirpich::systems::resetConfirmScreen(game, wiring);
    press(game, {Action::Confirm});
    kirpich::systems::resetConfirmScreen(game, wiring);

    EXPECT_EQ(game.stats.applicationSeconds, 0u);
    EXPECT_EQ(game.stats.applicationBankedNanos, 0u) << "the erased remainder goes with the total";
    EXPECT_EQ(game.stats.applicationStampNanos, kStamp) << "but the banking point stays";

    // One second later the total is one second, not fifteen minutes.
    kirpich::systems::bankApplicationTime(game, kStamp + 1'000'000'000u);
    EXPECT_EQ(game.stats.applicationSeconds, 1u);
}

// (10b) The exit confirm asks a different question depending on where the settings screen was opened
// from. Mid-round there are two places to go and both answers act; from the title screen there is only
// one, so it asks the plain question and "no" is an answer again.
TEST(SettingsScreen, ExitAsksWhereToGoOnlyWhenThereIsSomewhereToGo) {
    const auto openExitConfirm = [](GameContext& game, const SettingsWiring& wiring) {
        game.screens.settingsRow = SettingsRow::EXIT_GAME;
        press(game, {Action::Confirm});
        kirpich::systems::settingsScreen(game, wiring);
        EXPECT_EQ(game.flow.gameState, GameState::RESET_CONFIRM)
            << "exit must not act on a single press";
    };

    // From a round: two destinations. The pair is centred as a block, so the columns follow the words.
    {
        GameContext game;
        Probe       probe;
        const auto  wiring = probe.wiring();

        openFrom(game, wiring, GameState::NORMAL_GAMEPLAY);
        openExitConfirm(game, wiring);

        EXPECT_EQ(game.screens.pendingConfirm, kirpich::ConfirmAction::EXIT_GAME);
        EXPECT_TRUE(confirmShows(game, "leave the game", 24, kConfirmFirstY));
        EXPECT_TRUE(confirmShows(game, "and go to", 40, kConfirmSecondY));
        EXPECT_TRUE(confirmShows(game, "title", 24, kConfirmAnswerY));
        EXPECT_TRUE(confirmShows(game, "desktop", 96, kConfirmAnswerY));
        EXPECT_FALSE(game.screens.confirmRight) << "it opens on the answer that does not end the run";
    }

    // From the title screen: the plain question, and the answers it has always had in the columns it
    // has always drawn them in.
    {
        GameContext game;
        Probe       probe;
        const auto  wiring = probe.wiring();

        openFrom(game, wiring, GameState::TITLE_SCREEN);
        openExitConfirm(game, wiring);

        EXPECT_TRUE(confirmShows(game, "return to desktop", 8, kConfirmFirstY));
        EXPECT_TRUE(kirpich::systems::resetConfirmContent(game.screens).second.empty()) << "one line";
        EXPECT_TRUE(confirmShows(game, "no", kNoX, kConfirmAnswerY));
        EXPECT_TRUE(confirmShows(game, "yes", kYesX, kConfirmAnswerY));
    }

    // From the title screen, "no" refuses - there is no title to go to from the title.
    {
        GameContext game;
        Probe       probe;
        int         exits = 0;
        auto        wired = probe.wiring();
        wired.exit        = [&exits] { ++exits; };

        openFrom(game, wired, GameState::TITLE_SCREEN);
        openExitConfirm(game, wired);
        press(game, {Action::Confirm});
        kirpich::systems::resetConfirmScreen(game, wired);

        EXPECT_EQ(exits, 0);
        EXPECT_EQ(game.flow.gameState, GameState::SETTINGS) << "no goes back to the settings screen";
    }

    // From a round, the left answer is a soft reset that skips the copyright screen: the machine goes
    // back to its boot values, the score tables survive, and the title screen comes up next.
    {
        GameContext game;
        Probe       probe;
        int         exits = 0;
        auto        wired = probe.wiring();
        wired.exit        = [&exits] { ++exits; };

        // A paused round: the display is reading the second map, which is the case the title screen
        // cannot handle for itself.
        game.display.displayed = kirpich::DisplayedMap::SECOND;
        openFrom(game, wired, GameState::NORMAL_GAMEPLAY);
        game.flow.paused = true;
        game.highScores.typeA[0][0].score = 4242u;  // a reset keeps this
        openExitConfirm(game, wired);

        press(game, {Action::Confirm});
        kirpich::systems::resetConfirmScreen(game, wired);

        EXPECT_EQ(game.flow.gameState, GameState::INIT_TITLE_SCREEN)
            << "straight to the title, not through the copyright screens a reset shows first";
        EXPECT_EQ(exits, 0) << "the title is not the desktop";

        EXPECT_FALSE(game.flow.paused) << "the round it left was paused";
        EXPECT_EQ(game.display.displayed, kirpich::DisplayedMap::FIRST)
            << "the title screen paints into the first map and does not select it itself";

        // The sound driver's WHOLE startup, not the plain initialisation. The initialisation leaves
        // the driver's pause-tune timer latched, and a driver with that byte set never reaches its
        // sound routines again - the music and every effect stop for the rest of the session.
        EXPECT_TRUE(game.audioCues.driverRestartRequested)
            << "returning to the title must restart the driver, or the run finishes in silence";

        EXPECT_EQ(game.highScores.typeA[0][0].score, 4242u) << "a reset keeps the tables";
        EXPECT_EQ(probe.savedScores, 0) << "leaving a round must not write them out";
    }

    // The right answer ends the run, from either entry point, exactly once.
    for (const GameState from : {GameState::TITLE_SCREEN, GameState::NORMAL_GAMEPLAY}) {
        GameContext game;
        Probe       probe;
        int         exits = 0;
        auto        wired = probe.wiring();
        wired.exit        = [&exits] { ++exits; };

        openFrom(game, wired, from);
        openExitConfirm(game, wired);
        press(game, {Action::MenuRight});
        kirpich::systems::resetConfirmScreen(game, wired);
        press(game, {Action::Confirm});
        kirpich::systems::resetConfirmScreen(game, wired);

        EXPECT_EQ(exits, 1);
        EXPECT_EQ(probe.savedScores, 0) << "exiting must not touch the score tables";
        // The confirm stays up until the run ends. Going back to the settings screen first would show
        // the player a screen they have just left, and then quit out of it.
        EXPECT_EQ(game.flow.gameState, GameState::RESET_CONFIRM);
    }

    // B refuses from either entry point.
    for (const GameState from : {GameState::TITLE_SCREEN, GameState::NORMAL_GAMEPLAY}) {
        GameContext game;
        Probe       probe;
        int         exits = 0;
        auto        wired = probe.wiring();
        wired.exit        = [&exits] { ++exits; };

        openFrom(game, wired, from);
        openExitConfirm(game, wired);
        press(game, {Action::Back});
        kirpich::systems::resetConfirmScreen(game, wired);

        EXPECT_EQ(exits, 0);
        EXPECT_EQ(game.flow.gameState, GameState::SETTINGS);
    }

    // A build with no exit wired simply has an answer that does nothing - it must not crash.
    {
        GameContext game;
        Probe       probe;
        const auto  wiring = probe.wiring();  // .exit left empty
        openFrom(game, wiring, GameState::TITLE_SCREEN);
        openExitConfirm(game, wiring);
        press(game, {Action::MenuRight});
        kirpich::systems::resetConfirmScreen(game, wiring);
        press(game, {Action::Confirm});
        kirpich::systems::resetConfirmScreen(game, wiring);
        EXPECT_EQ(game.flow.gameState, GameState::RESET_CONFIRM);
    }
}

// (10c) The confirm is the shared question, so it takes the mouse as every other does: the cursor goes to the answer
// the mouse is on, a click gives it, and the right button goes back.
TEST(SettingsScreen, TheConfirmTakesTheMouse) {
    const auto over = [](int x, bool clicked, bool right = false) {
        return kirpich::systems::PointerState{.cursor       = {x, 90},
                                              .onScreen     = true,
                                              .moved        = !clicked && !right,
                                              .clicked      = clicked,
                                              .rightClicked = right};
    };
    struct Case {
        GameState from;
        int       x;
        bool      right;
        int       exits;
        int       rounds;
        GameState to;
    };
    for (const Case& c : {Case{GameState::TITLE_SCREEN, 50, false, 0, 0, GameState::SETTINGS},
                          Case{GameState::TITLE_SCREEN, 100, false, 1, 0, GameState::RESET_CONFIRM},
                          Case{GameState::TITLE_SCREEN, 100, true, 0, 0, GameState::SETTINGS},
                          Case{GameState::NORMAL_GAMEPLAY, 40, false, 0, 1, GameState::INIT_TITLE_SCREEN},
                          Case{GameState::NORMAL_GAMEPLAY, 120, false, 1, 0, GameState::RESET_CONFIRM},
                          Case{GameState::NORMAL_GAMEPLAY, 40, true, 0, 0, GameState::SETTINGS}}) {
        GameContext game;
        Probe       probe;
        int         exits = 0, rounds = 0;
        auto        wired = probe.wiring();
        wired.exit        = [&exits] { ++exits; };
        wired.leaveRound  = [&rounds] { ++rounds; };
        openFrom(game, wired, c.from);
        game.screens.settingsRow = SettingsRow::EXIT_GAME;
        press(game, {Action::Confirm});
        kirpich::systems::settingsScreen(game, wired);

        press(game, {});
        game.joypad.pointer = over(120, false);
        kirpich::systems::resetConfirmScreen(game, wired);
        EXPECT_TRUE(game.screens.confirmRight);
        EXPECT_EQ(game.flow.gameState, GameState::RESET_CONFIRM) << "moving answers nothing";

        game.joypad.pointer = over(c.x, !c.right, c.right);
        kirpich::systems::resetConfirmScreen(game, wired);
        EXPECT_EQ(exits, c.exits) << c.x;
        EXPECT_EQ(rounds, c.rounds) << c.x;
        EXPECT_EQ(game.flow.gameState, c.to) << c.x;
    }

    GameContext game;
    Probe       probe;
    const auto  wiring = probe.wiring();
    openFrom(game, wiring, GameState::TITLE_SCREEN);
    game.highScores.typeA[0][0].score = 4242u;
    kirpich::systems::openResetConfirm(game, kirpich::ConfirmAction::ERASE_SCORES);
    press(game, {});
    game.joypad.pointer = over(100, true);
    kirpich::systems::resetConfirmScreen(game, wiring);
    EXPECT_EQ(game.highScores.typeA[0][0].score, 0u);
    EXPECT_EQ(probe.savedScores, 1);
}

// (10d) The question is up from its first frame, its cursor on the left answer whatever the last one was left on.
TEST(SettingsScreen, TheConfirmIsDrawnFromItsFirstFrame) {
    GameContext game;
    Probe       probe;
    const auto  wiring = probe.wiring();
    openFrom(game, wiring, GameState::TITLE_SCREEN);
    game.screens.settingsRow  = SettingsRow::RESET_STATS;
    game.screens.confirmRight = true;
    press(game, {Action::Confirm});
    kirpich::systems::settingsScreen(game, wiring);
    EXPECT_TRUE(kirpich::render::resetConfirmShown(game.flow.gameState));
    EXPECT_TRUE(confirmShows(game, "reset stats", 32, kConfirmTitleY));
    EXPECT_FALSE(game.screens.confirmRight);
    EXPECT_TRUE(kirpich::render::resetConfirmShown(GameState::RESET_CONFIRM));
    EXPECT_FALSE(kirpich::render::resetConfirmShown(GameState::SETTINGS));
}

// ── Leaving ───────────────────────────────────────────────────────────────────────────────────────

// (11) The headline: leaving finds the caller's screen exactly as it was, and gives back the timer and
// the demo gate. Asserted from both entries, so a field the screen forgot to give back or a picture it
// touched fails here rather than being noticed on a running build.
TEST(SettingsScreen, LeavingRestoresTheCallerExactly) {
    // From the title screen: the first map is the one shown, and it is there cell for cell.
    {
        GameContext game;
        Probe       probe;
        const auto  wiring = probe.wiring();

        game.flow.gameState = GameState::TITLE_SCREEN;
        for (std::size_t row = 0; row < kScreenRows; ++row) {
            for (std::size_t col = 0; col < kScreenCols; ++col) {
                game.display.map[row][col] = static_cast<std::uint8_t>(row * 20 + col);
            }
        }
        game.engine.oam[0] = kirpich::OamEntry{.y = 0x80, .x = 0x10, .tile = 0x58};
        game.flow.timer1   = 61;
        const GameContext before = game;

        kirpich::systems::openSettings(game);
        for (int frame = 0; frame < 3; ++frame) {
            press(game, {});
            kirpich::systems::settingsScreen(game, wiring);
        }
        press(game, {Action::Back});
        kirpich::systems::settingsScreen(game, wiring);

        EXPECT_EQ(game.flow.gameState, GameState::TITLE_SCREEN);
        EXPECT_TRUE(game.display.map == before.display.map);
        EXPECT_EQ(game.flow.timer1, before.flow.timer1);
        EXPECT_EQ(game.demo.activeDemo, before.demo.activeDemo);
        EXPECT_FALSE(game.screens.settingsOpen);

        // The title screen's objects are derived from the settings, and the player may have changed
        // those while this screen was up - so they are laid down again for the settings as they now
        // stand rather than left as they were found.
        //
        // Asserted as a fixed point: laying them down again changes nothing. The objects as found are
        // not one, which is what makes this fail if leaving ever stops laying them down.
        GameContext relaid = game;
        kirpich::systems::refreshTitleScreenObjects(relaid, probe.settings.showStats);
        EXPECT_TRUE(game.engine.oam == relaid.engine.oam)
            << "the title's objects are not the row the current settings ask for";
    }

    // From a paused round: the second map is the one shown, and the display stays on it; neither it
    // nor the first map - which the frame's other beats keep writing - is touched at all.
    {
        GameContext game;
        Probe       probe;
        const auto  wiring = probe.wiring();

        game.flow.gameState      = GameState::NORMAL_GAMEPLAY;
        game.flow.paused         = true;
        game.display.displayed   = DisplayedMap::SECOND;
        for (std::size_t row = 0; row < kScreenRows; ++row) {
            for (std::size_t col = 0; col < kScreenCols; ++col) {
                game.display.map[row][col]       = 0xA0;  // the live gameplay picture
                game.display.secondMap[row][col] = static_cast<std::uint8_t>(row + col);
            }
        }
        const BackgroundMap liveBefore   = game.display.map;
        const BackgroundMap pausedBefore = game.display.secondMap;

        kirpich::systems::openSettings(game);

        // While the screen is up neither map is written: it is drawn as layers over them.
        EXPECT_TRUE(game.display.map == liveBefore) << "the live map must be left alone";
        EXPECT_TRUE(game.display.secondMap == pausedBefore) << "and so must the paused one";
        EXPECT_EQ(game.display.displayed, DisplayedMap::SECOND);

        press(game, {Action::Back});
        kirpich::systems::settingsScreen(game, wiring);

        EXPECT_EQ(game.flow.gameState, GameState::NORMAL_GAMEPLAY);
        EXPECT_TRUE(game.flow.paused) << "the round must still be paused";
        EXPECT_EQ(game.display.displayed, DisplayedMap::SECOND);
        EXPECT_TRUE(game.display.secondMap == pausedBefore);
        EXPECT_TRUE(game.display.map == liveBefore);
    }
}

// (11b) The screen lifts the sound driver's demo gate while it is up, and puts it back on the way
// out. After an attract demo the running-demo byte is still set - the cartridge's quirk, pinned in
// test_demo_playback.cpp - and the driver blanks every cue while it is; this screen is the port's
// own and not a demo, so without the lift every sound it makes would be swallowed for the rest of
// the session. The restore matters equally: the byte is the alternation's memory, and a settings
// visit must not reset which demo plays next.
TEST(SettingsScreen, LeavingForTheTitleLaysItsRowDownForTheSettingsAsTheyNowStand) {
    // The defect this guards: the object buffer is snapshotted on the way in and put back on the way
    // out, so a statistics toggle made while the screen was up came back to the row the player left.
    // The title screen redraws its own row every frame, but not until its next tick - and the frames
    // submitted before that showed the old row. A directly-written object is named for the entry it
    // sits in, so the renderer matched the two rows and slid one word into the other's place.
    //
    // Both directions, because the row grows one way and shrinks the other.
    for (const bool startOn : {false, true}) {
        GameContext game;
        Probe       probe;
        probe.settings.showStats = startOn;
        const auto wiring        = probe.wiring();

        // The title screen as it stands with the setting where the player left it.
        game.flow.gameState = GameState::TITLE_SCREEN;
        kirpich::systems::refreshTitleScreenObjects(game, startOn);

        openFrom(game, wiring, GameState::TITLE_SCREEN);

        // The toggle happens while the screen is up, after the snapshot was taken.
        probe.settings.showStats = !startOn;

        press(game, {Action::Back});
        kirpich::systems::settingsScreen(game, wiring);

        ASSERT_EQ(game.flow.gameState, GameState::TITLE_SCREEN);

        GameContext wanted;
        wanted.flow.gameState = GameState::TITLE_SCREEN;
        kirpich::systems::refreshTitleScreenObjects(wanted, !startOn);

        EXPECT_TRUE(game.engine.oam == wanted.engine.oam)
            << "leaving with the setting " << (startOn ? "off" : "on")
            << " left the row the player arrived with";
    }
}

TEST(SettingsScreen, TheScreenLiftsTheDemoGateWhileItIsUp) {
    GameContext game;
    Probe       probe;
    const auto  wiring = probe.wiring();

    game.demo.activeDemo = kirpich::ActiveDemo::TYPE_A;  // an attract demo has played
    openFrom(game, wiring, GameState::TITLE_SCREEN);

    EXPECT_EQ(game.demo.activeDemo, kirpich::ActiveDemo::NONE)
        << "the gate is lifted for as long as the screen is up";

    press(game, {Action::Back});
    kirpich::systems::settingsScreen(game, wiring);

    EXPECT_EQ(game.flow.gameState, GameState::TITLE_SCREEN);
    EXPECT_EQ(game.demo.activeDemo, kirpich::ActiveDemo::TYPE_A)
        << "the caller's gate comes back with the caller's screen";
}

// ── The two entries ───────────────────────────────────────────────────────────────────────────────

// (12) The title screen's third item: down reaches it, up leaves it, and while the cursor is on it
// the player-count laws are inert - so a player exploring the new item cannot silently change the
// player count behind the cursor.
TEST(SettingsScreen, TitleScreenReachesTheThirdItem) {
    GameContext game;
    kirpich::systems::initTitleScreen(game);
    ASSERT_FALSE(game.screens.titleSettingsSelected);

    const std::uint8_t playerRowY = game.engine.oam[0].y;

    press(game, {Action::MenuDown});
    kirpich::systems::titleScreen(game);
    EXPECT_TRUE(game.screens.titleSettingsSelected);
    EXPECT_NE(game.engine.oam[0].y, playerRowY) << "the cursor must move to the settings row";

    // The player-count buttons do nothing while the cursor is down here.
    const bool wasMultiplayer = game.multiplayer.isMultiplayer;
    for (const Action act : {Action::Select, Action::MenuRight, Action::MenuLeft}) {
        press(game, {act});
        kirpich::systems::titleScreen(game);
        EXPECT_EQ(game.multiplayer.isMultiplayer, wasMultiplayer) << "player count moved";
    }
    EXPECT_TRUE(game.screens.titleSettingsSelected);

    // Start opens the screen from here.
    press(game, {Action::Start});
    kirpich::systems::titleScreen(game);
    EXPECT_EQ(game.flow.gameState, GameState::SETTINGS);
    EXPECT_EQ(game.screens.settingsReturn, GameState::TITLE_SCREEN);

    // Up returns to the player row and leaves the player count where it was.
    GameContext back;
    kirpich::systems::initTitleScreen(back);
    press(back, {Action::MenuDown});
    kirpich::systems::titleScreen(back);
    press(back, {Action::MenuUp});
    kirpich::systems::titleScreen(back);
    EXPECT_FALSE(back.screens.titleSettingsSelected);
    EXPECT_EQ(back.engine.oam[0].y, playerRowY);
    EXPECT_EQ(back.flow.gameState, GameState::TITLE_SCREEN);
}

// (13) A paused round opens the screen with A, and an unpaused one does not - the same button
// rotates a piece there.
TEST(SettingsScreen, PausedRoundOpensWithConfirm) {
    {
        GameContext game;
        game.flow.gameState = GameState::NORMAL_GAMEPLAY;
        game.flow.paused    = true;
        press(game, {Action::Confirm});
        EXPECT_TRUE(kirpich::systems::handleStartSelect(game));
        EXPECT_EQ(game.flow.gameState, GameState::SETTINGS);
        EXPECT_EQ(game.screens.settingsReturn, GameState::NORMAL_GAMEPLAY);
    }
    {
        GameContext game;
        game.flow.gameState = GameState::NORMAL_GAMEPLAY;
        game.flow.paused    = false;
        press(game, {Action::Confirm});
        EXPECT_TRUE(kirpich::systems::handleStartSelect(game));
        EXPECT_EQ(game.flow.gameState, GameState::NORMAL_GAMEPLAY);
    }
    // A demo is running: recorded input cannot reach the screen any more than it can pause.
    {
        GameContext game;
        game.flow.gameState   = GameState::NORMAL_GAMEPLAY;
        game.flow.paused      = true;
        game.demo.activeDemo  = kirpich::ActiveDemo::TYPE_A;
        press(game, {Action::Confirm});
        EXPECT_TRUE(kirpich::systems::handleStartSelect(game));
        EXPECT_EQ(game.flow.gameState, GameState::NORMAL_GAMEPLAY);
    }
}

// ── A visit to a screen a row opens ───────────────────────────────────────────────────────────────

// (11c) The screens the enhancement rows open are drawn as layers, like the settings screen, and write
// neither the map nor the objects while they are up, so closing the settings screen finds the caller's
// screen exactly as it was: from a paused round, the paused screen, its objects and the live map. Swept
// over the ghost screen and the new-modes screen, the two kinds of screen these rows open.
TEST(SettingsScreen, AVisitToAnEnhancementScreenLeavesTheCallerExactly) {
    for (const SettingsRow visited : {SettingsRow::GHOST_PIECE, SettingsRow::NEW_MODES}) {
        GameContext         game;
        GameStateDispatcher dispatcher;
        Probe               probe;
        const auto          wiring = probe.wiring();
        kirpich::systems::installSettingsHandlers(dispatcher, wiring);
        kirpich::systems::installEnhancementScreens(dispatcher, probe.settings, {}, wiring);

        game.flow.gameState    = GameState::NORMAL_GAMEPLAY;
        game.flow.paused       = true;
        game.display.displayed = DisplayedMap::SECOND;
        for (int row = 0; row < kScreenRows; ++row) {
            for (int col = 0; col < kScreenCols; ++col) {
                game.display.map[row][col]       = 0xA0;
                game.display.secondMap[row][col] = static_cast<std::uint8_t>(row + col);
            }
        }
        game.engine.oam[7] = kirpich::OamEntry{.y = 0x60, .x = 0x30, .tile = 0x11};
        const BackgroundMap liveBefore   = game.display.map;
        const BackgroundMap pausedBefore = game.display.secondMap;
        const auto          oamBefore    = game.engine.oam;

        kirpich::systems::openSettings(game);
        game.screens.settingsRow = visited;
        dispatcher.tick(game, actionSet({Action::Confirm}));  // opens the row's screen
        dispatcher.tick(game, retropp::ActionSet{});          // a frame of it
        ASSERT_NE(game.flow.gameState, GameState::SETTINGS) << "row " << int(visited);
        EXPECT_TRUE(game.display.secondMap == pausedBefore) << "the visited screen writes no map";
        EXPECT_TRUE(game.display.map == liveBefore) << "row " << int(visited);

        dispatcher.tick(game, actionSet({Action::Back}));  // back to the settings screen
        ASSERT_EQ(game.flow.gameState, GameState::SETTINGS) << "row " << int(visited);
        EXPECT_EQ(game.screens.settingsRow, visited) << "the cursor is on the row that opened it";
        dispatcher.tick(game, retropp::ActionSet{});
        dispatcher.tick(game, actionSet({Action::Back}));  // and out

        EXPECT_EQ(game.flow.gameState, GameState::NORMAL_GAMEPLAY);
        EXPECT_TRUE(game.flow.paused);
        EXPECT_TRUE(game.display.secondMap == pausedBefore) << "row " << int(visited);
        EXPECT_TRUE(game.display.map == liveBefore) << "row " << int(visited);
        EXPECT_TRUE(game.engine.oam == oamBefore) << "row " << int(visited);
        EXPECT_EQ(game.display.displayed, DisplayedMap::SECOND);
    }
}

// ── The mouse ─────────────────────────────────────────────────────────────────────────────────────

// (14) The back arrow is drawn while the mouse is over the picture - from the frame it first moves
// there, or from the opening frame when it is there already - and not once it leaves.
TEST(SettingsScreen, TheBackArrowIsDrawnOnlyWhileTheMouseIsHere) {
    GameContext game;
    Probe       probe;
    const auto  wiring = probe.wiring();
    const auto  arrow  = kirpich::render::BackButton(true, markedAtlas(), 0);
    ASSERT_EQ(arrow.size(), 1u);

    openFrom(game, wiring, GameState::TITLE_SCREEN);
    EXPECT_EQ(game.screens.settingsMouseHere, kirpich::kFingerIsThePointer);
    EXPECT_EQ(has(drawn(game, probe.settings), arrow), kirpich::kFingerIsThePointer)
        << "no mouse, no arrow - but a finger is here from the opening";

    press(game, {});
    game.joypad.pointer = mouseAt(60, 20);
    kirpich::systems::settingsScreen(game, wiring);
    EXPECT_TRUE(game.screens.settingsMouseHere);
    EXPECT_TRUE(has(drawn(game, probe.settings), arrow));
    EXPECT_EQ(game.flow.gameState, GameState::SETTINGS) << "moving is not going back";

    game.joypad.pointer = PointerState{};  // off the picture
    kirpich::systems::settingsScreen(game, wiring);
    EXPECT_EQ(game.screens.settingsMouseHere, kirpich::kFingerIsThePointer);
    EXPECT_EQ(has(drawn(game, probe.settings), arrow), kirpich::kFingerIsThePointer);

    // Already over the picture as the screen opens: the arrow is there from the first frame.
    GameContext here;
    here.joypad.pointer = PointerState{.cursor = {60, 20}, .onScreen = true};
    openFrom(here, wiring, GameState::TITLE_SCREEN);
    EXPECT_TRUE(here.screens.settingsMouseHere);
    EXPECT_TRUE(has(drawn(here, probe.settings), arrow));
}

// (15) The right button anywhere over the picture, and a click on the back arrow, leave as B does: the
// caller's screen back, the caller's state next, the screen change cued.
TEST(SettingsScreen, TheRightButtonAndTheBackArrowLeave) {
    for (const PointerState mouse : {mouseAt(90, 70, false, true), mouseAt(8, 8, true)}) {
        GameContext game;
        Probe       probe;
        const auto  wiring = probe.wiring();
        game.flow.gameState = GameState::NORMAL_GAMEPLAY;
        game.flow.timer1    = 42;
        kirpich::systems::openSettings(game);

        game.audioCues = kirpich::systems::AudioCues{};
        press(game, {});
        game.joypad.pointer = mouse;
        kirpich::systems::settingsScreen(game, wiring);

        EXPECT_EQ(game.flow.gameState, GameState::NORMAL_GAMEPLAY);
        EXPECT_FALSE(game.screens.settingsOpen);
        EXPECT_EQ(game.flow.timer1, 42) << "the caller's screen is put back";
        EXPECT_EQ(game.audioCues.square, kirpich::SquareSfxId::CHANGE_SCREEN);
    }
}

// (16) A click on a page arrow turns to the page it points at, the cursor on that page's first row in
// either direction, with the menu move; the first page's up arrow opens the About page. A click where no arrow is
// drawn turns nothing and cues nothing.
TEST(SettingsScreen, AClickOnAPageArrowTurnsThePage) {
    GameContext game;
    Probe       probe;
    const auto  wiring = probe.wiring();
    openFrom(game, wiring, GameState::TITLE_SCREEN);

    const auto click = [&](int x, int y) {
        game.audioCues = kirpich::systems::AudioCues{};
        press(game, {});
        game.joypad.pointer = mouseAt(x, y, true);
        kirpich::systems::settingsScreen(game, wiring);
    };

    click(kPageArrowX + 3, kPageUpY + 3);  // the first page's up arrow: the About page
    EXPECT_EQ(game.screens.settingsRow, SettingsRow::DISPLAY);
    EXPECT_EQ(game.audioCues.square, kirpich::SquareSfxId::CHANGE_SCREEN);
    EXPECT_EQ(game.flow.gameState, GameState::ABOUT_SCREEN);
    game.flow.gameState = GameState::SETTINGS;

    click(kPageArrowX + 3, kPageDownY + 3);
    EXPECT_EQ(game.screens.settingsRow, SettingsRow::GHOST_PIECE);
    EXPECT_EQ(game.audioCues.square, kirpich::SquareSfxId::TINK);

    click(kPageArrowX, kPageDownY);
    click(kPageArrowX + 7, kPageDownY + 7);
    EXPECT_EQ(game.screens.settingsRow, SettingsRow::RESET_SCORES) << "the last page";

    click(kPageArrowX + 3, kPageDownY + 3);  // the last page has no down arrow
    EXPECT_EQ(game.screens.settingsRow, SettingsRow::RESET_SCORES);
    EXPECT_EQ(game.audioCues.square, kirpich::SquareSfxId::NONE);

    // Up from the last row of the last page lands on the first row of the page before it.
    game.screens.settingsRow = SettingsRow::RESET_ALL;
    click(kPageArrowX + 3, kPageUpY + 3);
    EXPECT_EQ(game.screens.settingsRow, SettingsRow::NAME_DIGITS);
    EXPECT_EQ(game.audioCues.square, kirpich::SquareSfxId::TINK);

    // A click beside an arrow is not on it.
    click(kPageArrowX + 8, kPageUpY + 3);
    EXPECT_EQ(game.screens.settingsRow, SettingsRow::NAME_DIGITS);
}

// (17) Moving onto a row puts the cursor there, shown at once with the blink armed, and cues nothing;
// a row holds the screen's whole width and the line above and below its own, so the mouse finds a row
// anywhere between the heading and the down arrow. Swept over every row on every page.
TEST(SettingsScreen, MovingOntoARowPutsTheCursorThere) {
    GameContext game;
    Probe       probe;
    const auto  wiring = probe.wiring();
    openFrom(game, wiring, GameState::TITLE_SCREEN);

    for (std::uint8_t i = 0; i < kirpich::kSettingsRowCount; ++i) {
        const auto row = static_cast<SettingsRow>(i);
        for (const int dy : {-8, 0, 15}) {
            game.screens.settingsRow   = kirpich::kSettingsFirstRowOfPage[kirpich::settingsPageOf(row)];
            game.screens.cursorVisible = false;
            game.flow.timer1           = 3;
            game.audioCues             = kirpich::systems::AudioCues{};
            press(game, {});
            game.joypad.pointer = mouseAt(i % 2 == 0 ? 0 : 159, layout::rowY(row) + dy);
            kirpich::systems::settingsScreen(game, wiring);

            EXPECT_EQ(game.screens.settingsRow, row) << "row " << int{i} << " dy " << dy;
            EXPECT_TRUE(game.screens.cursorVisible);
            EXPECT_EQ(game.flow.timer1, kBlinkFrames);
            EXPECT_EQ(game.audioCues.square, kirpich::SquareSfxId::NONE);
            EXPECT_EQ(game.flow.gameState, GameState::SETTINGS) << "moving opens nothing";
        }
    }

    // Above the first row's band - the heading - the cursor stays where it is.
    game.screens.settingsRow = SettingsRow::CONTROLS;
    press(game, {});
    game.joypad.pointer = mouseAt(60, kTitleY + 4);
    kirpich::systems::settingsScreen(game, wiring);
    EXPECT_EQ(game.screens.settingsRow, SettingsRow::CONTROLS);
}

// (18) A click on a row does what A does there: a row that opens a screen opens it - its right arrow
// is part of the row - an action row asks its question, and a locked row does nothing and cues nothing.
TEST(SettingsScreen, AClickOnARowDoesWhatADoes) {
    struct Case {
        SettingsRow row;
        int         x;
        GameState   opens;
    };
    for (const Case& c : {Case{SettingsRow::DISPLAY, 40, GameState::DISPLAY_SETTINGS},
                          Case{SettingsRow::CONTROLS, kRightArrowX + 4, GameState::CONTROLS_SETTINGS},
                          Case{SettingsRow::EXIT_GAME, 60, GameState::RESET_CONFIRM},
                          Case{SettingsRow::FIXES, 60, GameState::FIXES_SCREEN},
                          Case{SettingsRow::RESET_ALL, 10, GameState::RESET_CONFIRM}}) {
        GameContext game;
        Probe       probe;
        const auto  wiring = probe.wiring();
        openFrom(game, wiring, GameState::TITLE_SCREEN);
        game.screens.settingsRow = kirpich::kSettingsFirstRowOfPage[kirpich::settingsPageOf(c.row)];

        press(game, {});
        game.joypad.pointer = mouseAt(c.x, layout::rowY(c.row) + 2, true);
        kirpich::systems::settingsScreen(game, wiring);

        EXPECT_EQ(game.flow.gameState, c.opens) << "row " << int(c.row);
        EXPECT_EQ(game.screens.settingsRow, c.row) << "the row is kept for the way back";
        EXPECT_EQ(game.audioCues.square, kirpich::SquareSfxId::CHANGE_SCREEN);
        if (c.row == SettingsRow::EXIT_GAME) {
            EXPECT_EQ(game.screens.pendingConfirm, kirpich::ConfirmAction::EXIT_GAME);
        }
        if (c.row == SettingsRow::RESET_ALL) {
            EXPECT_EQ(game.screens.pendingConfirm, kirpich::ConfirmAction::ERASE_EVERYTHING);
            EXPECT_FALSE(game.screens.confirmRight);
        }
    }

    // The locked palette row: the click puts the cursor there, and nothing else happens.
    GameContext game;
    Probe       probe;
    probe.settings.dmg.enabled = kirpich::DmgEnabled::ALL;
    const auto wiring          = probe.wiring();
    openFrom(game, wiring, GameState::TITLE_SCREEN);
    game.audioCues = kirpich::systems::AudioCues{};
    press(game, {});
    game.joypad.pointer = mouseAt(40, kSecondY, true);
    kirpich::systems::settingsScreen(game, wiring);
    EXPECT_EQ(game.screens.settingsRow, SettingsRow::PALETTE);
    EXPECT_EQ(game.flow.gameState, GameState::SETTINGS);
    EXPECT_EQ(game.audioCues.square, kirpich::SquareSfxId::NONE);
}

// ── The parts beside the rows ─────────────────────────────────────────────────────────────────────

// The screen with the cursor on `row`, through `ramp`, over a paused two-player round or not.
Sprites drawnOn(SettingsRow row, const Settings& settings, std::uint8_t ramp = 0, bool overTwoPlayerRound = false) {
    GameContext game;
    game.screens.settingsRow = row;
    if (overTwoPlayerRound) {
        game.screens.settingsOpen   = true;
        game.screens.settingsReturn = GameState::TWO_PLAYER_GAME;
    }
    return drawn(game, settings, markedAtlas(), ramp);
}

// The page arrows drawn: every sprite in the arrows' column above the heading or below the body.
Sprites pageArrows(const Sprites& sprites) {
    Sprites arrows;
    for (const retropp::Sprite& s : sprites) {
        if (s.x == kPageArrowX && (s.y == kPageUpY || s.y == kPageDownY)) arrows.push_back(s);
    }
    return arrows;
}

// Every sprite on the line at y.
Sprites lineAt(const Sprites& sprites, int y) {
    Sprites line;
    for (const retropp::Sprite& s : sprites) {
        if (s.y == y) line.push_back(s);
    }
    return line;
}

// (19) The page arrow is the game's own selector tile stood on end, and it points at the page that is
// actually there. It is turned rather than flipped, because no flip stands a sideways triangle upright.
TEST(SettingsScreen, PageArrowIsTheSelectorTurnedAQuarter) {
    constexpr std::uint8_t kSelectorTile = 0x58;
    const TileAtlas        atlas         = markedAtlas();
    const auto             expected      = kirpich::render::resolveSpriteTile(
        kSelectorTile, kirpich::TileSheet::COPYRIGHT_TITLE, false, atlas, 0);

    // The first page: two arrows, up to the About page and down to the page below it; the down one turned to
    // point down.
    {
        const auto arrows = pageArrows(drawnOn(SettingsRow::DISPLAY, Settings{}));
        ASSERT_EQ(arrows.size(), 2u);
        const auto& down = arrows[0].y == kPageDownY ? arrows[0] : arrows[1];
        EXPECT_EQ(down.y, kPageDownY);
        EXPECT_EQ(down.tile, expected.cell) << "the game's own selector, not a new tile";
        EXPECT_EQ(down.atlas, expected.atlas);
        EXPECT_EQ(down.palette, expected.palette);
        EXPECT_EQ(down.rotation, retropp::Rotation::Rot90);
        EXPECT_FALSE(down.flipX) << "a flip cannot stand it up; the rotation does";
    }

    // The last page: one arrow, turned the other way.
    {
        const auto arrows = pageArrows(drawnOn(SettingsRow::RESET_SCORES, Settings{}));
        ASSERT_EQ(arrows.size(), 1u);
        EXPECT_EQ(arrows[0].tile, expected.cell);
        EXPECT_EQ(arrows[0].rotation, retropp::Rotation::Rot270)
            << "the two page arrows are the same tile turned opposite ways";
    }

    // A page between the first and the last - the name-digits row's, which holds that row alone -
    // carries both.
    {
        const auto arrows = pageArrows(drawnOn(SettingsRow::NAME_DIGITS, Settings{}));
        ASSERT_EQ(arrows.size(), 2u);
        EXPECT_NE(arrows[0].rotation, arrows[1].rotation);
    }

    // Whichever ramp is on, the arrow is colored by that ramp's object palette.
    for (std::uint8_t ramp = 0; ramp < kShadeRampCount; ++ramp) {
        const auto arrows = pageArrows(drawnOn(SettingsRow::DISPLAY, Settings{}, ramp));
        ASSERT_EQ(arrows.size(), 2u);
        for (const auto& arrow : arrows) {
            EXPECT_EQ(arrow.palette, static_cast<retropp::PaletteId>(70 + ramp)) << "ramp " << +ramp;
        }
    }
}

// (19a) Where the page arrows stand, which is what they mean. An arrow drawn over a screen's text says
// the TEXT moves; an arrow above the heading says the SCREEN does. The up arrow therefore sits above
// the heading and the down arrow below the body, both taken from one place so the settings screen and
// the screens it opens cannot disagree about it.
TEST(SettingsScreen, PageUpArrowStandsAboveTheHeading) {
    const auto up = pageArrows(drawnOn(SettingsRow::RESET_SCORES, Settings{}));
    ASSERT_EQ(up.size(), 1u);
    EXPECT_EQ(up[0].rotation, retropp::Rotation::Rot270);
    EXPECT_LT(up[0].y, kTitleY)
        << "the page-up arrow stands above the heading, or it reads as the page's text scrolling";

    const auto first = pageArrows(drawnOn(SettingsRow::DISPLAY, Settings{}));
    ASSERT_EQ(first.size(), 2u);
    const auto& down = first[0].rotation == retropp::Rotation::Rot90 ? first[0] : first[1];
    EXPECT_EQ(down.rotation, retropp::Rotation::Rot90);
    EXPECT_GT(down.y, kTitleY);

    // The up arrow's row is derived from the heading's rather than written as a number of its own,
    // which is what stops a screen placing one under its heading.
    EXPECT_EQ(kirpich::systems::kPageUpArrowRow + 1, kirpich::systems::kScreenTitleRow);
}

// (19b) The rotation note: "(rotating)" on the empty line under the palette row, from the label column,
// dimmed through the ramp in use - drawn exactly while the palette row's page is shown and a round's
// palette follows its level, every mode but OFF.
TEST(SettingsScreen, TheRotationNoteStandsUnderThePaletteRow) {
    constexpr std::string_view kNote  = "(rotating)";
    constexpr int              kNoteX = 24;  // column 3
    constexpr int              kNoteY = 72;  // line 9, under the palette row on line 8
    constexpr std::uint8_t     kRamp  = 5;
    const TileAtlas            atlas  = markedAtlas();

    for (std::size_t mode = 0; mode < kirpich::kPaletteRotationCount; ++mode) {
        const Settings s{.paletteRotation = static_cast<kirpich::PaletteRotation>(mode)};
        const bool     shown = s.paletteRotation != kirpich::PaletteRotation::OFF;

        // The palette row's own page, with the cursor on any of its rows.
        for (const SettingsRow row : {SettingsRow::DISPLAY, SettingsRow::PALETTE, SettingsRow::CONTROLS}) {
            const auto note = lineAt(drawnOn(row, s, kRamp), kNoteY);
            ASSERT_EQ(note.size(), shown ? kNote.size() : 0u) << "mode " << mode;
            for (std::size_t i = 0; i < note.size(); ++i) {
                EXPECT_EQ(note[i].x, kNoteX + static_cast<int>(i) * 8) << "glyph " << i;
                EXPECT_EQ(note[i].palette, static_cast<retropp::PaletteId>(300 + kRamp)) << "glyph " << i;
            }
            if (shown) {
                EXPECT_TRUE(has(note, kirpich::render::DimGlyphs(kNote, kNoteX, kNoteY, 8, atlas, kRamp)));
                EXPECT_EQ(note.front().atlas, atlas.glyphExtras);
                EXPECT_EQ(note.front().tile, kirpich::render::kOpenParenCell);
                EXPECT_EQ(note.back().tile, kirpich::render::kCloseParenCell);
            }
        }

        // Any other page draws nothing there, whatever the rotation.
        for (const SettingsRow row : {SettingsRow::GHOST_PIECE, SettingsRow::NAME_DIGITS, SettingsRow::RESET_SCORES}) {
            EXPECT_TRUE(lineAt(drawnOn(row, s, kRamp), kNoteY).empty()) << "mode " << mode;
        }
    }

    // The line it takes is empty: the palette row is on line 8 and the next row three lines on.
    EXPECT_EQ(kirpich::systems::settingsRowLine(SettingsRow::PALETTE), 8u);
    EXPECT_EQ(kirpich::systems::settingsRowLine(SettingsRow::CONTROLS), 11u);
}

// (19c) The DMG note: "(dmg mode)" on the empty line under the display row, from the label column,
// dimmed through the ramp in use - drawn exactly while the display row's page is shown and the DMG look
// is not OFF. It stands on a line of its own beside the rotation note, so both can show at once.
TEST(SettingsScreen, TheDmgNoteStandsUnderTheDisplayRow) {
    constexpr std::string_view kNote  = "(dmg mode)";
    constexpr int              kNoteX = 24;  // column 3
    constexpr int              kNoteY = 48;  // line 6, under the display row on line 5
    constexpr std::uint8_t     kRamp  = 5;
    const TileAtlas            atlas  = markedAtlas();

    // The note is the run drawn dimmed from (24, 48): every glyph it spells, the space drawing nothing.
    const Sprites expected = kirpich::render::DimGlyphs(kNote, kNoteX, kNoteY, 8, atlas, kRamp);
    ASSERT_EQ(expected.size(), kNote.size() - 1) << "the space keeps its place and draws nothing";

    for (const bool modeOn : {false, true}) {
        Settings s;
        s.dmg.enabled = modeOn ? kirpich::DmgEnabled::CUSTOM : kirpich::DmgEnabled::OFF;

        for (const SettingsRow row : {SettingsRow::DISPLAY, SettingsRow::PALETTE, SettingsRow::CONTROLS}) {
            const auto note = lineAt(drawnOn(row, s, kRamp), kNoteY);
            ASSERT_EQ(note.size(), modeOn ? expected.size() : 0u);
            for (std::size_t i = 0; i < note.size(); ++i) {
                EXPECT_EQ(note[i].key.value, expected[i].key.value) << "glyph " << i;
                EXPECT_EQ(note[i].tile, expected[i].tile) << "glyph " << i;
                EXPECT_EQ(note[i].palette, static_cast<retropp::PaletteId>(300 + kRamp)) << "glyph " << i;
            }
            if (modeOn) {
                EXPECT_EQ(note.front().x, kNoteX);
                EXPECT_EQ(note.back().x, kNoteX + static_cast<int>(kNote.size() - 1) * 8);
                EXPECT_EQ(note.front().tile, kirpich::render::kOpenParenCell);
                EXPECT_EQ(note.back().tile, kirpich::render::kCloseParenCell);
            }
        }

        for (const SettingsRow row : {SettingsRow::GHOST_PIECE, SettingsRow::NAME_DIGITS, SettingsRow::RESET_SCORES}) {
            EXPECT_TRUE(lineAt(drawnOn(row, s, kRamp), kNoteY).empty());
        }
    }

    // With the look on, its tint off, and a rotation running, both notes stand, on their two lines.
    Settings both{.paletteRotation = kirpich::PaletteRotation::HOTTER};
    both.dmg = kirpich::DmgMode{.enabled = kirpich::DmgEnabled::CUSTOM, .custom = {.tint = false}};
    const Sprites sprites = drawnOn(SettingsRow::PALETTE, both, kRamp);
    EXPECT_FALSE(lineAt(sprites, kNoteY).empty());
    EXPECT_FALSE(lineAt(sprites, 72).empty());
}

// (19d) While the DMG look's tint holds the palette, "(dmg tint)" stands where "(rotating)" would, on
// the line under the palette row, and the rotation note is not drawn whatever the rotation; the palette
// row's label is drawn dimmed in its place on the row. Neither is drawn on any other page, nor while
// the tint is not drawn.
TEST(SettingsScreen, TheDmgTintNoteTakesTheRotationNotesPlace) {
    constexpr std::string_view kNote  = "(dmg tint)";
    constexpr int              kNoteX = 24;  // column 3
    constexpr int              kNoteY = 72;  // line 9, under the palette row on line 8
    constexpr int              kRowY  = 64;  // line 8, the palette row
    constexpr std::uint8_t     kRamp  = 5;
    const TileAtlas            atlas  = markedAtlas();

    Settings locked{.paletteRotation = kirpich::PaletteRotation::HOTTER};
    locked.dmg.enabled = kirpich::DmgEnabled::ALL;

    for (const SettingsRow row : {SettingsRow::DISPLAY, SettingsRow::PALETTE, SettingsRow::CONTROLS}) {
        const Sprites sprites  = drawnOn(row, locked, kRamp);
        const auto    note     = lineAt(sprites, kNoteY);
        const Sprites expected = kirpich::render::DimGlyphs(kNote, kNoteX, kNoteY, 8, atlas, kRamp);
        ASSERT_EQ(note.size(), expected.size()) << "the tint note alone, the rotation note gone";
        for (std::size_t i = 0; i < note.size(); ++i) {
            EXPECT_EQ(note[i].key.value, expected[i].key.value) << "glyph " << i;
            EXPECT_EQ(note[i].tile, expected[i].tile) << "glyph " << i;
            EXPECT_EQ(note[i].palette, static_cast<retropp::PaletteId>(300 + kRamp));
        }
        EXPECT_TRUE(has(sprites, kirpich::render::DimGlyphs("palette", kNoteX, kRowY, 8, atlas, kRamp)))
            << "the label dimmed";
    }

    for (const SettingsRow row : {SettingsRow::GHOST_PIECE, SettingsRow::RESET_SCORES}) {
        EXPECT_TRUE(lineAt(drawnOn(row, locked, kRamp), kNoteY).empty());
    }

    // The tint not drawn: no tint note, the label plain, and the rotation note is back.
    Settings open = locked;
    open.dmg = kirpich::DmgMode{.enabled = kirpich::DmgEnabled::CUSTOM, .custom = {.tint = false}};
    const Sprites sprites = drawnOn(SettingsRow::PALETTE, open, kRamp);
    EXPECT_TRUE(has(sprites, kirpich::render::DimGlyphs("(rotating)", kNoteX, kNoteY, 8, atlas, kRamp)));
    EXPECT_TRUE(has(sprites, kirpich::render::Glyphs("palette", kNoteX, kRowY, 8, atlas, kRamp)));
    EXPECT_FALSE(has(sprites, kirpich::render::DimGlyphs("palette", kNoteX, kRowY, 8, atlas, kRamp)));
}

// (19e) Over a two-player round the ghost row's label is drawn dimmed on its own line, on the page that
// holds it, whatever the palette is doing; under no round it is drawn plain, and no other label dims.
TEST(SettingsScreen, TheLockedGhostRowsLabelIsDimmed) {
    constexpr std::uint8_t kRamp = 5;
    const TileAtlas        atlas = markedAtlas();
    const Sprites dim   = kirpich::render::DimGlyphs("ghost", 24, 40, 8, atlas, kRamp);  // column 3, line 5
    const Sprites plain = kirpich::render::Glyphs("ghost", 24, 40, 8, atlas, kRamp);

    for (const SettingsRow row : {SettingsRow::GHOST_PIECE, SettingsRow::NEW_MODES}) {
        const Sprites over = drawnOn(row, Settings{}, kRamp, true);
        EXPECT_TRUE(has(over, dim));
        EXPECT_FALSE(has(over, plain));
        EXPECT_TRUE(has(over, kirpich::render::Glyphs("new modes", 24, 64, 8, atlas, kRamp)))
            << "only the locked row dims";

        const Sprites alone = drawnOn(row, Settings{}, kRamp, false);
        EXPECT_TRUE(has(alone, plain));
        EXPECT_FALSE(has(alone, dim));
    }
    EXPECT_TRUE(has(drawnOn(SettingsRow::PALETTE, Settings{}, kRamp, true),
                    kirpich::render::Glyphs("palette", 24, 64, 8, atlas, kRamp)));
}

// (19f) The notes' parentheses: each plane against its art, both in the extras sheet after the asterisk
// and the colon, and every font form drawing them from there through its own palette.
TEST(SettingsScreen, TheParenthesesDrawFromTheExtrasSheet) {
    EXPECT_EQ(kirpich::render::kOpenParenCell, 2);
    EXPECT_EQ(kirpich::render::kCloseParenCell, 3);

    // Two-pixel strokes over rows 0-6: the opening one bows left, the closing one right.
    constexpr std::array<int, 7> kOpenLeft{4, 3, 2, 2, 2, 3, 4};
    constexpr std::array<int, 7> kCloseLeft{2, 3, 4, 4, 4, 3, 2};
    const auto open  = kirpich::render::openParenIndices();
    const auto close = kirpich::render::closeParenIndices();
    const auto sheet = kirpich::render::glyphExtraSheet();
    for (std::size_t row = 0; row < 8; ++row) {
        for (std::size_t col = 0; col < 8; ++col) {
            const auto inks = [&](const std::array<int, 7>& left) {
                return row < 7 && (static_cast<int>(col) == left[row] ||
                                   static_cast<int>(col) == left[row] + 1);
            };
            EXPECT_EQ(open[row * 8 + col], inks(kOpenLeft) ? 0 : 1) << row << "," << col;
            EXPECT_EQ(close[row * 8 + col], inks(kCloseLeft) ? 0 : 1) << row << "," << col;
            EXPECT_EQ(sheet[row * kirpich::render::kGlyphExtraSheetWidth + 16 + col], open[row * 8 + col]) << "cell 2 " << row << "," << col;
            EXPECT_EQ(sheet[row * kirpich::render::kGlyphExtraSheetWidth + 24 + col], close[row * 8 + col]) << "cell 3 " << row << "," << col;
        }
    }

    TileAtlas atlas;
    atlas.glyphExtras                    = static_cast<retropp::AtlasId>(55);
    atlas.palettes[0].fontSprite         = static_cast<retropp::PaletteId>(1);
    atlas.palettes[0].fontSpriteDim      = static_cast<retropp::PaletteId>(2);
    atlas.palettes[0].fontSpriteSelected = static_cast<retropp::PaletteId>(3);
    struct Form {
        Sprites            sprites;
        retropp::PaletteId palette;
    };
    for (const Form& f : {Form{kirpich::render::Glyphs("()", 0, 0, 8, atlas, 0), static_cast<retropp::PaletteId>(1)},
                          Form{kirpich::render::DimGlyphs("()", 0, 0, 8, atlas, 0), static_cast<retropp::PaletteId>(2)},
                          Form{kirpich::render::SelectedGlyphs("()", 0, 0, 8, atlas, 0),
                               static_cast<retropp::PaletteId>(3)}}) {
        ASSERT_EQ(f.sprites.size(), 2u);
        EXPECT_EQ(f.sprites[0].atlas, atlas.glyphExtras);
        EXPECT_EQ(f.sprites[0].tile, kirpich::render::kOpenParenCell);
        EXPECT_EQ(f.sprites[1].atlas, atlas.glyphExtras);
        EXPECT_EQ(f.sprites[1].tile, kirpich::render::kCloseParenCell);
        EXPECT_EQ(f.sprites[0].palette, f.palette);
        EXPECT_EQ(f.sprites[1].palette, f.palette);
    }
}

}  // namespace
