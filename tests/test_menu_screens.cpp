// Menu screens — behavioral tests against docs/contracts/menu-screens.md.
//
// Device-free: the eight state handlers and their helpers are pure logic over the game-state
// aggregate. Every asserted value is traced to the tetris.asm lines named in the contract. Blink is
// suppressed in the input-law tests by seeding a nonzero frame timer, so a handler's own cursor writes
// are asserted cleanly; the blink law itself is exercised separately through the frame dispatcher.

#include <gtest/gtest.h>

#include <array>
#include <cstdint>
#include <initializer_list>
#include <optional>
#include <utility>

#include <kirpich/action.h>
#include <kirpich/game_state.h>
#include <kirpich/game_type.h>
#include <kirpich/music_type.h>
#include <kirpich/sprite_id.h>

#include "data/misc.h"  // musicTypeSpriteCoordinate, cursor coordinate tables
#include "data/sfx.h"   // SquareSfxId
#include "render/config_section.h"  // configSectionChoiceAt
#include "retropp/input.h"
#include "state/engine_state.h"
#include "systems/game_context.h"
#include "systems/game_state_dispatcher.h"
#include "systems/input.h"        // heldActions
#include "systems/menu_screens.h"
#include "state/platform.h"

namespace {

using kirpich::Action;
using kirpich::GameState;
using kirpich::GameType;
using kirpich::MusicId;
using kirpich::MusicType;
using kirpich::OamEntry;
using kirpich::SpriteId;
using kirpich::SquareSfxId;
using kirpich::kTypeALevelCursorCoordinates;
using kirpich::kTypeBLevelCursorCoordinates;
using kirpich::kTypeBStartHeightCursorCoordinates;
using kirpich::musicTypeSpriteCoordinate;
using kirpich::systems::GameContext;
using kirpich::systems::GameStateDispatcher;

// Constants used across the tests.
constexpr std::uint8_t kBlinkReload = 16;
constexpr std::uint8_t kDigitSpriteBase = static_cast<std::uint8_t>(SpriteId::DIGIT_0);  // $20

retropp::ActionSet actionSet(std::initializer_list<Action> as) {
    retropp::ActionSet s;
    for (const Action a : as) {
        s.set(retropp::actionId(a), true);
    }
    return s;
}

// Present a pressed set to a handler (held mirrors it; menu handlers read only pressed).
void press(GameContext& game, std::initializer_list<Action> as) {
    game.joypad.pressed = actionSet(as);
    game.joypad.held = game.joypad.pressed;
}

// A fresh context with the blink suppressed (nonzero frame timer) — the default for input-law tests.
GameContext menuContext() {
    GameContext game;
    game.flow.timer1 = 5;  // blinkCursor is a no-op while timer1 != 0
    return game;
}

}  // namespace

// ── Test 1: ConfigInitVectors ─────────────────────────────────────────────────────────────────────
// GameState_08 .loadTiles (tetris.asm:3121-3148): object-buffer clear, the two cursors, the music and
// game-type cursor placement, the music cue, and the transition into game-type selection. The config
// state adds only the serial reset (:3115-3120) - the cable's interrupt disabled and its shift register
// emptied - so initConfigScreen matches loadConfigScreenBody in everything else.
TEST(MenuScreens, ConfigInitVectors) {
    auto check = [](GameType gt, MusicType mt) {
        GameContext game;
        game.flow.gameType = gt;
        game.flow.musicType = mt;
        game.engine.oam[5] = OamEntry{.y = 0x11};   // dirty a slot the cursors will overwrite
        game.engine.oam[39] = OamEntry{.y = 0x11};  // and one past everything they draw

        kirpich::systems::loadConfigScreenBody(game);

        // The object buffer is cleared and the two cursors are then drawn into it (:3140-3143), so
        // what survives the clear is exactly what they drew. The far end of the buffer, which no
        // cursor reaches, is the clear's own witness.
        EXPECT_EQ(game.engine.oam[39], OamEntry{});
        EXPECT_NE(game.engine.oam[0], OamEntry{}) << "the cursors should have been drawn";

        // Music cursor (slot 0): coordinate + sprite from the music type.
        const auto coord = musicTypeSpriteCoordinate(mt);
        EXPECT_EQ(game.spriteRenderer.slots[0].y, coord.y);
        EXPECT_EQ(game.spriteRenderer.slots[0].x, coord.x);
        EXPECT_EQ(game.spriteRenderer.slots[0].spriteId,
                  static_cast<SpriteId>(static_cast<std::uint8_t>(mt)));

        // Game-type cursor (slot 1): X is the game-type value, sprite is the matching label.
        EXPECT_EQ(game.spriteRenderer.slots[1].x, static_cast<std::uint8_t>(gt));
        EXPECT_EQ(game.spriteRenderer.slots[1].spriteId,
                  gt == GameType::TYPE_A ? SpriteId::A_TYPE : SpriteId::B_TYPE);

        // Terminator: slot 2 hidden.
        EXPECT_TRUE(game.spriteRenderer.slots[2].hidden);

        // Cues: the menu-move sound (from positionMusicTypeSprite's top entry) and the switched music.
        EXPECT_EQ(game.audioCues.square, SquareSfxId::TINK);
        const auto expected = static_cast<std::uint8_t>(static_cast<std::uint8_t>(mt) - 0x17);
        EXPECT_EQ(game.audioCues.music,
                  expected == 0x08 ? MusicId::STOP : static_cast<MusicId>(expected));

        // Transition.
        EXPECT_EQ(game.flow.gameState, GameState::SELECT_GAME_TYPE);
    };

    check(GameType::TYPE_A, MusicType::MUSIC_A);
    check(GameType::TYPE_B, MusicType::MUSIC_B);
    check(GameType::TYPE_A, MusicType::MUSIC_C);
    check(GameType::TYPE_B, MusicType::OFF);  // music off -> STOP cue

    // The config state itself: the body's effect, plus the cable turned off for one-player play.
    GameContext viaState;
    viaState.flow.gameType = GameType::TYPE_A;
    viaState.flow.musicType = MusicType::MUSIC_A;
    viaState.link.staged = 0x55;
    GameContext viaBody = viaState;
    kirpich::systems::initConfigScreen(viaState);
    kirpich::systems::loadConfigScreenBody(viaBody);
    EXPECT_FALSE(viaState.link.serialEnabled);
    EXPECT_EQ(viaState.link.staged, 0);
    viaBody.link.serialEnabled = false;
    viaBody.link.staged = 0;
    // The opening also finds the mouse, which the body alone does not: where a finger is the pointer it is here.
    viaBody.selectionScreens.mouseHere = kirpich::kFingerIsThePointer;
    EXPECT_EQ(viaState, viaBody);
}

// ── Test 2: GameTypeSelectVectors ───────────────────────────────────────────────────────────────
// GameState_0E (tetris.asm:3258-3314): the game-type toggle, the cursor writes, the cues, the
// transitions, and up/down being ignored.
TEST(MenuScreens, GameTypeSelectVectors) {
    // Right: A -> B, sets cursor X / sprite and cues the menu-move sound.
    {
        GameContext game = menuContext();
        game.flow.gameType = GameType::TYPE_A;
        press(game, {Action::MenuRight});
        kirpich::systems::selectGameType(game);
        EXPECT_EQ(game.flow.gameType, GameType::TYPE_B);
        EXPECT_EQ(game.spriteRenderer.slots[1].x, static_cast<std::uint8_t>(GameType::TYPE_B));
        EXPECT_EQ(game.spriteRenderer.slots[1].spriteId, SpriteId::B_TYPE);
        EXPECT_EQ(game.audioCues.square, SquareSfxId::TINK);
    }
    // Right again at Type B: no change, no cue.
    {
        GameContext game = menuContext();
        game.flow.gameType = GameType::TYPE_B;
        press(game, {Action::MenuRight});
        kirpich::systems::selectGameType(game);
        EXPECT_EQ(game.flow.gameType, GameType::TYPE_B);
        EXPECT_EQ(game.audioCues.square, SquareSfxId::NONE);
    }
    // Left: B -> A.
    {
        GameContext game = menuContext();
        game.flow.gameType = GameType::TYPE_B;
        press(game, {Action::MenuLeft});
        kirpich::systems::selectGameType(game);
        EXPECT_EQ(game.flow.gameType, GameType::TYPE_A);
        EXPECT_EQ(game.spriteRenderer.slots[1].x, static_cast<std::uint8_t>(GameType::TYPE_A));
        EXPECT_EQ(game.spriteRenderer.slots[1].spriteId, SpriteId::A_TYPE);
        EXPECT_EQ(game.audioCues.square, SquareSfxId::TINK);
    }
    // Left again at Type A: no change.
    {
        GameContext game = menuContext();
        game.flow.gameType = GameType::TYPE_A;
        press(game, {Action::MenuLeft});
        kirpich::systems::selectGameType(game);
        EXPECT_EQ(game.flow.gameType, GameType::TYPE_A);
        EXPECT_EQ(game.audioCues.square, SquareSfxId::NONE);
    }
    // Confirm -> music selection, cursor unhidden.
    {
        GameContext game = menuContext();
        game.spriteRenderer.slots[1].hidden = true;
        press(game, {Action::Confirm});
        kirpich::systems::selectGameType(game);
        EXPECT_EQ(game.flow.gameState, GameState::SELECT_MUSIC_TYPE);
        EXPECT_FALSE(game.spriteRenderer.slots[1].hidden);
    }
    // Start -> difficulty screen fork, change-screen cue, cursor unhidden.
    for (auto [gt, next] : std::array{std::pair{GameType::TYPE_A, GameState::INIT_TYPE_A_DIFFICULTY},
                                      std::pair{GameType::TYPE_B, GameState::INIT_TYPE_B_DIFFICULTY}}) {
        GameContext game = menuContext();
        game.flow.gameType = gt;
        game.spriteRenderer.slots[1].hidden = true;
        press(game, {Action::Start});
        kirpich::systems::selectGameType(game);
        EXPECT_EQ(game.flow.gameState, next);
        EXPECT_EQ(game.audioCues.square, SquareSfxId::CHANGE_SCREEN);
        EXPECT_FALSE(game.spriteRenderer.slots[1].hidden);
    }
    // Up / down ignored.
    for (const Action dir : {Action::MenuUp, Action::MenuDown}) {
        GameContext game = menuContext();
        game.flow.gameType = GameType::TYPE_A;
        press(game, {dir});
        kirpich::systems::selectGameType(game);
        EXPECT_EQ(game.flow.gameType, GameType::TYPE_A);
        EXPECT_EQ(game.flow.gameState, GameState::NORMAL_GAMEPLAY);  // no transition
    }
}

// ── Test 3: MusicTypeSelectVectors ──────────────────────────────────────────────────────────────
// GameState_0F (tetris.asm:3181-3246): the 2x2 grid walk incl. every boundary no-op, the reposition /
// music / cue on change, the shared Start/Confirm transition, and the one- vs two-player Back.
// The game-type screen is the top of the selection menu, so B there backs out to the title rather than
// doing nothing - the last link that lets a player leave the menu without wasting a round. One player
// only, matching the music screen's Back; in two-player the config flow is unported and B is inert.
TEST(MenuScreens, BackFromGameTypeReturnsToTitle) {
    // One player: B returns to the title and unhides the cursor, as the other transitions off this
    // screen do.
    {
        GameContext game = menuContext();
        game.flow.gameState                 = GameState::SELECT_GAME_TYPE;
        game.spriteRenderer.slots[1].hidden = true;
        press(game, {Action::Back});
        kirpich::systems::selectGameType(game);
        EXPECT_EQ(game.flow.gameState, GameState::INIT_TITLE_SCREEN);
        EXPECT_FALSE(game.spriteRenderer.slots[1].hidden);
    }
    // Two players: the same press leaves the state where it was.
    {
        GameContext game = menuContext();
        game.flow.gameState            = GameState::SELECT_GAME_TYPE;
        game.multiplayer.isMultiplayer = true;
        press(game, {Action::Back});
        kirpich::systems::selectGameType(game);
        EXPECT_EQ(game.flow.gameState, GameState::SELECT_GAME_TYPE)
            << "the two-player config flow is unported, so Back is inert there";
    }
}

TEST(MenuScreens, MusicTypeSelectVectors) {
    // Move helper: press dir from value, return the resulting music-type byte.
    auto moved = [](std::uint8_t start, Action dir) {
        GameContext game = menuContext();
        game.flow.musicType = static_cast<MusicType>(start);
        press(game, {dir});
        kirpich::systems::selectMusicType(game);
        return static_cast<std::uint8_t>(game.flow.musicType);
    };

    // The full grid ($1C $1D / $1E $1F): right/left/up/down expected results per cell.
    struct Row { std::uint8_t v, right, left, up, down; };
    for (const Row r : std::array<Row, 4>{{
             {0x1C, 0x1D, 0x1C, 0x1C, 0x1E},
             {0x1D, 0x1D, 0x1C, 0x1D, 0x1F},
             {0x1E, 0x1F, 0x1E, 0x1C, 0x1E},
             {0x1F, 0x1F, 0x1E, 0x1D, 0x1F},
         }}) {
        EXPECT_EQ(moved(r.v, Action::MenuRight), r.right) << "right from " << int(r.v);
        EXPECT_EQ(moved(r.v, Action::MenuLeft), r.left) << "left from " << int(r.v);
        EXPECT_EQ(moved(r.v, Action::MenuUp), r.up) << "up from " << int(r.v);
        EXPECT_EQ(moved(r.v, Action::MenuDown), r.down) << "down from " << int(r.v);
    }

    // On a move: reposition slot 0, cue the menu-move sound, and switch music (STOP for "off").
    {
        GameContext game = menuContext();
        game.flow.musicType = MusicType::MUSIC_B;  // $1D
        press(game, {Action::MenuDown});           // -> $1F (off)
        kirpich::systems::selectMusicType(game);
        EXPECT_EQ(game.flow.musicType, MusicType::OFF);
        const auto coord = musicTypeSpriteCoordinate(MusicType::OFF);
        EXPECT_EQ(game.spriteRenderer.slots[0].y, coord.y);
        EXPECT_EQ(game.spriteRenderer.slots[0].x, coord.x);
        EXPECT_EQ(game.spriteRenderer.slots[0].spriteId, SpriteId::OFF);
        EXPECT_EQ(game.audioCues.square, SquareSfxId::TINK);
        EXPECT_EQ(game.audioCues.music, MusicId::STOP);
    }
    // A boundary no-op writes no cue and does not move.
    {
        GameContext game = menuContext();
        game.flow.musicType = MusicType::MUSIC_A;  // $1C
        press(game, {Action::MenuLeft});           // left edge — no move
        kirpich::systems::selectMusicType(game);
        EXPECT_EQ(game.flow.musicType, MusicType::MUSIC_A);
        EXPECT_EQ(game.audioCues.square, SquareSfxId::NONE);
    }
    // Start / Confirm share the advance path (per game type), unhiding slot 0.
    for (const Action go : {Action::Start, Action::Confirm}) {
        GameContext game = menuContext();
        game.flow.gameType = GameType::TYPE_B;
        game.spriteRenderer.slots[0].hidden = true;
        press(game, {go});
        kirpich::systems::selectMusicType(game);
        EXPECT_EQ(game.flow.gameState, GameState::INIT_TYPE_B_DIFFICULTY);
        EXPECT_EQ(game.audioCues.square, SquareSfxId::CHANGE_SCREEN);
        EXPECT_FALSE(game.spriteRenderer.slots[0].hidden);
    }
    // Back: one-player returns to game-type selection and unhides slot 0.
    {
        GameContext game = menuContext();
        game.flow.gameState = GameState::SELECT_MUSIC_TYPE;
        game.multiplayer.isMultiplayer = false;
        game.spriteRenderer.slots[0].hidden = true;
        press(game, {Action::Back});
        kirpich::systems::selectMusicType(game);
        EXPECT_EQ(game.flow.gameState, GameState::SELECT_GAME_TYPE);
        EXPECT_FALSE(game.spriteRenderer.slots[0].hidden);
    }
    // Back: two-player is inert (falls through; no direction set).
    {
        GameContext game = menuContext();
        game.flow.gameState = GameState::SELECT_MUSIC_TYPE;
        game.flow.musicType = MusicType::MUSIC_A;
        game.multiplayer.isMultiplayer = true;
        press(game, {Action::Back});
        kirpich::systems::selectMusicType(game);
        EXPECT_EQ(game.flow.gameState, GameState::SELECT_MUSIC_TYPE);  // no transition
        EXPECT_EQ(game.flow.musicType, MusicType::MUSIC_A);           // no move
    }
}

// ── Test 4: TypeALevelSelectVectors ─────────────────────────────────────────────────────────────
// GameState_11 (tetris.asm:3350-3400): the 2x5 grid over levels 0-9, updateDigitCursor effects, the
// refresh hook firing on change only, and the transitions (no cursor unhide).
TEST(MenuScreens, TypeALevelSelectVectors) {
    // Grid sweep: every level 0-9 x four directions, expected via the contract's grid law.
    for (std::uint8_t v = 0; v <= 9; ++v) {
        auto moved = [&](Action dir) {
            GameContext game = menuContext();
            game.flow.typeALevel = v;
            press(game, {dir});
            kirpich::systems::selectTypeALevel(game);
            return game.flow.typeALevel;
        };
        EXPECT_EQ(moved(Action::MenuRight), v == 9 ? 9 : v + 1) << "right " << int(v);
        EXPECT_EQ(moved(Action::MenuLeft), v == 0 ? 0 : v - 1) << "left " << int(v);
        EXPECT_EQ(moved(Action::MenuUp), v >= 5 ? v - 5 : v) << "up " << int(v);
        EXPECT_EQ(moved(Action::MenuDown), v < 5 ? v + 5 : v) << "down " << int(v);
    }

    // updateDigitCursor effects on a move + the refresh hook fires on change only.
    {
        int refreshes = 0;
        auto probe = [&](GameContext&) { ++refreshes; };
        GameContext game = menuContext();
        game.flow.typeALevel = 0;
        press(game, {Action::MenuRight});  // -> 1
        kirpich::systems::selectTypeALevel(game, probe);
        EXPECT_EQ(game.flow.typeALevel, 1);
        EXPECT_EQ(game.spriteRenderer.slots[0].y, kTypeALevelCursorCoordinates[1].y);
        EXPECT_EQ(game.spriteRenderer.slots[0].x, kTypeALevelCursorCoordinates[1].x);
        EXPECT_EQ(game.spriteRenderer.slots[0].spriteId,
                  static_cast<SpriteId>(kDigitSpriteBase + 1));  // DIGIT_1
        EXPECT_EQ(game.audioCues.square, SquareSfxId::TINK);
        EXPECT_EQ(refreshes, 1);

        // No-move press (right at 9): the hook does not fire.
        refreshes = 0;
        GameContext capped = menuContext();
        capped.flow.typeALevel = 9;
        press(capped, {Action::MenuRight});
        kirpich::systems::selectTypeALevel(capped, probe);
        EXPECT_EQ(refreshes, 0);
    }

    // Start and Confirm begin the game; Back returns to the config screen — none unhide the cursor.
    for (const Action go : {Action::Start, Action::Confirm}) {
        GameContext game = menuContext();
        game.spriteRenderer.slots[0].hidden = true;
        press(game, {go});
        kirpich::systems::selectTypeALevel(game);
        EXPECT_EQ(game.flow.gameState, GameState::INIT_GAME);
        EXPECT_TRUE(game.spriteRenderer.slots[0].hidden);  // asymmetry: no unhide
    }
    {
        GameContext game = menuContext();
        game.spriteRenderer.slots[0].hidden = true;
        press(game, {Action::Back});
        kirpich::systems::selectTypeALevel(game);
        EXPECT_EQ(game.flow.gameState, GameState::INIT_TYPE_SELECTION);
        EXPECT_TRUE(game.spriteRenderer.slots[0].hidden);
    }
}

// ── Test 5: TypeBSelectVectors ──────────────────────────────────────────────────────────────────
// GameState_13 + GameState_14 (tetris.asm:3450-3564): both grids, the level->height->game
// transitions, the cursor-unhiding helper on the right slot, and the coordinate tables.
TEST(MenuScreens, TypeBSelectVectors) {
    // Type B level grid (slot 0), 0-9.
    for (std::uint8_t v = 0; v <= 9; ++v) {
        auto moved = [&](Action dir) {
            GameContext game = menuContext();
            game.flow.typeBLevel = v;
            press(game, {dir});
            kirpich::systems::selectTypeBLevel(game);
            return game.flow.typeBLevel;
        };
        EXPECT_EQ(moved(Action::MenuRight), v == 9 ? 9 : v + 1) << "B level right " << int(v);
        EXPECT_EQ(moved(Action::MenuLeft), v == 0 ? 0 : v - 1) << "B level left " << int(v);
        EXPECT_EQ(moved(Action::MenuUp), v >= 5 ? v - 5 : v) << "B level up " << int(v);
        EXPECT_EQ(moved(Action::MenuDown), v < 5 ? v + 5 : v) << "B level down " << int(v);
    }
    // Type B height grid (slot 1), 0-5.
    for (std::uint8_t v = 0; v <= 5; ++v) {
        auto moved = [&](Action dir) {
            GameContext game = menuContext();
            game.flow.typeBStartHeight = v;
            press(game, {dir});
            kirpich::systems::selectTypeBHeight(game);
            return game.flow.typeBStartHeight;
        };
        EXPECT_EQ(moved(Action::MenuRight), v == 5 ? 5 : v + 1) << "B height right " << int(v);
        EXPECT_EQ(moved(Action::MenuLeft), v == 0 ? 0 : v - 1) << "B height left " << int(v);
        EXPECT_EQ(moved(Action::MenuUp), v >= 3 ? v - 3 : v) << "B height up " << int(v);
        EXPECT_EQ(moved(Action::MenuDown), v < 3 ? v + 3 : v) << "B height down " << int(v);
    }

    // Coordinate + digit-sprite wiring on a level move (Data_16D2).
    {
        GameContext game = menuContext();
        game.flow.typeBLevel = 3;
        press(game, {Action::MenuRight});  // -> 4
        kirpich::systems::selectTypeBLevel(game);
        EXPECT_EQ(game.spriteRenderer.slots[0].x, kTypeBLevelCursorCoordinates[4].x);
        EXPECT_EQ(game.spriteRenderer.slots[0].spriteId,
                  static_cast<SpriteId>(kDigitSpriteBase + 4));
    }
    // Coordinate wiring on a height move (Data_1741, slot 1).
    {
        GameContext game = menuContext();
        game.flow.typeBStartHeight = 1;
        press(game, {Action::MenuRight});  // -> 2
        kirpich::systems::selectTypeBHeight(game);
        EXPECT_EQ(game.spriteRenderer.slots[1].x, kTypeBStartHeightCursorCoordinates[2].x);
        EXPECT_EQ(game.spriteRenderer.slots[1].spriteId,
                  static_cast<SpriteId>(kDigitSpriteBase + 2));
    }

    // $13 transitions, each unhiding slot 0.
    struct T { Action act; GameState next; };
    for (const T t : std::array<T, 3>{{{Action::Start, GameState::INIT_GAME},
                                       {Action::Confirm, GameState::TYPE_B_HEIGHT_SELECTION},
                                       {Action::Back, GameState::INIT_TYPE_SELECTION}}}) {
        GameContext game = menuContext();
        game.spriteRenderer.slots[0].hidden = true;
        press(game, {t.act});
        kirpich::systems::selectTypeBLevel(game);
        EXPECT_EQ(game.flow.gameState, t.next);
        EXPECT_FALSE(game.spriteRenderer.slots[0].hidden);
    }
    // $14 transitions, each unhiding slot 1.
    for (const T t : std::array<T, 3>{{{Action::Start, GameState::INIT_GAME},
                                       {Action::Confirm, GameState::INIT_GAME},
                                       {Action::Back, GameState::TYPE_B_LEVEL_SELECTION}}}) {
        GameContext game = menuContext();
        game.spriteRenderer.slots[1].hidden = true;
        press(game, {t.act});
        kirpich::systems::selectTypeBHeight(game);
        EXPECT_EQ(game.flow.gameState, t.next);
        EXPECT_FALSE(game.spriteRenderer.slots[1].hidden);
    }
}

// ── Test 6: DifficultyInitVectors ───────────────────────────────────────────────────────────────
// GameState_10 / GameState_12 (tetris.asm:3317-3441): sprite loads, cursor seeding (both Type B
// cursors), the menu-move cue on entry (the init screens enter updateDigitCursor at its top), the
// refresh hook, and the new-top-score fork.
TEST(MenuScreens, DifficultyInitVectors) {
    // Type A init: one cursor loaded from Data_26DB, seeded at the current level, cue + refresh, -> $11.
    {
        int refreshes = 0;
        auto probe = [&](GameContext&) { ++refreshes; };
        GameContext game;
        game.flow.typeALevel = 6;
        game.engine.oam[39] = OamEntry{.y = 0x22};
        kirpich::systems::initTypeADifficultyScreen(game, probe);
        // Cleared, then the cursors drawn over the front of it (:3331), so the witness for the clear
        // is an entry past everything they draw. The second descriptor is hidden rather than absent —
        // the original renders both and hides one by position — so it occupies entries too.
        EXPECT_EQ(game.engine.oam[39], OamEntry{});
        EXPECT_NE(game.engine.oam[0], OamEntry{}) << "the digit cursor should have been drawn";
        EXPECT_EQ(game.engine.oam[1].y, 0xFF) << "the hidden descriptor draws off-screen";
        EXPECT_EQ(game.spriteRenderer.slots[0].x, kTypeALevelCursorCoordinates[6].x);
        EXPECT_EQ(game.spriteRenderer.slots[0].spriteId,
                  static_cast<SpriteId>(kDigitSpriteBase + 6));
        EXPECT_TRUE(game.spriteRenderer.slots[1].hidden);  // one sprite + terminator hides slot 1
        EXPECT_EQ(game.audioCues.square, SquareSfxId::TINK);  // init enters UpdateDigitCursor at its top
        EXPECT_EQ(refreshes, 1);
        EXPECT_EQ(game.flow.gameState, GameState::TYPE_A_LEVEL_SELECTION);
    }
    // Type B init: two cursors seeded (level slot 0, height slot 1), cue + refresh, -> $13.
    {
        int refreshes = 0;
        auto probe = [&](GameContext&) { ++refreshes; };
        GameContext game;
        game.flow.typeBLevel = 2;
        game.flow.typeBStartHeight = 4;
        kirpich::systems::initTypeBDifficultyScreen(game, probe);
        EXPECT_EQ(game.spriteRenderer.slots[0].x, kTypeBLevelCursorCoordinates[2].x);
        EXPECT_EQ(game.spriteRenderer.slots[0].spriteId,
                  static_cast<SpriteId>(kDigitSpriteBase + 2));
        EXPECT_EQ(game.spriteRenderer.slots[1].x, kTypeBStartHeightCursorCoordinates[4].x);
        EXPECT_EQ(game.spriteRenderer.slots[1].spriteId,
                  static_cast<SpriteId>(kDigitSpriteBase + 4));
        EXPECT_EQ(game.audioCues.square, SquareSfxId::TINK);
        EXPECT_EQ(refreshes, 1);
        EXPECT_EQ(game.flow.gameState, GameState::TYPE_B_LEVEL_SELECTION);
    }
    // New-top-score fork routes both inits to name entry instead.
    for (const bool typeB : {false, true}) {
        GameContext game;
        game.highScores.newTopScore = true;
        if (typeB) {
            kirpich::systems::initTypeBDifficultyScreen(game);
        } else {
            kirpich::systems::initTypeADifficultyScreen(game);
        }
        EXPECT_EQ(game.flow.gameState, GameState::ENTER_TOP_SCORE);
    }
    // No top score: the init switches music (a song cue is written).
    {
        GameContext game;
        game.flow.musicType = MusicType::MUSIC_A;
        game.highScores.newTopScore = false;
        kirpich::systems::initTypeADifficultyScreen(game);
        EXPECT_EQ(game.flow.gameState, GameState::TYPE_A_LEVEL_SELECTION);
        EXPECT_EQ(game.audioCues.music, MusicId::TYPE_A);  // $1C - $17 = 5
    }
}

// The heart-mode indicator is drawn one cell past the heading, on the cell the tilemap left as the
// heading strip's right-hand pad - so with the heart shown the strip ends flush against it while the
// left keeps its pad. Each difficulty init, in heart mode, extends the strip one cell so the cell after
// the indicator matches the pad before the heading; in normal mode the heading is the cartridge's and
// the cell past the strip is the background. Swept over all three screens, which share the geometry.
TEST(MenuScreens, HeartModeExtendsTheHeadingStripPastTheIndicator) {
    namespace sys = kirpich::systems;
    const std::size_t row     = sys::kDifficultyHeadingRow;
    const std::size_t leftPad = sys::kDifficultyHeadingCol - 1;                     // the pad before "A"
    const std::size_t extCol  = sys::kDifficultyHeadingCol + sys::kDifficultyHeadingCols + 1;  // after the heart

    const auto check = [&](auto init) {
        GameContext on;
        on.flow.heartMode = 1;
        init(on, sys::TopScoresRefresh{});
        EXPECT_EQ(on.display.map[row][extCol], on.display.map[row][leftPad])
            << "heart on: the strip pads the indicator the way it pads the heading";

        GameContext off;
        off.flow.heartMode = 0;
        init(off, sys::TopScoresRefresh{});
        EXPECT_NE(off.display.map[row][extCol], off.display.map[row][leftPad])
            << "heart off: the heading is the cartridge's, and the cell past the strip is background";
    };

    check(sys::initTypeADifficultyScreen);
    check(sys::initTypeBDifficultyScreen);
    check(sys::initTypeCDifficultyScreen);
}

// ── Test 7: BlinkAndActionRows ──────────────────────────────────────────────────────────────────
// The blink law (timer-gated toggle, 16-reload, XOR semantics), the installer covering exactly the
// eight selection slots, and the menu-action held-set adapter.
TEST(MenuScreens, BlinkAndActionRows) {
    // Blink unit law: gated on timer1, reloads 16, toggles (XOR) — a no-op while the timer counts.
    {
        GameContext game;  // timer1 == 0, cursor visible
        kirpich::systems::blinkCursor(game, 0);
        EXPECT_EQ(game.flow.timer1, kBlinkReload);
        EXPECT_TRUE(game.spriteRenderer.slots[0].hidden);
        kirpich::systems::blinkCursor(game, 0);  // timer still counting -> no-op
        EXPECT_EQ(game.flow.timer1, kBlinkReload);
        EXPECT_TRUE(game.spriteRenderer.slots[0].hidden);
        game.flow.timer1 = 0;
        kirpich::systems::blinkCursor(game, 0);  // toggles back
        EXPECT_FALSE(game.spriteRenderer.slots[0].hidden);
    }

    // Blink composes with the frame dispatcher's timer decrement: the cursor toggles once per 16-frame
    // cycle. Drive game-type selection (slot 1) with no input.
    {
        GameStateDispatcher dispatcher;
        kirpich::systems::installMenuScreenHandlers(dispatcher);
        GameContext game;
        game.flow.gameState = GameState::SELECT_GAME_TYPE;  // timer1 starts at 0
        const retropp::ActionSet none;

        dispatcher.tick(game, none);  // timer1 0 -> blink toggles hidden, reload 16, decrement -> 15
        EXPECT_TRUE(game.spriteRenderer.slots[1].hidden);
        for (int i = 0; i < 15; ++i) {
            dispatcher.tick(game, none);  // counts 15 -> 0 with no blink
        }
        EXPECT_TRUE(game.spriteRenderer.slots[1].hidden);
        dispatcher.tick(game, none);  // timer1 0 again -> blink toggles back
        EXPECT_FALSE(game.spriteRenderer.slots[1].hidden);
    }

    // The installer wires the eight selection handlers: a seeded tick reaches selectGameType.
    {
        GameStateDispatcher dispatcher;
        kirpich::systems::installMenuScreenHandlers(dispatcher);
        GameContext game;
        game.flow.gameState = GameState::SELECT_GAME_TYPE;
        retropp::ActionSet held;
        held.set(retropp::actionId(Action::MenuRight), true);
        dispatcher.tick(game, held);
        EXPECT_EQ(game.flow.gameType, GameType::TYPE_B);  // selectGameType ran

        // The bare $09 slot keeps its default stub: a tick there transitions nothing.
        GameContext idle;
        idle.flow.gameState = GameState::STATE_09_UNUSED;
        dispatcher.tick(idle, held);
        EXPECT_EQ(idle.flow.gameState, GameState::STATE_09_UNUSED);
        EXPECT_EQ(idle.flow.gameType, GameType{});  // untouched
    }

    // The held-set adapter carries the six menu actions.
    {
        retropp::InputState state;
        retropp::InputSample sample;
        sample.players[0].held = actionSet({Action::MenuUp, Action::MenuDown, Action::MenuLeft,
                                            Action::MenuRight, Action::Confirm, Action::Back});
        std::array<retropp::ActionSet, retropp::kMaxPlayers> pressed{};
        pressed[0] = sample.players[0].held;
        state.sampleTick(sample, pressed);
        EXPECT_EQ(kirpich::systems::heldActions(state),
                  actionSet({Action::MenuUp, Action::MenuDown, Action::MenuLeft, Action::MenuRight,
                             Action::Confirm, Action::Back}));
    }
}

// ── The mouse ─────────────────────────────────────────────────────────────────────────────────────
//
// systems/menu_screens.h § The mouse: a left click on a choice is that choice's move, on the cursor's own
// choice Start, on the other section's choice a step into that section with the move made there; the right
// button is Back wherever B is. The pixels below are in the Game Boy's screen: an object stored at (x, y)
// draws its top-left corner at (x - 8, y - 16).

namespace {

using kirpich::kMusicTypeSpriteCoordinates;
using kirpich::systems::cursorArea;
using kirpich::systems::cursorChoiceAt;
using kirpich::systems::riseChoiceAt;

// A left click at the pixel (x, y).
void clickAt(GameContext& game, int x, int y) {
    game.joypad.pointer = {.cursor = {x, y}, .onScreen = true, .moved = true, .clicked = true};
}

// The right button, pressed over the middle of the picture.
void rightClickOnScreen(GameContext& game) {
    game.joypad.pointer = {.cursor = {80, 72}, .onScreen = true, .rightClicked = true};
}

// The pixel at the top-left corner of a digit cursor standing on `at`.
retropp::Vec2i digitCorner(kirpich::SpriteCoordinate at) {
    return {at.x - 8, at.y - 16};
}

}  // namespace

// A digit cursor covers its one cell; a label cursor its six-letter word, which the label sprites draw
// from 24 pixels left of their position (data/sprites.h) - and one pixel further right, for the carry the
// position law leaks from the negative offset (systems/sprite_renderer.cpp).
TEST(MenuScreensMouse, ACursorCoversWhatItDraws) {
    EXPECT_EQ(cursorArea({.y = 64, .x = 48}, SpriteId::DIGIT_0),
              (retropp::IntRect{.x = 40, .y = 48, .width = 8, .height = 8}));
    EXPECT_EQ(cursorArea({.y = 0x38, .x = 0x37}, SpriteId::A_TYPE),
              (retropp::IntRect{.x = 24, .y = 40, .width = 48, .height = 8}));
    EXPECT_EQ(cursorArea(kMusicTypeSpriteCoordinates[3], SpriteId::OFF),
              (retropp::IntRect{.x = 88, .y = 112, .width = 48, .height = 8}));
}

// Each level's cell, corner to corner, and nothing in the gaps between them.
TEST(MenuScreensMouse, EveryLevelIsFoundOnItsOwnCell) {
    for (std::uint8_t level = 0; level < kTypeALevelCursorCoordinates.size(); ++level) {
        const retropp::Vec2i corner = digitCorner(kTypeALevelCursorCoordinates[level]);
        EXPECT_EQ(cursorChoiceAt(kTypeALevelCursorCoordinates, SpriteId::DIGIT_0, corner.x, corner.y),
                  level);
        EXPECT_EQ(cursorChoiceAt(kTypeALevelCursorCoordinates, SpriteId::DIGIT_0, corner.x + 7,
                                 corner.y + 7),
                  level);
        EXPECT_EQ(cursorChoiceAt(kTypeALevelCursorCoordinates, SpriteId::DIGIT_0, corner.x + 8,
                                 corner.y),
                  std::nullopt)
            << "the gap right of level " << int(level);
        EXPECT_EQ(cursorChoiceAt(kTypeALevelCursorCoordinates, SpriteId::DIGIT_0, corner.x,
                                 corner.y + 8),
                  std::nullopt)
            << "the gap below level " << int(level);
    }
}

// Each rise compartment is the sixteen pixels its cell is centered in, on its value's row.
TEST(MenuScreensMouse, EveryRiseIsFoundInItsCompartment) {
    struct Probe { int x; int y; std::optional<std::uint8_t> rise; };
    for (const Probe p : std::array<Probe, 10>{{
             {100, 48, 0}, {115, 55, 0}, {116, 48, 1}, {131, 48, 1}, {132, 48, 2}, {147, 71, 5},
             {99, 48, std::nullopt}, {148, 64, std::nullopt}, {100, 56, std::nullopt},
             {100, 47, std::nullopt}}}) {
        EXPECT_EQ(riseChoiceAt(p.x, p.y), p.rise) << p.x << "," << p.y;
    }
}

// The game-type screen: a click on the other type moves the cursor there; on the cursor's own, nothing (the
// forward arrow is the way on); on a music choice, the music screen with that choice made; the right button,
// the title screen.
TEST(MenuScreensMouse, TheGameTypeScreenTakesTheMouse) {
    {
        GameContext game = menuContext();
        game.flow.gameType  = GameType::TYPE_A;
        game.flow.gameState = GameState::SELECT_GAME_TYPE;
        clickAt(game, 0x77 - 8, 0x38 - 16);  // inside the B label
        kirpich::systems::selectGameType(game);
        EXPECT_EQ(game.flow.gameType, GameType::TYPE_B);
        EXPECT_EQ(game.audioCues.square, SquareSfxId::TINK);
        EXPECT_EQ(game.spriteRenderer.slots[1].spriteId, SpriteId::B_TYPE);
        EXPECT_EQ(game.flow.gameState, GameState::SELECT_GAME_TYPE);
    }
    {
        GameContext game = menuContext();
        game.flow.gameState = GameState::SELECT_GAME_TYPE;
        game.flow.gameType  = GameType::TYPE_B;
        clickAt(game, 0x77 - 8, 0x38 - 16);
        kirpich::systems::selectGameType(game);
        EXPECT_EQ(game.flow.gameState, GameState::SELECT_GAME_TYPE);
        EXPECT_EQ(game.flow.gameType, GameType::TYPE_B);
        EXPECT_EQ(game.audioCues.square, SquareSfxId::NONE);
    }
    {
        GameContext game = menuContext();
        game.flow.musicType = MusicType::MUSIC_A;
        const retropp::IntRect off = cursorArea(kMusicTypeSpriteCoordinates[3], SpriteId::OFF);
        clickAt(game, off.x + 20, off.y + 4);
        kirpich::systems::selectGameType(game);
        EXPECT_EQ(game.flow.gameState, GameState::SELECT_MUSIC_TYPE);
        EXPECT_EQ(game.flow.musicType, MusicType::OFF);
        EXPECT_EQ(game.audioCues.music, MusicId::STOP);
        EXPECT_EQ(game.spriteRenderer.slots[0].x, kMusicTypeSpriteCoordinates[3].x);
    }
    {
        GameContext game = menuContext();
        game.flow.gameState = GameState::SELECT_GAME_TYPE;
        rightClickOnScreen(game);
        kirpich::systems::selectGameType(game);
        EXPECT_EQ(game.flow.gameState, GameState::INIT_TITLE_SCREEN);
    }
    {
        GameContext game = menuContext();
        game.flow.gameState = GameState::SELECT_GAME_TYPE;
        game.multiplayer.isMultiplayer = true;
        rightClickOnScreen(game);
        kirpich::systems::selectGameType(game);
        EXPECT_EQ(game.flow.gameState, GameState::SELECT_GAME_TYPE);
    }
}

// The music screen: a click on another choice moves there and switches the music; on the cursor's own,
// nothing (the forward arrow is the way on); on a game type, back up to that screen with the type chosen; the right button, the game type. In
// two player the game type is not the music screen's to reach and the right button does nothing.
TEST(MenuScreensMouse, TheMusicScreenTakesTheMouse) {
    const auto clickMusic = [](GameContext& game, std::size_t index) {
        const kirpich::SpriteCoordinate at = kMusicTypeSpriteCoordinates[index];
        clickAt(game, at.x - 8, at.y - 16);
    };
    {
        GameContext game = menuContext();
        game.flow.gameState = GameState::SELECT_MUSIC_TYPE;
        game.flow.musicType = MusicType::MUSIC_A;
        clickMusic(game, 2);
        kirpich::systems::selectMusicType(game);
        EXPECT_EQ(game.flow.musicType, MusicType::MUSIC_C);
        EXPECT_EQ(game.audioCues.square, SquareSfxId::TINK);
        EXPECT_EQ(game.audioCues.music, MusicId::TYPE_C);
        EXPECT_EQ(game.flow.gameState, GameState::SELECT_MUSIC_TYPE);
    }
    {
        GameContext game = menuContext();
        game.flow.gameState = GameState::SELECT_MUSIC_TYPE;
        game.flow.gameType  = GameType::TYPE_A;
        game.flow.musicType = MusicType::MUSIC_C;
        clickMusic(game, 2);
        kirpich::systems::selectMusicType(game);
        EXPECT_EQ(game.flow.gameState, GameState::SELECT_MUSIC_TYPE);
        EXPECT_EQ(game.audioCues.square, SquareSfxId::NONE);
        EXPECT_EQ(game.audioCues.music, MusicId{});
    }
    for (const bool twoPlayer : {false, true}) {
        GameContext game = menuContext();
        game.flow.gameState = GameState::SELECT_MUSIC_TYPE;
        game.flow.gameType  = GameType::TYPE_A;
        game.multiplayer.isMultiplayer = twoPlayer;
        clickAt(game, 0x77 - 8, 0x38 - 16);
        kirpich::systems::selectMusicType(game);
        EXPECT_EQ(game.flow.gameState,
                  twoPlayer ? GameState::SELECT_MUSIC_TYPE : GameState::SELECT_GAME_TYPE);
        EXPECT_EQ(game.flow.gameType, twoPlayer ? GameType::TYPE_A : GameType::TYPE_B);

        GameContext right = menuContext();
        right.flow.gameState = GameState::SELECT_MUSIC_TYPE;
        right.multiplayer.isMultiplayer = twoPlayer;
        rightClickOnScreen(right);
        kirpich::systems::selectMusicType(right);
        EXPECT_EQ(right.flow.gameState,
                  twoPlayer ? GameState::SELECT_MUSIC_TYPE : GameState::SELECT_GAME_TYPE);
    }
}

// The Type A level screen: a click on another level moves there and refreshes the top scores; on the
// cursor's own, nothing (the forward arrow is the way on); the right button, the config screen.
TEST(MenuScreensMouse, TheTypeALevelScreenTakesTheMouse) {
    int refreshes = 0;
    const kirpich::systems::TopScoresRefresh refresh = [&refreshes](GameContext&) { ++refreshes; };

    GameContext game = menuContext();
    game.flow.gameState  = GameState::TYPE_A_LEVEL_SELECTION;
    game.flow.typeALevel = 2;
    const retropp::Vec2i seven = digitCorner(kTypeALevelCursorCoordinates[7]);
    clickAt(game, seven.x + 3, seven.y + 3);
    kirpich::systems::selectTypeALevel(game, refresh);
    EXPECT_EQ(game.flow.typeALevel, 7);
    EXPECT_EQ(game.audioCues.square, SquareSfxId::TINK);
    EXPECT_EQ(refreshes, 1);
    EXPECT_EQ(game.spriteRenderer.slots[0].x, kTypeALevelCursorCoordinates[7].x);
    EXPECT_EQ(game.spriteRenderer.slots[0].spriteId, static_cast<SpriteId>(kDigitSpriteBase + 7));
    EXPECT_EQ(game.flow.gameState, GameState::TYPE_A_LEVEL_SELECTION);

    game.audioCues = {};
    clickAt(game, seven.x, seven.y);
    kirpich::systems::selectTypeALevel(game, refresh);
    EXPECT_EQ(game.flow.gameState, GameState::TYPE_A_LEVEL_SELECTION);
    EXPECT_EQ(game.audioCues.square, SquareSfxId::NONE);
    EXPECT_EQ(refreshes, 1);

    GameContext right = menuContext();
    right.flow.gameState = GameState::TYPE_A_LEVEL_SELECTION;
    rightClickOnScreen(right);
    kirpich::systems::selectTypeALevel(right);
    EXPECT_EQ(right.flow.gameState, GameState::INIT_TYPE_SELECTION);
}

// The Type B screen's two boxes: a click on the height box from the level goes on to the height with
// that height chosen, and a click on the level box from the height goes back with that level chosen; a
// click on either cursor's own choice does nothing; the right button steps back.
TEST(MenuScreensMouse, TheTypeBScreenTakesTheMouseInBothBoxes) {
    const auto click = [](GameContext& game, kirpich::SpriteCoordinate at) {
        const retropp::Vec2i corner = digitCorner(at);
        clickAt(game, corner.x + 4, corner.y + 4);
    };
    {
        GameContext game = menuContext();
        game.flow.typeBLevel = 1;
        click(game, kTypeBLevelCursorCoordinates[9]);
        kirpich::systems::selectTypeBLevel(game);
        EXPECT_EQ(game.flow.typeBLevel, 9);
        EXPECT_EQ(game.spriteRenderer.slots[0].x, kTypeBLevelCursorCoordinates[9].x);
        EXPECT_EQ(game.audioCues.square, SquareSfxId::TINK);
    }
    {
        GameContext game = menuContext();
        game.flow.gameState        = GameState::TYPE_B_LEVEL_SELECTION;
        game.flow.typeBStartHeight = 0;
        game.spriteRenderer.slots[0].hidden = true;
        click(game, kTypeBStartHeightCursorCoordinates[4]);
        kirpich::systems::selectTypeBLevel(game);
        EXPECT_EQ(game.flow.gameState, GameState::TYPE_B_HEIGHT_SELECTION);
        EXPECT_EQ(game.flow.typeBStartHeight, 4);
        EXPECT_EQ(game.spriteRenderer.slots[1].x, kTypeBStartHeightCursorCoordinates[4].x);
        EXPECT_FALSE(game.spriteRenderer.slots[0].hidden);
    }
    {
        GameContext game = menuContext();
        game.flow.gameState  = GameState::TYPE_B_HEIGHT_SELECTION;
        game.flow.typeBLevel = 0;
        game.spriteRenderer.slots[1].hidden = true;
        click(game, kTypeBLevelCursorCoordinates[6]);
        kirpich::systems::selectTypeBHeight(game);
        EXPECT_EQ(game.flow.gameState, GameState::TYPE_B_LEVEL_SELECTION);
        EXPECT_EQ(game.flow.typeBLevel, 6);
        EXPECT_FALSE(game.spriteRenderer.slots[1].hidden);
    }
    {
        GameContext game = menuContext();
        game.flow.typeBStartHeight = 2;
        click(game, kTypeBStartHeightCursorCoordinates[5]);
        kirpich::systems::selectTypeBHeight(game);
        EXPECT_EQ(game.flow.typeBStartHeight, 5);
        EXPECT_EQ(game.audioCues.square, SquareSfxId::TINK);
    }
    {
        GameContext level = menuContext();
        level.flow.gameState  = GameState::TYPE_B_LEVEL_SELECTION;
        level.flow.typeBLevel = 3;
        click(level, kTypeBLevelCursorCoordinates[3]);
        kirpich::systems::selectTypeBLevel(level);
        EXPECT_EQ(level.flow.gameState, GameState::TYPE_B_LEVEL_SELECTION);
        EXPECT_EQ(level.audioCues.square, SquareSfxId::NONE);

        GameContext height = menuContext();
        height.flow.gameState        = GameState::TYPE_B_HEIGHT_SELECTION;
        height.flow.typeBStartHeight = 3;
        click(height, kTypeBStartHeightCursorCoordinates[3]);
        kirpich::systems::selectTypeBHeight(height);
        EXPECT_EQ(height.flow.gameState, GameState::TYPE_B_HEIGHT_SELECTION);
        EXPECT_EQ(height.audioCues.square, SquareSfxId::NONE);
    }
    {
        GameContext level = menuContext();
        level.flow.gameState = GameState::TYPE_B_LEVEL_SELECTION;
        rightClickOnScreen(level);
        kirpich::systems::selectTypeBLevel(level);
        EXPECT_EQ(level.flow.gameState, GameState::INIT_TYPE_SELECTION);

        GameContext height = menuContext();
        height.flow.gameState = GameState::TYPE_B_HEIGHT_SELECTION;
        rightClickOnScreen(height);
        kirpich::systems::selectTypeBHeight(height);
        EXPECT_EQ(height.flow.gameState, GameState::TYPE_B_LEVEL_SELECTION);
    }
}

// Moving the mouse over a choice without clicking does nothing, and a click off every choice leaves the
// frame to the buttons.
TEST(MenuScreensMouse, OnlyAClickOnAChoiceActs) {
    GameContext game = menuContext();
    game.flow.gameState  = GameState::TYPE_A_LEVEL_SELECTION;
    game.flow.typeALevel = 0;
    const retropp::Vec2i five = digitCorner(kTypeALevelCursorCoordinates[5]);
    game.joypad.pointer = {.cursor = five, .onScreen = true, .moved = true};
    kirpich::systems::selectTypeALevel(game);
    EXPECT_EQ(game.flow.typeALevel, 0);
    EXPECT_EQ(game.audioCues.square, SquareSfxId::NONE);

    clickAt(game, 80, 30);  // between the heading and the level box: no choice, no arrow
    press(game, {Action::MenuRight});
    kirpich::systems::selectTypeALevel(game);
    EXPECT_EQ(game.flow.typeALevel, 1);
    EXPECT_EQ(game.flow.gameState, GameState::TYPE_A_LEVEL_SELECTION);

    GameContext off = menuContext();
    off.flow.gameState  = GameState::TYPE_A_LEVEL_SELECTION;
    off.flow.typeALevel = 0;
    off.joypad.pointer = {.cursor = five, .onScreen = false, .clicked = true};
    kirpich::systems::selectTypeALevel(off);
    EXPECT_EQ(off.flow.typeALevel, 0);
}

// The third section: a click on the other label chooses it, on the chosen one Start; the right button,
// the game type. Its labels are the halves of its choice row inside the walls and either side of the
// divider.
TEST(MenuScreensMouse, TheThirdSectionTakesTheMouse) {
    using kirpich::render::configSectionChoiceAt;
    const int row = kirpich::systems::kConfigSectionTop + 3 * 8;
    EXPECT_EQ(configSectionChoiceAt(24, row), false);
    EXPECT_EQ(configSectionChoiceAt(79, row + 7), false);
    EXPECT_EQ(configSectionChoiceAt(80, row), std::nullopt);   // the divider
    EXPECT_EQ(configSectionChoiceAt(88, row), true);
    EXPECT_EQ(configSectionChoiceAt(135, row), true);
    EXPECT_EQ(configSectionChoiceAt(136, row), std::nullopt);  // the right wall
    EXPECT_EQ(configSectionChoiceAt(23, row), std::nullopt);   // the left wall
    EXPECT_EQ(configSectionChoiceAt(24, row - 1), std::nullopt);
    EXPECT_EQ(configSectionChoiceAt(24, row + 8), std::nullopt);

    GameContext game = menuContext();
    game.flow.gameState          = GameState::SELECT_MODE_OPTION;
    game.flow.gameType           = GameType::TYPE_A;
    game.screens.modeOptionRight = false;
    clickAt(game, 100, row + 2);
    kirpich::systems::selectModeOption(game);
    EXPECT_TRUE(game.screens.modeOptionRight);
    EXPECT_EQ(game.audioCues.square, SquareSfxId::TINK);
    EXPECT_EQ(game.flow.gameState, GameState::SELECT_MODE_OPTION);

    game.audioCues = {};
    clickAt(game, 100, row + 2);
    kirpich::systems::selectModeOption(game);
    EXPECT_EQ(game.flow.gameState, GameState::INIT_TYPE_A_DIFFICULTY);
    EXPECT_EQ(game.audioCues.square, SquareSfxId::CHANGE_SCREEN);

    GameContext right = menuContext();
    right.flow.gameState = GameState::SELECT_MODE_OPTION;
    rightClickOnScreen(right);
    kirpich::systems::selectModeOption(right);
    EXPECT_EQ(right.flow.gameState, GameState::SELECT_GAME_TYPE);
}

// With the third section shown the game-type box is a row higher and the music box a row lower, and a
// click finds each choice where its cursor is drawn.
TEST(MenuScreensMouse, TheThirdSectionMovesTheChoicesWithTheirBoxes) {
    constexpr int kShift = kirpich::systems::kConfigSectionShiftPixels;
    const retropp::IntRect a = cursorArea({.y = 0x38, .x = 0x37}, SpriteId::A_TYPE);
    const retropp::IntRect off = cursorArea(kMusicTypeSpriteCoordinates[3], SpriteId::OFF);

    GameContext lifted = menuContext();
    lifted.flow.gameType = GameType::TYPE_B;
    clickAt(lifted, a.x + 2, a.y - kShift + 1);
    kirpich::systems::selectGameType(lifted, /*showSection=*/true);
    EXPECT_EQ(lifted.flow.gameType, GameType::TYPE_A);

    GameContext unshifted = menuContext();
    unshifted.flow.gameType = GameType::TYPE_B;
    clickAt(unshifted, a.x + 2, a.y - kShift + 1);
    kirpich::systems::selectGameType(unshifted, /*showSection=*/false);
    EXPECT_EQ(unshifted.flow.gameType, GameType::TYPE_B);

    GameContext dropped = menuContext();
    dropped.flow.musicType = MusicType::MUSIC_A;
    clickAt(dropped, off.x + 2, off.y + off.height + 1);
    kirpich::systems::selectGameType(dropped, /*showSection=*/true);
    EXPECT_EQ(dropped.flow.gameState, GameState::SELECT_MUSIC_TYPE);
    EXPECT_EQ(dropped.flow.musicType, MusicType::OFF);
    EXPECT_EQ(dropped.spriteRenderer.slots[0].y, kMusicTypeSpriteCoordinates[3].y + kShift);
}

// The one-player selection screens' arrows (systems/menu_screens.h § The arrows): up on the game-type, music,
// level, height and rise boxes in one-player play, and nowhere else.
TEST(MenuScreensMouse, TheSelectionScreensHaveArrowsInOnePlayerOnly) {
    using kirpich::systems::selectionArrowsShown;
    for (const GameState state :
         {GameState::SELECT_GAME_TYPE, GameState::SELECT_MUSIC_TYPE, GameState::TYPE_A_LEVEL_SELECTION,
          GameState::TYPE_B_LEVEL_SELECTION, GameState::TYPE_B_HEIGHT_SELECTION,
          GameState::TYPE_C_LEVEL_SELECTION, GameState::TYPE_C_RISE_SELECTION}) {
        GameContext game = menuContext();
        game.flow.gameState = state;
        EXPECT_TRUE(selectionArrowsShown(game)) << static_cast<int>(state);
        game.multiplayer.isMultiplayer = true;
        EXPECT_FALSE(selectionArrowsShown(game)) << static_cast<int>(state);
    }
    for (const GameState state : {GameState::SELECT_MODE_OPTION, GameState::TITLE_SCREEN,
                                  GameState::ENTER_TOP_SCORE, GameState::SELECT_2P_HEIGHT}) {
        GameContext game = menuContext();
        game.flow.gameState = state;
        EXPECT_FALSE(selectionArrowsShown(game)) << static_cast<int>(state);
    }
}

// The forward arrow on the difficulty screens is the round, from any box; the back arrow is what B does there.
TEST(MenuScreensMouse, TheDifficultyScreensArrowsStartAndGoBack) {
    const auto forward = [](GameContext& game) { clickAt(game, 150, 135); };
    const auto back    = [](GameContext& game) { clickAt(game, 6, 6); };
    struct Case {
        GameState state;
        void (*handler)(GameContext&, const kirpich::systems::TopScoresRefresh&);
        GameState backTo;
    };
    for (const Case c : std::array<Case, 5>{{
             {GameState::TYPE_A_LEVEL_SELECTION, kirpich::systems::selectTypeALevel,
              GameState::INIT_TYPE_SELECTION},
             {GameState::TYPE_B_LEVEL_SELECTION, kirpich::systems::selectTypeBLevel,
              GameState::INIT_TYPE_SELECTION},
             {GameState::TYPE_B_HEIGHT_SELECTION, kirpich::systems::selectTypeBHeight,
              GameState::TYPE_B_LEVEL_SELECTION},
             {GameState::TYPE_C_LEVEL_SELECTION, kirpich::systems::selectTypeCLevel,
              GameState::INIT_TYPE_SELECTION},
             {GameState::TYPE_C_RISE_SELECTION, kirpich::systems::selectTypeCRise,
              GameState::TYPE_C_LEVEL_SELECTION}}}) {
        GameContext on = menuContext();
        on.flow.gameState = c.state;
        forward(on);
        c.handler(on, {});
        EXPECT_EQ(on.flow.gameState, GameState::INIT_GAME) << static_cast<int>(c.state);

        GameContext off = menuContext();
        off.flow.gameState = c.state;
        back(off);
        c.handler(off, {});
        EXPECT_EQ(off.flow.gameState, c.backTo) << static_cast<int>(c.state);
    }
}

// Each difficulty screen finds the mouse where it is as it opens, as the config screen does.
TEST(MenuScreensMouse, TheDifficultyScreensFindTheMouseAsTheyOpen) {
    for (void (*init)(GameContext&, const kirpich::systems::TopScoresRefresh&) :
         {kirpich::systems::initTypeADifficultyScreen, kirpich::systems::initTypeBDifficultyScreen,
          kirpich::systems::initTypeCDifficultyScreen}) {
        GameContext here;
        here.joypad.pointer = {.cursor = {60, 60}, .onScreen = true};
        init(here, {});
        EXPECT_TRUE(here.selectionScreens.mouseHere);

        GameContext away;
        away.selectionScreens.mouseHere = true;
        init(away, {});
        EXPECT_EQ(away.selectionScreens.mouseHere, kirpich::kFingerIsThePointer);
    }
}

// Opening the config screen finds the mouse where it is: here if it is over the picture anywhere but the corner a
// mouse that has never moved is reported at.
TEST(MenuScreensMouse, OpeningTheConfigScreenFindsTheMouse) {
    GameContext game;
    game.flow.gameType  = GameType::TYPE_A;
    game.flow.musicType = MusicType::MUSIC_A;
    game.joypad.pointer = {.cursor = {60, 60}, .onScreen = true};
    kirpich::systems::initConfigScreen(game);
    EXPECT_TRUE(game.selectionScreens.mouseHere);

    game.joypad.pointer = {};
    kirpich::systems::initConfigScreen(game);
    EXPECT_EQ(game.selectionScreens.mouseHere, kirpich::kFingerIsThePointer);
}

// The forward arrow is Start from either box, with whatever the cursors are on - nothing has to be chosen first.
TEST(MenuScreensMouse, TheForwardArrowGoesOnWithWhatIsChosen) {
    const auto clickForward = [](GameContext& game) { clickAt(game, 150, 135); };

    GameContext type = menuContext();
    type.flow.gameState = GameState::SELECT_GAME_TYPE;
    type.flow.gameType  = GameType::TYPE_A;
    type.spriteRenderer.slots[1].hidden = true;
    clickForward(type);
    kirpich::systems::selectGameType(type);
    EXPECT_EQ(type.flow.gameState, GameState::INIT_TYPE_A_DIFFICULTY);
    EXPECT_EQ(type.audioCues.square, SquareSfxId::CHANGE_SCREEN);
    EXPECT_FALSE(type.spriteRenderer.slots[1].hidden);

    GameContext music = menuContext();
    music.flow.gameState = GameState::SELECT_MUSIC_TYPE;
    music.flow.gameType  = GameType::TYPE_B;
    clickForward(music);
    kirpich::systems::selectMusicType(music);
    EXPECT_EQ(music.flow.gameState, GameState::INIT_TYPE_B_DIFFICULTY);
    EXPECT_EQ(music.audioCues.square, SquareSfxId::CHANGE_SCREEN);
}

// The back arrow does what B does: the title screen from the game type, the game type from the music.
TEST(MenuScreensMouse, TheBackArrowGoesBackASection) {
    GameContext type = menuContext();
    type.flow.gameState = GameState::SELECT_GAME_TYPE;
    clickAt(type, 6, 6);
    kirpich::systems::selectGameType(type);
    EXPECT_EQ(type.flow.gameState, GameState::INIT_TITLE_SCREEN);

    GameContext music = menuContext();
    music.flow.gameState = GameState::SELECT_MUSIC_TYPE;
    clickAt(music, 6, 6);
    kirpich::systems::selectMusicType(music);
    EXPECT_EQ(music.flow.gameState, GameState::SELECT_GAME_TYPE);

    // The mouse is here from its first move over the picture until it leaves, which is when the arrows are drawn.
    GameContext here = menuContext();
    here.flow.gameState = GameState::SELECT_GAME_TYPE;
    here.joypad.pointer = {.cursor = {80, 72}, .onScreen = true, .moved = true};
    kirpich::systems::selectGameType(here);
    EXPECT_TRUE(here.selectionScreens.mouseHere);
    here.joypad.pointer = {};
    kirpich::systems::selectGameType(here);
    EXPECT_EQ(here.selectionScreens.mouseHere, kirpich::kFingerIsThePointer);
}

// In two-player play the music screen has no arrows: a click in either corner does nothing.
TEST(MenuScreensMouse, TheTwoPlayerMusicScreenHasNoArrows) {
    for (const retropp::Vec2i corner : {retropp::Vec2i{6, 6}, {150, 135}}) {
        GameContext game = menuContext();
        game.flow.gameState            = GameState::SELECT_MUSIC_TYPE;
        game.multiplayer.isMultiplayer = true;
        clickAt(game, corner.x, corner.y);
        kirpich::systems::selectMusicType(game);
        EXPECT_EQ(game.flow.gameState, GameState::SELECT_MUSIC_TYPE) << corner.x;
    }
}
