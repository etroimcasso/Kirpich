// The settings screen and its reset confirm — behavioral tests over src/systems/settings_screen.h.
//
// Device-free: the four handlers are pure logic over the game-state aggregate and the wiring's
// seams. These screens are the port's own, so every asserted value comes from the surface's stated
// contract rather than from tetris.asm — with two exceptions that do come from the cartridge and are
// asserted as such: the blink interval the selection screens use, and the title screen's own
// player-count laws, which the third item must leave alone.

#include <gtest/gtest.h>

#include <cstdint>
#include <initializer_list>
#include <string_view>
#include <utility>
#include <variant>

#include <kirpich/action.h>
#include <kirpich/char_tile.h>
#include <kirpich/game_state.h>

#include "render/components/glyphs.h"
#include "render/screens/settings/reset_confirm.h"
#include "render/tile_atlas.h"
#include "retropp/input.h"
#include "state/demo_state.h"
#include "state/display_state.h"
#include "state/high_score_state.h"
#include "state/screen_ui_state.h"
#include "state/settings.h"
#include "systems/game_context.h"
#include "systems/game_state_dispatcher.h"
#include "systems/gameplay.h"
#include "systems/settings_screen.h"
#include "systems/title_screens.h"

namespace {

using kirpich::BackgroundMap;
using kirpich::CharTile;
using kirpich::DisplayedMap;
using kirpich::GameState;
using kirpich::HighScoreState;
using kirpich::Action;
using kirpich::Settings;
using kirpich::SettingsRow;
using kirpich::systems::GameContext;
using kirpich::systems::GameStateDispatcher;
using kirpich::systems::SettingsWiring;

// The layout the screen draws, pinned here so a move shows up as a test change rather than silently.
constexpr std::size_t kTitleRow = 2;
constexpr std::size_t kTitleCol = 5;  // "settings 1" - ten cells, centred in twenty
constexpr std::size_t kDisplayRow  = 5;
constexpr std::size_t kPaletteRow  = 8;
constexpr std::size_t kControlsRow = 11;
constexpr std::size_t kExitRow     = 14;  // the last row of the first page
constexpr std::size_t kGhostRow    = 5;   // the second page's first row
constexpr std::size_t kNewModesRow = 8;   // its second
constexpr std::size_t kFixesRow    = 11;  // its third
constexpr std::size_t kStatsRow    = 14;  // and its fourth
constexpr std::size_t kResetRow    = 5;   // the third page's only row
constexpr std::size_t kLabelCol = 3;
constexpr std::size_t kValueStart = kirpich::systems::kOptionValueCol;  // values start here
constexpr std::size_t kCursorCol = 1;
constexpr std::size_t kScreenRows = 18;
constexpr std::size_t kScreenCols = 20;

// The confirm's lines and its answers' columns, in pixels.
constexpr int kConfirmTitleY  = 16;
constexpr int kConfirmFirstY  = 40;
constexpr int kConfirmSecondY = 56;
constexpr int kConfirmAnswerY = 88;
constexpr int kNoX            = 48;
constexpr int kYesX           = 96;

// The interval the game's own selection screens blink their cursors on (tetris.asm:3597-3608).
constexpr std::uint8_t kBlinkFrames = 16;

constexpr auto kSpace = static_cast<std::uint8_t>(CharTile::SPACE);
constexpr auto kCursor = static_cast<std::uint8_t>(CharTile::HYPHEN);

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

// Compare a run of map cells against the glyphs they should hold. The expected side names CharTile
// enumerators rather than running the encoder, so a wrong encoding cannot agree with itself.
void expectGlyphs(const BackgroundMap& map, std::size_t row, std::size_t col,
                  std::initializer_list<CharTile> expected) {
    std::size_t i = 0;
    for (const CharTile tile : expected) {
        EXPECT_EQ(map[row][col + i], static_cast<std::uint8_t>(tile))
            << "row " << row << " col " << (col + i);
        ++i;
    }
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
        };
    }
};

// A context sitting on the settings screen, opened from `from`, with the caller's map filled with a
// recognisable pattern so a restore can be checked cell by cell.
void openFrom(GameContext& game, const SettingsWiring& wiring, GameState from) {
    game.flow.gameState = from;
    kirpich::systems::openSettings(game);
    kirpich::systems::initSettingsScreen(game, wiring);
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
// caller. It does not paint - the init does that on the next tick.
TEST(SettingsScreen, OpeningRemembersTheCaller) {
    for (const GameState caller : {GameState::TITLE_SCREEN, GameState::NORMAL_GAMEPLAY}) {
        GameContext game;
        game.flow.gameState = caller;
        const BackgroundMap before = game.display.map;

        kirpich::systems::openSettings(game);

        EXPECT_EQ(game.flow.gameState, GameState::INIT_SETTINGS);
        EXPECT_EQ(game.screens.settingsReturn, caller);
        EXPECT_TRUE(game.display.map == before) << "opening must not paint";
    }
}

// ── The screen itself ─────────────────────────────────────────────────────────────────────────────

// (2) The init saves what it is about to cover, empties the object buffer, paints, and enters the
// screen's own state with the cursor at the top.
TEST(SettingsScreen, InitSavesTheCallerScreenAndPaints) {
    GameContext game;
    Probe       probe;
    const auto  wiring = probe.wiring();

    // A recognisable caller screen and a live object.
    game.display.map[0][0]  = 0x77;
    game.display.map[17][19] = 0x88;
    game.engine.oam[0].tile = 0x58;
    game.engine.oam[0].y    = 0x80;
    game.flow.timer1        = 99;
    const BackgroundMap callerMap = game.display.map;

    openFrom(game, wiring, GameState::TITLE_SCREEN);

    EXPECT_TRUE(game.screens.savedMap == callerMap);
    EXPECT_EQ(game.screens.savedOam[0].tile, 0x58);
    EXPECT_EQ(game.screens.savedTimer1, 99);

    // The buffer is emptied, so the caller's objects do not sit over this screen.
    EXPECT_EQ(game.engine.oam[0].tile, 0u);
    EXPECT_EQ(game.engine.oam[0].y, 0u);

    EXPECT_EQ(game.screens.settingsRow, SettingsRow::DISPLAY);
    EXPECT_TRUE(game.screens.cursorVisible);
    EXPECT_EQ(game.flow.timer1, kBlinkFrames);
    EXPECT_EQ(game.flow.gameState, GameState::SETTINGS);
}

// (3) The painted screen, cell for cell: the title, the four labels, the cursor on the first row, and
// empty everywhere else - no row carries a value, since the values live on the screens the rows
// open. The sweep is what catches a stray write.
TEST(SettingsScreen, PaintedLayoutIsExact) {
    GameContext game;
    Probe       probe;
    probe.settings = Settings{.fullscreen = true, .windowScale = 4};
    const auto wiring = probe.wiring();

    openFrom(game, wiring, GameState::TITLE_SCREEN);
    const BackgroundMap& map = game.display.map;

    using C = CharTile;
    // The header names the page as well as the screen; the font has no slash, so a space stands in.
    expectGlyphs(map, kTitleRow, kTitleCol,
                 {C::LETTER_S, C::LETTER_E, C::LETTER_T, C::LETTER_T, C::LETTER_I, C::LETTER_N,
                  C::LETTER_G, C::LETTER_S, C::SPACE, C::DIGIT_1});
    expectGlyphs(map, kDisplayRow, kLabelCol,
                 {C::LETTER_D, C::LETTER_I, C::LETTER_S, C::LETTER_P, C::LETTER_L, C::LETTER_A,
                  C::LETTER_Y});
    expectGlyphs(map, kPaletteRow, kLabelCol,
                 {C::LETTER_P, C::LETTER_A, C::LETTER_L, C::LETTER_E, C::LETTER_T, C::LETTER_T,
                  C::LETTER_E});
    expectGlyphs(map, kControlsRow, kLabelCol,
                 {C::LETTER_C, C::LETTER_O, C::LETTER_N, C::LETTER_T, C::LETTER_R, C::LETTER_O,
                  C::LETTER_L, C::LETTER_S});
    expectGlyphs(map, kExitRow, kLabelCol,
                 {C::LETTER_E, C::LETTER_X, C::LETTER_I, C::LETTER_T, C::SPACE, C::LETTER_G,
                  C::LETTER_A, C::LETTER_M, C::LETTER_E});

    EXPECT_EQ(map[kDisplayRow][kCursorCol], kCursor);
    EXPECT_EQ(map[kPaletteRow][kCursorCol], kSpace);
    EXPECT_EQ(map[kControlsRow][kCursorCol], kSpace);
    EXPECT_EQ(map[kExitRow][kCursorCol], kSpace);

    // Everything the screen did not write is empty - the value fields and the arrow cells included.
    // The written spans are excluded by extent.
    const auto written = [](std::size_t row, std::size_t col) {
        if (row == kTitleRow) return col >= kTitleCol && col < kTitleCol + 10;
        const auto label = [col](std::size_t length) {
            return col == kCursorCol || (col >= kLabelCol && col < kLabelCol + length);
        };
        if (row == kDisplayRow || row == kPaletteRow) return label(7);
        if (row == kControlsRow) return label(8);
        if (row == kExitRow) return label(9);
        return false;
    };
    for (std::size_t row = 0; row < kScreenRows; ++row) {
        for (std::size_t col = 0; col < kScreenCols; ++col) {
            if (written(row, col)) continue;
            EXPECT_EQ(map[row][col], kSpace) << "row " << row << " col " << col;
        }
    }
}

// (4) The cursor walks every row and stops at both ends, turning the page when it crosses between
// them. A move says so; an end stop does not. The page turn is what the labels prove: crossing onto
// the second page must lay the second page's labels out, not merely move the cursor.
TEST(SettingsScreen, CursorWalksAndStopsAtBothEnds) {
    GameContext game;
    Probe       probe;
    const auto  wiring = probe.wiring();
    openFrom(game, wiring, GameState::TITLE_SCREEN);

    const auto step = [&](Action action) {
        game.audioCues = kirpich::systems::AudioCues{};
        press(game, {action});
        kirpich::systems::settingsScreen(game, wiring);
    };

    step(Action::MenuDown);
    EXPECT_EQ(game.screens.settingsRow, SettingsRow::PALETTE);
    EXPECT_EQ(game.audioCues.square, kirpich::SquareSfxId::TINK);
    EXPECT_EQ(game.display.map[kPaletteRow][kCursorCol], kCursor);

    step(Action::MenuDown);
    EXPECT_EQ(game.screens.settingsRow, SettingsRow::CONTROLS);
    EXPECT_EQ(game.audioCues.square, kirpich::SquareSfxId::TINK);
    EXPECT_EQ(game.display.map[kControlsRow][kCursorCol], kCursor);

    step(Action::MenuDown);
    EXPECT_EQ(game.screens.settingsRow, SettingsRow::EXIT_GAME);
    EXPECT_EQ(game.audioCues.square, kirpich::SquareSfxId::TINK);
    EXPECT_EQ(game.display.map[kExitRow][kCursorCol], kCursor);

    // Down again crosses onto the second page: all four of its labels are laid out, the first page's
    // are gone, and the header counts up. The ghost row is the one the cursor lands on, above the new
    // modes, the fixes and the stats.
    step(Action::MenuDown);
    EXPECT_EQ(game.screens.settingsRow, SettingsRow::GHOST_PIECE);
    EXPECT_EQ(game.audioCues.square, kirpich::SquareSfxId::TINK);
    {
        using C = CharTile;
        const BackgroundMap& map = game.display.map;
        expectGlyphs(map, kGhostRow, kLabelCol,
                     {C::LETTER_G, C::LETTER_H, C::LETTER_O, C::LETTER_S, C::LETTER_T});
        expectGlyphs(map, kNewModesRow, kLabelCol,
                     {C::LETTER_N, C::LETTER_E, C::LETTER_W, C::SPACE, C::LETTER_M, C::LETTER_O,
                      C::LETTER_D, C::LETTER_E, C::LETTER_S});
        expectGlyphs(map, kFixesRow, kLabelCol,
                     {C::LETTER_F, C::LETTER_I, C::LETTER_X, C::LETTER_E, C::LETTER_S});
        expectGlyphs(map, kStatsRow, kLabelCol,
                     {C::LETTER_S, C::LETTER_T, C::LETTER_A, C::LETTER_T, C::LETTER_S});
        EXPECT_EQ(map[kGhostRow][kCursorCol], kCursor);
        EXPECT_EQ(map[kNewModesRow][kCursorCol], kSpace);
        EXPECT_EQ(map[kFixesRow][kCursorCol], kSpace);
        EXPECT_EQ(map[kStatsRow][kCursorCol], kSpace);
        // The second page is named for what it holds, and its own family counts from one.
        expectGlyphs(map, kTitleRow, 3,
                     {C::LETTER_E, C::LETTER_N, C::LETTER_H, C::LETTER_A, C::LETTER_N, C::LETTER_C,
                      C::LETTER_E, C::LETTER_M, C::LETTER_E, C::LETTER_N, C::LETTER_T, C::LETTER_S,
                      C::SPACE, C::DIGIT_1});
        // Every row on this page opens a screen; none carries an inline value - the ghost switch
        // lives on the ghost row's own screen now, and the stats switch on the stats row's.
        EXPECT_EQ(map[kGhostRow][kValueStart], kSpace);
        EXPECT_EQ(map[kNewModesRow][kValueStart], kSpace);
        EXPECT_EQ(map[kFixesRow][kValueStart], kSpace);
        EXPECT_EQ(map[kStatsRow][kValueStart], kSpace);
        // The first page's rows are not on this one. Both pages hold four rows on the same lines, so
        // nothing can say so by being empty; what proves the first page's labels are gone is the
        // second page's labels asserted above standing on every one of their lines.
    }

    step(Action::MenuDown);
    EXPECT_EQ(game.screens.settingsRow, SettingsRow::NEW_MODES);
    EXPECT_EQ(game.audioCues.square, kirpich::SquareSfxId::TINK);
    EXPECT_EQ(game.display.map[kNewModesRow][kCursorCol], kCursor);

    step(Action::MenuDown);
    EXPECT_EQ(game.screens.settingsRow, SettingsRow::FIXES);
    EXPECT_EQ(game.audioCues.square, kirpich::SquareSfxId::TINK);
    EXPECT_EQ(game.display.map[kFixesRow][kCursorCol], kCursor);

    step(Action::MenuDown);
    EXPECT_EQ(game.screens.settingsRow, SettingsRow::STATS);
    EXPECT_EQ(game.audioCues.square, kirpich::SquareSfxId::TINK);
    EXPECT_EQ(game.display.map[kStatsRow][kCursorCol], kCursor);

    // Down again crosses onto the third page, which holds the name-digits row alone: its label on the
    // first line with the cursor on it, and the other three lines empty - the second page's rows are
    // gone.
    step(Action::MenuDown);
    EXPECT_EQ(game.screens.settingsRow, SettingsRow::NAME_DIGITS);
    EXPECT_EQ(game.audioCues.square, kirpich::SquareSfxId::TINK);
    {
        using C = CharTile;
        const BackgroundMap& map = game.display.map;
        expectGlyphs(map, kGhostRow, kLabelCol,
                     {C::LETTER_N, C::LETTER_A, C::LETTER_M, C::LETTER_E, C::SPACE, C::LETTER_D,
                      C::LETTER_I, C::LETTER_G, C::LETTER_I, C::LETTER_T, C::LETTER_S});
        EXPECT_EQ(map[kGhostRow][kCursorCol], kCursor);
        for (const std::size_t row : {kNewModesRow, kFixesRow, kStatsRow}) {
            for (std::size_t col = 0; col < kScreenCols; ++col) {
                EXPECT_EQ(map[row][col], kSpace) << "line " << row << " col " << col;
            }
        }
        expectGlyphs(map, kTitleRow, 3,
                     {C::LETTER_E, C::LETTER_N, C::LETTER_H, C::LETTER_A, C::LETTER_N, C::LETTER_C,
                      C::LETTER_E, C::LETTER_M, C::LETTER_E, C::LETTER_N, C::LETTER_T, C::LETTER_S,
                      C::SPACE, C::DIGIT_2});
    }

    // Down again crosses onto the last page, which is the four resets. The page is full, so
    // emptiness cannot say the earlier pages' rows are gone - the labels do, and more strongly: every
    // one of the four lines reads a reset rather than the row that stood there.
    step(Action::MenuDown);
    EXPECT_EQ(game.screens.settingsRow, SettingsRow::RESET_SCORES);
    EXPECT_EQ(game.audioCues.square, kirpich::SquareSfxId::TINK);
    {
        using C = CharTile;
        const BackgroundMap& map = game.display.map;
        expectGlyphs(map, kResetRow, kLabelCol,
                     {C::LETTER_R, C::LETTER_E, C::LETTER_S, C::LETTER_E, C::LETTER_T, C::SPACE,
                      C::LETTER_S, C::LETTER_C, C::LETTER_O, C::LETTER_R, C::LETTER_E, C::LETTER_S});
        expectGlyphs(map, kNewModesRow, kLabelCol,
                     {C::LETTER_R, C::LETTER_E, C::LETTER_S, C::LETTER_E, C::LETTER_T, C::SPACE,
                      C::LETTER_S, C::LETTER_T, C::LETTER_A, C::LETTER_T, C::LETTER_S});
        expectGlyphs(map, kFixesRow, kLabelCol,
                     {C::LETTER_R, C::LETTER_E, C::LETTER_S, C::LETTER_E, C::LETTER_T, C::SPACE,
                      C::LETTER_A, C::LETTER_C, C::LETTER_H, C::LETTER_V, C::LETTER_M, C::LETTER_N,
                      C::LETTER_T, C::LETTER_S});
        expectGlyphs(map, kStatsRow, kLabelCol,
                     {C::LETTER_R, C::LETTER_E, C::LETTER_S, C::LETTER_E, C::LETTER_T, C::SPACE,
                      C::LETTER_A, C::LETTER_L, C::LETTER_L});
        EXPECT_EQ(map[kResetRow][kCursorCol], kCursor);
        for (const std::size_t row : {kNewModesRow, kFixesRow, kStatsRow}) {
            EXPECT_EQ(map[row][kCursorCol], kSpace) << "one cursor on the page, row " << row;
        }
        // The enhancements family counts up; the settings family is untouched by it.
        expectGlyphs(map, kTitleRow, 3,
                     {C::LETTER_E, C::LETTER_N, C::LETTER_H, C::LETTER_A, C::LETTER_N, C::LETTER_C,
                      C::LETTER_E, C::LETTER_M, C::LETTER_E, C::LETTER_N, C::LETTER_T, C::LETTER_S,
                      C::SPACE, C::DIGIT_3});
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
        using C = CharTile;
        const BackgroundMap& map = game.display.map;
        expectGlyphs(map, kTitleRow, kTitleCol,
                     {C::LETTER_S, C::LETTER_E, C::LETTER_T, C::LETTER_T, C::LETTER_I, C::LETTER_N,
                      C::LETTER_G, C::LETTER_S, C::SPACE, C::DIGIT_1});
        expectGlyphs(map, kExitRow, kLabelCol,
                     {C::LETTER_E, C::LETTER_X, C::LETTER_I, C::LETTER_T, C::SPACE, C::LETTER_G,
                      C::LETTER_A, C::LETTER_M, C::LETTER_E});
    }

    step(Action::MenuUp);  // the top end stop
    EXPECT_EQ(game.screens.settingsRow, SettingsRow::DISPLAY);
    EXPECT_EQ(game.audioCues.square, kirpich::SquareSfxId::NONE);
}

// (6c) The opener arrow is the game's own selector tile, pointing right, and it is an object - so
// the screen also selects the tile art that tile belongs to: under the gameplay art the same index is
// a solid block.
TEST(SettingsScreen, ScrollArrowsAreTheGamesOwnSelector) {
    constexpr std::uint8_t kSelectorTile = 0x58;

    GameContext game;
    Probe       probe;
    const auto  wiring = probe.wiring();

    // Enter from a paused round, which has the gameplay art loaded - the case that would draw a solid
    // block if the screen did not select the art the arrow lives in.
    game.display.sheet = kirpich::TileSheet::GAMEPLAY;
    openFrom(game, wiring, GameState::NORMAL_GAMEPLAY);
    EXPECT_EQ(game.display.sheet, kirpich::TileSheet::COPYRIGHT_TITLE);

    // Two entries per row, in row order - the Display row is the first, so it takes the first pair.
    constexpr std::size_t kDisplayLeft = 2 * static_cast<std::size_t>(SettingsRow::DISPLAY);
    const auto arrows = [&] {
        press(game, {});
        kirpich::systems::settingsScreen(game, wiring);
        return std::pair{game.engine.oam[kDisplayLeft], game.engine.oam[kDisplayLeft + 1]};
    };

    // The row opens a screen, so it carries the right arrow and nothing to its left.
    auto [left, right] = arrows();
    EXPECT_EQ(left, kirpich::OamEntry{}) << "an opener has nothing to its left";
    EXPECT_EQ(right.tile, kSelectorTile);
    EXPECT_FALSE(right.xflip) << "the game's arrow already points right";

    // The last page has no opener, and leaving puts the caller's art back.
    game.screens.settingsRow = SettingsRow::RESET_SCORES;
    std::tie(left, right) = arrows();
    EXPECT_EQ(left, kirpich::OamEntry{});
    EXPECT_EQ(right, kirpich::OamEntry{});

    press(game, {Action::Back});
    kirpich::systems::settingsScreen(game, wiring);
    EXPECT_EQ(game.display.sheet, kirpich::TileSheet::GAMEPLAY) << "the caller's art comes back";
}

// (6d) A row that opens a screen carries a right arrow, and every other row carries none - no row
// holds a value of its own, so none carries a left arrow either. Swept over every row on every page.
TEST(SettingsScreen, OnlyTheRowsThatOpenAScreenCarryAnArrow) {
    constexpr std::uint8_t kSelectorTile = 0x58;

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
        press(game, {});
        kirpich::systems::settingsScreen(game, wiring);

        const auto entry = 2 * static_cast<std::size_t>(i);
        EXPECT_EQ(game.engine.oam[entry], kirpich::OamEntry{}) << "row " << int{i} << " left";
        if (opens(row)) {
            EXPECT_EQ(game.engine.oam[entry + 1].tile, kSelectorTile) << "row " << int{i};
        } else {
            EXPECT_EQ(game.engine.oam[entry + 1], kirpich::OamEntry{}) << "row " << int{i};
        }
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
            EXPECT_NE(game.flow.gameState, GameState::INIT_RESET_CONFIRM)
                << "row " << int(row) << " opened the confirm";
        }

        game.flow.gameState      = GameState::SETTINGS;
        game.screens.settingsRow = SettingsRow::RESET_SCORES;
        game.audioCues           = kirpich::systems::AudioCues{};
        press(game, {act});
        kirpich::systems::settingsScreen(game, wiring);
        EXPECT_EQ(game.flow.gameState, GameState::INIT_RESET_CONFIRM);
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
// the shadow there: no label in the map, no arrow, and Right, Confirm and Start on it open nothing and
// cue nothing. The cursor still walks onto it.
TEST(SettingsScreen, TheGhostRowIsLockedOverATwoPlayerRound) {
    const auto entry = 2 * static_cast<std::size_t>(SettingsRow::GHOST_PIECE);
    for (const Action act : {Action::MenuRight, Action::Confirm, Action::Start}) {
        GameContext game;
        Probe       probe;
        const auto  wiring = probe.wiring();
        openFrom(game, wiring, GameState::TWO_PLAYER_GAME);
        while (game.screens.settingsRow != SettingsRow::GHOST_PIECE) {
            press(game, {Action::MenuDown});
            kirpich::systems::settingsScreen(game, wiring);
        }
        const BackgroundMap& map = game.display.displayedMap();
        for (std::size_t col = 0; col < 5; ++col) {
            EXPECT_EQ(map[kGhostRow][kLabelCol + col], kSpace) << "col " << col;
        }
        EXPECT_EQ(game.engine.oam[entry + 1], kirpich::OamEntry{}) << "a locked row has no arrow";

        game.audioCues = kirpich::systems::AudioCues{};
        press(game, {act});
        kirpich::systems::settingsScreen(game, wiring);
        EXPECT_EQ(game.flow.gameState, GameState::SETTINGS) << "the locked row opens nothing";
        EXPECT_EQ(game.audioCues.square, kirpich::SquareSfxId::NONE);
    }
}

// (7a-iv) The two rows that lock, each on its own condition, and no other row on either.
TEST(SettingsScreen, OnlyThePaletteAndGhostRowsLock) {
    Settings tinted;
    tinted.dmg.enabled = kirpich::DmgEnabled::ALL;
    for (std::uint8_t i = 0; i < kirpich::kSettingsRowCount; ++i) {
        const auto row = static_cast<SettingsRow>(i);
        using kirpich::systems::settingsRowLocked;
        EXPECT_FALSE(settingsRowLocked(row, Settings{}, false)) << "row " << int{i};
        EXPECT_EQ(settingsRowLocked(row, Settings{}, true), row == SettingsRow::GHOST_PIECE);
        EXPECT_EQ(settingsRowLocked(row, tinted, false), row == SettingsRow::PALETTE);
    }
}

// (7a-ii) While the DMG look draws its tint the palette row is locked: its label is left out of the
// map (the render layer draws it dimmed), it carries no arrow, and Right, Confirm and Start on it open
// nothing and cue nothing. The cursor still walks onto it. With the tint not drawn the row is as before.
TEST(SettingsScreen, ThePaletteRowIsLockedWhileTheDmgTintIsDrawn) {
    constexpr std::uint8_t kSelectorTile = 0x58;
    const std::size_t      line  = kirpich::systems::settingsRowLine(SettingsRow::PALETTE);
    const auto             entry = 2 * static_cast<std::size_t>(SettingsRow::PALETTE);

    for (const Action act : {Action::MenuRight, Action::Confirm, Action::Start}) {
        GameContext game;
        Probe       probe;
        probe.settings.dmg.enabled = kirpich::DmgEnabled::ALL;
        const auto wiring          = probe.wiring();
        openFrom(game, wiring, GameState::TITLE_SCREEN);

        const BackgroundMap& map = game.display.displayedMap();
        for (std::size_t col = 0; col < 7; ++col) {
            EXPECT_EQ(map[line][kirpich::systems::kLabelCol + col],
                      static_cast<std::uint8_t>(CharTile::SPACE))
                << "the locked label is not in the map, col " << col;
        }
        EXPECT_EQ(game.engine.oam[entry + 1], kirpich::OamEntry{}) << "a locked row has no arrow";

        press(game, {Action::MenuDown});
        kirpich::systems::settingsScreen(game, wiring);
        ASSERT_EQ(game.screens.settingsRow, SettingsRow::PALETTE) << "the cursor walks onto it";
        EXPECT_EQ(game.engine.oam[entry + 1], kirpich::OamEntry{}) << "still no arrow";

        game.audioCues = kirpich::systems::AudioCues{};
        press(game, {act});
        kirpich::systems::settingsScreen(game, wiring);
        EXPECT_EQ(game.flow.gameState, GameState::SETTINGS) << "the locked row opens nothing";
        EXPECT_EQ(game.audioCues.square, kirpich::SquareSfxId::NONE);
    }

    // The tint not drawn: the label is written and the arrow stands.
    GameContext game;
    Probe       probe;
    probe.settings.dmg = kirpich::DmgMode{.enabled = kirpich::DmgEnabled::CUSTOM,
                                          .custom  = {.tint = false}};
    const auto wiring  = probe.wiring();
    openFrom(game, wiring, GameState::TITLE_SCREEN);
    expectGlyphs(game.display.displayedMap(), line, kirpich::systems::kLabelCol,
                 {CharTile::LETTER_P, CharTile::LETTER_A, CharTile::LETTER_L});
    EXPECT_EQ(game.engine.oam[entry + 1].tile, kSelectorTile);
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
        EXPECT_EQ(game.controlsScreen, kirpich::ControlsScreenState{});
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
        EXPECT_EQ(game.flow.gameState, GameState::INIT_NAME_DIGITS_SCREEN) << "action " << int(act);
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
    dispatcher.tick(game, retropp::ActionSet{});  // the init
    ASSERT_EQ(game.flow.gameState, GameState::SETTINGS);
    ASSERT_TRUE(game.screens.cursorVisible);

    // The interval holds the cursor as it is.
    for (int frame = 0; frame < kBlinkFrames - 1; ++frame) {
        dispatcher.tick(game, retropp::ActionSet{});
        EXPECT_TRUE(game.screens.cursorVisible) << "frame " << frame;
        EXPECT_EQ(game.display.map[kDisplayRow][kCursorCol], kCursor);
    }

    // The frame the timer reaches zero, it toggles and the cell goes empty.
    dispatcher.tick(game, retropp::ActionSet{});
    EXPECT_FALSE(game.screens.cursorVisible);
    EXPECT_EQ(game.display.map[kDisplayRow][kCursorCol], kSpace);
}

// ── The confirm ───────────────────────────────────────────────────────────────────────────────────

// (9) The confirm asks its two-line question, opens on "no", and moves between the two words. It writes nothing into
// the map, which holds the settings screen under it.
TEST(SettingsScreen, ConfirmAsksAndOpensOnNo) {
    GameContext game;
    Probe       probe;
    const auto  wiring = probe.wiring();
    openFrom(game, wiring, GameState::TITLE_SCREEN);

    const BackgroundMap settings = game.display.map;
    game.screens.confirmRight    = true;  // a previous visit left it on yes
    kirpich::systems::initResetConfirmScreen(game);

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
// goes back to the settings screen with the settings screen painted again.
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
        kirpich::systems::initResetConfirmScreen(game);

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
        expectGlyphs(game.display.map, kPaletteRow, kLabelCol,
                     {CharTile::LETTER_P, CharTile::LETTER_A, CharTile::LETTER_L,
                      CharTile::LETTER_E, CharTile::LETTER_T, CharTile::LETTER_T,
                      CharTile::LETTER_E});
    }

    // No, and Back: the scores survive and nothing is written.
    for (const Action act : {Action::Confirm, Action::Back}) {
        GameContext game;
        Probe       probe;
        const auto  wiring = probe.wiring();
        openFrom(game, wiring, GameState::TITLE_SCREEN);
        game.highScores = populated();
        kirpich::systems::initResetConfirmScreen(game);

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
        ASSERT_EQ(game.flow.gameState, GameState::INIT_RESET_CONFIRM) << "row " << int(c.row);
        kirpich::systems::initResetConfirmScreen(game);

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
    kirpich::systems::initResetConfirmScreen(game);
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
        EXPECT_EQ(game.flow.gameState, GameState::INIT_RESET_CONFIRM)
            << "exit must not act on a single press";
        kirpich::systems::initResetConfirmScreen(game);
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
        kirpich::systems::initResetConfirmScreen(game);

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
    kirpich::systems::initResetConfirmScreen(game);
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

// (11) The headline: leaving puts the caller's screen back exactly. Asserted from both entries and
// as a whole-machine comparison, so a field the screen forgot to restore fails here rather than
// being noticed on a running build.
TEST(SettingsScreen, LeavingRestoresTheCallerExactly) {
    // From the title screen: the first map is the one shown, and it comes back cell for cell.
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
        kirpich::systems::initSettingsScreen(game, wiring);
        for (int frame = 0; frame < 3; ++frame) {
            press(game, {});
            kirpich::systems::settingsScreen(game, wiring);
        }
        press(game, {Action::Back});
        kirpich::systems::settingsScreen(game, wiring);

        EXPECT_EQ(game.flow.gameState, GameState::TITLE_SCREEN);
        EXPECT_TRUE(game.display.map == before.display.map);
        EXPECT_EQ(game.flow.timer1, before.flow.timer1);

        // The objects are the exception, and deliberately so. The title screen's are derived from the
        // settings, and the player may have changed those while this screen was up - so they are laid
        // down again for the settings as they now stand rather than put back as they were found.
        //
        // Asserted as a fixed point: laying them down again changes nothing. The snapshot is not one,
        // which is what makes this fail if the buffer is ever restored verbatim again.
        GameContext relaid = game;
        kirpich::systems::refreshTitleScreenObjects(relaid, probe.settings.showStats);
        EXPECT_TRUE(game.engine.oam == relaid.engine.oam)
            << "the title's objects are not the row the current settings ask for";
    }

    // From a paused round: the second map is the one shown, so that is the one saved and restored,
    // the display stays on it, and the first map - which the frame's other beats keep writing - is
    // never touched at all.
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
        kirpich::systems::initSettingsScreen(game, wiring);

        // While the screen is up it is the paused screen that carries it, never the live one.
        EXPECT_TRUE(game.display.map == liveBefore) << "the live map must be left alone";
        EXPECT_FALSE(game.display.secondMap == pausedBefore);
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
    EXPECT_EQ(game.flow.gameState, GameState::INIT_SETTINGS);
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
        EXPECT_EQ(game.flow.gameState, GameState::INIT_SETTINGS);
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

}  // namespace
