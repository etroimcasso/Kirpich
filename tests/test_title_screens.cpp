// Title and copyright screens — behavioral tests against docs/contracts/title-screens.md.
//
// Device-free: the five state handlers are pure logic over the game-state aggregate. Every asserted value
// is traced to the tetris.asm lines named in the contract. Timer-law composition is exercised through the
// frame dispatcher (the same harness the menu screens use); the seam-firing and single-frame effects are
// asserted by calling the handlers directly.

#include <gtest/gtest.h>

#include <array>
#include <cstdint>
#include <initializer_list>
#include <vector>

#include <kirpich/action.h>
#include <kirpich/char_tile.h>
#include <kirpich/game_state.h>
#include <kirpich/piece.h>

#include "data/demo.h"      // kDemoPieceList
#include "data/music.h"     // MusicId
#include "data/sfx.h"       // SquareSfxId
#include "data/tilemaps.h"  // kTitleScreenTilemap
#include "retropp/input.h"
#include "state/demo_state.h"    // ActiveDemo
#include "state/engine_state.h"  // OamEntry
#include "systems/game_context.h"
#include "systems/game_state_dispatcher.h"
#include "systems/title_screens.h"

namespace {

using kirpich::ActiveDemo;
using kirpich::Action;
using kirpich::BoundedVec;
using kirpich::CharTile;
using kirpich::GameState;
using kirpich::MusicId;
using kirpich::OamEntry;
using kirpich::Piece;
using kirpich::systems::GameContext;
using kirpich::systems::GameStateDispatcher;

// Values pinned by the contract.
constexpr std::uint8_t kCopyrightTimer = 250;
constexpr std::uint8_t kTitleTimer = 125;
constexpr std::uint8_t kBorderTile = 0x8E;
constexpr std::uint8_t kCursorTile = 0x58;
constexpr std::uint8_t kCursorY = 0x80;
constexpr std::uint8_t kCursorX1P = 0x10;
constexpr std::uint8_t kCursorX2P = 0x60;
constexpr std::uint8_t kSpace = static_cast<std::uint8_t>(CharTile::SPACE);
constexpr std::uint8_t kAttractBetweenDemos = 4;
constexpr std::uint8_t kAttractColdEntry = 19;

retropp::ActionSet actionSet(std::initializer_list<Action> as) {
    retropp::ActionSet s;
    for (const Action a : as) {
        s.set(retropp::actionId(a), true);
    }
    return s;
}

// Present a pressed set to a handler; held mirrors it unless a test sets it separately.
void press(GameContext& game, std::initializer_list<Action> as) {
    game.joypad.pressed = actionSet(as);
    game.joypad.held = game.joypad.pressed;
}

// The expected tile at a board cell after the title init.
//
// The board paint alone: walls at columns 1 and 12 on every row, floor across columns 1-12 at row 18,
// empty everywhere else (tetris.asm:538-555). The title screen that follows (:556-557) goes to the
// displayed map, not here, so nothing covers the paint — the two destinations are separate and the
// board keeps what it was given.
std::uint8_t expectedBoardCell(std::size_t row, std::size_t col) {
    if (col == 1 || col == 12) return kBorderTile;
    if (row == 18 && col >= 1 && col <= 12) return kBorderTile;
    return kSpace;
}

}  // namespace

// ── Test 1: CopyrightFlowVectors ────────────────────────────────────────────────────────────────────
// GameState_24 / _25 / _35 (tetris.asm:479-522): the init timer, the hold + re-arm, the skip matrix, and
// the timer law composing through the frame dispatcher.
TEST(TitleScreens, CopyrightFlowVectors) {
    // $24 init: arms the display timer and enters the hold.
    {
        GameContext game;
        game.flow.gameState = GameState::INIT_COPYRIGHT;
        kirpich::systems::initCopyrightScreen(game);
        EXPECT_EQ(game.flow.timer1, kCopyrightTimer);
        EXPECT_EQ(game.flow.gameState, GameState::COPYRIGHT_SCREEN);
    }
    // $25 hold: holds while the timer counts, re-arms and advances when it reaches zero.
    {
        GameContext holding;
        holding.flow.timer1 = 5;
        holding.flow.gameState = GameState::COPYRIGHT_SCREEN;
        kirpich::systems::copyrightHold(holding);
        EXPECT_EQ(holding.flow.gameState, GameState::COPYRIGHT_SCREEN);  // still counting
        EXPECT_EQ(holding.flow.timer1, 5);                              // untouched

        GameContext expired;
        expired.flow.timer1 = 0;
        expired.flow.gameState = GameState::COPYRIGHT_SCREEN;
        kirpich::systems::copyrightHold(expired);
        EXPECT_EQ(expired.flow.timer1, kCopyrightTimer);  // re-armed
        EXPECT_EQ(expired.flow.gameState, GameState::COPYRIGHT_SCREEN_SKIPPABLE);
    }
    // $35 skip matrix: any single pressed action fires; held-but-not-pressed does not; timer expiry fires;
    // otherwise inert.
    {
        for (const Action a : {Action::Start, Action::Select, Action::Confirm, Action::Back,
                               Action::MenuUp, Action::MenuDown, Action::MenuLeft, Action::MenuRight}) {
            GameContext game;
            game.flow.timer1 = 50;  // timer not expired — only the press can fire
            game.flow.gameState = GameState::COPYRIGHT_SCREEN_SKIPPABLE;
            game.joypad.pressed = actionSet({a});
            kirpich::systems::copyrightSkippable(game);
            EXPECT_EQ(game.flow.gameState, GameState::INIT_TITLE_SCREEN) << "pressed " << int(a);
        }
        // Held but not newly pressed: no skip.
        GameContext heldOnly;
        heldOnly.flow.timer1 = 50;
        heldOnly.flow.gameState = GameState::COPYRIGHT_SCREEN_SKIPPABLE;
        heldOnly.joypad.held = actionSet({Action::Start});  // pressed stays empty
        kirpich::systems::copyrightSkippable(heldOnly);
        EXPECT_EQ(heldOnly.flow.gameState, GameState::COPYRIGHT_SCREEN_SKIPPABLE);
        // Timer expiry with no input: skip.
        GameContext expired;
        expired.flow.timer1 = 0;
        expired.flow.gameState = GameState::COPYRIGHT_SCREEN_SKIPPABLE;
        kirpich::systems::copyrightSkippable(expired);
        EXPECT_EQ(expired.flow.gameState, GameState::INIT_TITLE_SCREEN);
        // Neither: inert.
        GameContext inert;
        inert.flow.timer1 = 50;
        inert.flow.gameState = GameState::COPYRIGHT_SCREEN_SKIPPABLE;
        kirpich::systems::copyrightSkippable(inert);
        EXPECT_EQ(inert.flow.gameState, GameState::COPYRIGHT_SCREEN_SKIPPABLE);
    }
    // Through the dispatcher: the per-frame timer decrement drives $25's expiry, and a pressed input drives
    // $35's skip.
    {
        GameStateDispatcher dispatcher;
        kirpich::systems::installTitleScreenHandlers(dispatcher);
        const retropp::ActionSet none;

        GameContext game;
        game.flow.gameState = GameState::COPYRIGHT_SCREEN;
        game.flow.timer1 = 2;
        dispatcher.tick(game, none);  // 2 != 0 -> hold; timer 2 -> 1
        EXPECT_EQ(game.flow.gameState, GameState::COPYRIGHT_SCREEN);
        dispatcher.tick(game, none);  // 1 != 0 -> hold; timer 1 -> 0
        EXPECT_EQ(game.flow.gameState, GameState::COPYRIGHT_SCREEN);
        dispatcher.tick(game, none);  // 0 -> re-arm 250, advance; timer 250 -> 249
        EXPECT_EQ(game.flow.gameState, GameState::COPYRIGHT_SCREEN_SKIPPABLE);

        dispatcher.tick(game, actionSet({Action::Start}));  // pressed edge -> skip
        EXPECT_EQ(game.flow.gameState, GameState::INIT_TITLE_SCREEN);
    }
}

// ── Test 2: RingFillVectors ─────────────────────────────────────────────────────────────────────────
// GameState_24 (tetris.asm:485-493): the 48 real demo entries are copied into the piece ring; the rest of
// the ring is untouched (the original's over-copy is dropped).
// The buffer entries a title screen's lowest row of objects sits in - the copyright line, which is
// drawn below everything else on the panel. Found by its own row rather than by an entry number, so
// the case says where the copyright IS rather than where it is expected to be written.
std::vector<std::size_t> lowestRowEntries(const GameContext& game) {
    std::uint8_t lowest = 0;
    for (const OamEntry& e : game.engine.oam) {
        if (e == OamEntry{}) continue;
        lowest = std::max(lowest, e.y);
    }

    std::vector<std::size_t> entries;
    for (std::size_t i = 0; i < game.engine.oam.size(); ++i) {
        if (game.engine.oam[i] != OamEntry{} && game.engine.oam[i].y == lowest) {
            entries.push_back(i);
        }
    }
    return entries;
}

TEST(TitleScreens, TheCopyrightKeepsItsObjectsWhicheverBottomRowIsDrawn) {
    // An object the game writes into the buffer itself is named for the entry it sits in
    // (src/render/sprites.cpp), so an entry that changes hands between two frames is one the renderer
    // can match to the last object there and glide between the two positions. Turning the statistics
    // on adds a second item to the bottom row; the copyright underneath it must keep its own entries,
    // or every letter of it slides across the screen on the frame the row changes.
    GameContext oneItem;
    kirpich::systems::initTitleScreen(oneItem, [] { return false; });

    GameContext twoItems;
    kirpich::systems::initTitleScreen(twoItems, [] { return true; });

    const std::vector<std::size_t> before = lowestRowEntries(oneItem);
    const std::vector<std::size_t> after  = lowestRowEntries(twoItems);

    ASSERT_FALSE(before.empty()) << "the copyright line draws nothing";
    EXPECT_EQ(before, after) << "the copyright moved along the buffer when the bottom row grew";

    // And it is the same copyright in both: same tile at the same place, entry for entry.
    for (const std::size_t entry : before) {
        EXPECT_EQ(oneItem.engine.oam[entry], twoItems.engine.oam[entry])
            << "the object at entry " << entry << " is not the same one in both layouts";
    }
}

TEST(TitleScreens, TheBottomRowWritesOnlyItsOwnEntries) {
    // The two layouts differ only where the row itself is drawn. Everything the two buffers disagree
    // about has to sit in one contiguous run at the front, ahead of the copyright's entries.
    GameContext oneItem;
    kirpich::systems::initTitleScreen(oneItem, [] { return false; });

    GameContext twoItems;
    kirpich::systems::initTitleScreen(twoItems, [] { return true; });

    const std::vector<std::size_t> copyright = lowestRowEntries(oneItem);
    ASSERT_FALSE(copyright.empty());

    for (std::size_t i = 0; i < oneItem.engine.oam.size(); ++i) {
        if (oneItem.engine.oam[i] == twoItems.engine.oam[i]) continue;
        EXPECT_LT(i, copyright.front())
            << "entry " << i << " differs between the layouts but sits at or past the copyright";
    }
}

TEST(TitleScreens, RingFillVectors) {
    GameContext game;
    constexpr Piece kSentinel{0xEE};
    for (std::size_t i = kirpich::kDemoPieceCount; i < game.engine.pieceList.size(); ++i) {
        game.engine.pieceList[i] = kSentinel;
    }

    kirpich::systems::initCopyrightScreen(game);

    for (std::size_t i = 0; i < kirpich::kDemoPieceCount; ++i) {
        EXPECT_EQ(game.engine.pieceList[i], kirpich::kDemoPieceList[i]) << "ring " << i;
    }
    for (std::size_t i = kirpich::kDemoPieceCount; i < game.engine.pieceList.size(); ++i) {
        EXPECT_EQ(game.engine.pieceList[i], kSentinel) << "over-copy tail " << i;
    }
}

// ── Test 3: TitleInitVectors ────────────────────────────────────────────────────────────────────────
// GameState_06 (tetris.asm:524-580): the field clears, the board paint, the cursor, the music cue, the
// timer, the transition, and the attract-seed fork.
TEST(TitleScreens, TitleInitVectors) {
    auto seeded = []() {
        GameContext game;
        // Dirty every field the init clears, to prove the clear.
        game.demo.recording = 0xFF;
        game.flow.pieceLockStage = 3;
        game.flow.blinkCounter = 9;
        game.flow.topOutLockCount = 2;
        game.flow.lines = 1234;
        game.flow.wipeCounter = 7;
        game.highScores.newTopScore = true;
        game.engine.score = 5000;
        game.engine.stats.singles = 4;
        game.engine.lineClears = BoundedVec<std::uint8_t, 4>{5, 6};
        game.engine.oam[7] = OamEntry{.y = 0x22};  // dirty a slot to prove the object-buffer clear
        return game;
    };

    // A demo just ended (activeDemo non-zero): the attract seed is 4.
    {
        GameContext game = seeded();
        game.demo.activeDemo = ActiveDemo::TYPE_A;
        kirpich::systems::initTitleScreen(game);

        // Field clears.
        EXPECT_EQ(game.demo.recording, 0);
        EXPECT_EQ(game.flow.pieceLockStage, 0);
        EXPECT_EQ(game.flow.blinkCounter, 0);
        EXPECT_EQ(game.flow.topOutLockCount, 0);
        EXPECT_EQ(game.flow.lines, 0);
        EXPECT_EQ(game.flow.wipeCounter, 0);
        EXPECT_FALSE(game.highScores.newTopScore);
        EXPECT_EQ(game.engine.score, 0u);                 // clearScoreAndStats
        EXPECT_EQ(game.engine.stats.singles, 0);          // clearScoreAndStats
        EXPECT_EQ(game.engine.lineClears.size(), 0u);     // clearLineClearsList

        // Board paint: every cell empty except the walls and floor.
        for (std::size_t row = 0; row < kirpich::kBoardRows; ++row) {
            for (std::size_t col = 0; col < kirpich::kBoardCols; ++col) {
                EXPECT_EQ(game.field.board[row][col], expectedBoardCell(row, col))
                    << "cell " << row << "," << col;
            }
        }

        // Cursor object, music, timer, transition.
        EXPECT_EQ(game.engine.oam[0], (OamEntry{.y = kCursorY, .x = kCursorX1P, .tile = kCursorTile}));

        // The buffer is cleared and then refilled with the port's own third item: the word in
        // entries 1-8 and its underline in 9-16, both one object per cell across the same columns.
        // The word sits in the blank band the player options' underline leaves, which is why it is
        // drawn as objects at all - a background cell cannot start on pixel row 122.
        constexpr std::uint8_t kSettingsWordY = 123 + 16;
        constexpr std::uint8_t kSettingsLineY = 131 + 16;  // a blank row under the letters
        constexpr std::size_t  kSettingsCol   = 6;
        constexpr std::array<CharTile, 8> kSettingsWord{
            CharTile::LETTER_S, CharTile::LETTER_E, CharTile::LETTER_T, CharTile::LETTER_T,
            CharTile::LETTER_I, CharTile::LETTER_N, CharTile::LETTER_G, CharTile::LETTER_S};

        for (std::size_t i = 0; i < kSettingsWord.size(); ++i) {
            const auto x = static_cast<std::uint8_t>((kSettingsCol + i) * 8 + 8);
            EXPECT_EQ(game.engine.oam[1 + i],
                      (OamEntry{.y    = kSettingsWordY,
                                .x    = x,
                                .tile = static_cast<std::uint8_t>(kSettingsWord[i])}))
                << "settings letter " << i;
            EXPECT_EQ(game.engine.oam[9 + i],
                      (OamEntry{.y = kSettingsLineY, .x = x, .tile = 0x9A}))
                << "settings underline cell " << i;
        }

        // The copyright line follows, redrawn as objects one pixel above the cell it is stored in so
        // the panel keeps a margin beneath it. Its cell is emptied, and the tiles come from the
        // stored screen itself - the notice is the cartridge's own art wherever it is drawn.
        constexpr std::size_t  kCopyrightRow = 16;
        constexpr std::uint8_t kCopyrightY   = 135 + 16;
        for (std::size_t col = 0; col < kirpich::kTilemapScreenCols; ++col) {
            EXPECT_EQ(game.display.map[kCopyrightRow][col], kSpace) << "copyright cell " << col;
        }

        // The copyright starts after the bottom row's own reserved span, not after whatever that row
        // happened to draw — see kTitleCopyrightFirstObject.
        std::size_t entry = kirpich::systems::kTitleCopyrightFirstObject;
        for (std::size_t col = 0; col < kirpich::kTilemapScreenCols; ++col) {
            const std::uint8_t tile = kirpich::kTitleScreenTilemap[kCopyrightRow][col];
            if (tile == kSpace) continue;
            EXPECT_EQ(game.engine.oam[entry],
                      (OamEntry{.y    = kCopyrightY,
                                .x    = static_cast<std::uint8_t>(col * 8 + 8),
                                .tile = tile}))
                << "copyright object for column " << col;
            ++entry;
        }
        EXPECT_EQ(entry, kirpich::systems::kTitleCopyrightFirstObject + 11u)
            << "the copyright line is eleven drawn cells";

        // Nothing past it: the clear ran and only these refilled the buffer.
        for (; entry < game.engine.oam.size(); ++entry) {
            EXPECT_EQ(game.engine.oam[entry], OamEntry{}) << "entry " << entry;
        }
        EXPECT_EQ(game.audioCues.music, MusicId::TITLE);
        EXPECT_EQ(game.flow.timer1, kTitleTimer);
        EXPECT_EQ(game.flow.gameState, GameState::TITLE_SCREEN);
        EXPECT_EQ(game.flow.coarseCountdown, kAttractBetweenDemos);
    }
    // Cold entry (no demo has run): the attract seed is 19.
    {
        GameContext game = seeded();
        game.demo.activeDemo = ActiveDemo::NONE;
        kirpich::systems::initTitleScreen(game);
        EXPECT_EQ(game.flow.coarseCountdown, kAttractColdEntry);
    }
}

// The title screen opens with the cursor in the column the one/two-player flag names, from its first frame: a
// return from two-player shows it on 2P at once rather than on 1P for a frame.
TEST(TitleScreens, TheCursorOpensOnThePlayerCountItWasLeftOn) {
    GameContext twoPlayers;
    twoPlayers.multiplayer.isMultiplayer = true;
    kirpich::systems::initTitleScreen(twoPlayers);
    EXPECT_EQ(twoPlayers.engine.oam[0], (OamEntry{.y = kCursorY, .x = kCursorX2P, .tile = kCursorTile}));

    GameContext heart;
    heart.multiplayer.isMultiplayer = true;
    heart.flow.heartMode            = 1;
    kirpich::systems::initTitleScreen(heart);
    EXPECT_EQ(heart.engine.oam[0].x, static_cast<std::uint8_t>(kCursorX2P - 1)) << "the heart's own place by the 2";

    GameContext onePlayer;
    onePlayer.screens.titleSettingsSelected = true;
    kirpich::systems::initTitleScreen(onePlayer);
    EXPECT_EQ(onePlayer.engine.oam[0].x, kCursorX1P) << "back on the player-count row, on 1P";
    EXPECT_EQ(onePlayer.engine.oam[0].y, kCursorY);
}

// ── Test 4: TitleCursorVectors ──────────────────────────────────────────────────────────────────────
// GameState_07 cursor input (tetris.asm:657-731): Right moves 1P->2P only; Left moves 2P->1P only; the
// OAM X is placed accordingly; nothing else changes.
//
// The port takes Select for heart mode instead of the player count (see TitleHeartModeToggleVectors).
// The two cases below are what says that costs nothing: Left and Right reach both player counts on
// their own, which is exactly what the cartridge's own Select duplicated.
TEST(TitleScreens, TitleCursorVectors) {
    auto titleContext = [](bool multiplayer) {
        GameContext game;
        game.flow.gameState = GameState::TITLE_SCREEN;
        game.flow.timer1 = 5;  // non-zero: the attract countdown is skipped, isolating the input
        game.multiplayer.isMultiplayer = multiplayer;
        return game;
    };

    // Right: 1P -> 2P; a no-op for the player count when already 2P. The selector is a pure function
    // of the state and is derived every frame, so it sits at its correct column either way.
    {
        GameContext game = titleContext(false);
        press(game, {Action::MenuRight});
        kirpich::systems::titleScreen(game);
        EXPECT_TRUE(game.multiplayer.isMultiplayer);
        EXPECT_EQ(game.engine.oam[0].x, kCursorX2P);

        GameContext already = titleContext(true);
        already.engine.oam[0].x = 0xAB;  // a stale value the frame's derive corrects
        press(already, {Action::MenuRight});
        kirpich::systems::titleScreen(already);
        EXPECT_TRUE(already.multiplayer.isMultiplayer) << "the player count did not change";
        EXPECT_EQ(already.engine.oam[0].x, kCursorX2P) << "the cursor is re-derived to its column";
    }
    // Left: 2P -> 1P; a no-op for the player count when already 1P.
    {
        GameContext game = titleContext(true);
        press(game, {Action::MenuLeft});
        kirpich::systems::titleScreen(game);
        EXPECT_FALSE(game.multiplayer.isMultiplayer);
        EXPECT_EQ(game.engine.oam[0].x, kCursorX1P);

        GameContext already = titleContext(false);
        already.engine.oam[0].x = 0xAB;
        press(already, {Action::MenuLeft});
        kirpich::systems::titleScreen(already);
        EXPECT_FALSE(already.multiplayer.isMultiplayer) << "the player count did not change";
        EXPECT_EQ(already.engine.oam[0].x, kCursorX1P) << "the cursor is re-derived to its column";
    }
    // A cursor move does not transition state.
    {
        GameContext game = titleContext(false);
        press(game, {Action::MenuRight});
        kirpich::systems::titleScreen(game);
        EXPECT_EQ(game.flow.gameState, GameState::TITLE_SCREEN);
    }
}

// ── TwoPlayerStartAsksForAUsername ──────────────────────────────────────────────────────────────────
// With nobody linked, two-player Start opens the connection menu for a player with a username and the notice
// that one is required for a player without.
TEST(TitleScreens, TwoPlayerStartAsksForAUsername) {
    for (const bool named : {false, true}) {
        for (const Action start : {Action::Start, Action::Confirm}) {
            GameContext game;
            game.flow.gameState            = GameState::TITLE_SCREEN;
            game.flow.timer1               = 5;
            game.multiplayer.isMultiplayer = true;
            press(game, {start});
            kirpich::systems::titleScreen(game, {}, {}, [named] { return named; });
            EXPECT_EQ(game.flow.gameState,
                      named ? GameState::CONNECT_MENU : GameState::USERNAME_REQUIRED);
            EXPECT_EQ(game.audioCues.square, kirpich::SquareSfxId::CHANGE_SCREEN);
            EXPECT_TRUE(game.multiplayer.isMultiplayer);
            EXPECT_EQ(game.multiplayer.role, GameContext{}.multiplayer.role) << "nothing is clocked";
        }
    }
}

// One-player Start, and two-player Start with another copy linked, never ask.
TEST(TitleScreens, OnlyTheWayToTheConnectionMenuAsksForAUsername) {
    const auto neverAsked = [] {
        ADD_FAILURE() << "the username was asked for";
        return false;
    };
    GameContext alone;
    alone.flow.gameState = GameState::TITLE_SCREEN;
    alone.flow.timer1    = 5;
    press(alone, {Action::Start});
    kirpich::systems::titleScreen(alone, {}, {}, neverAsked);
    EXPECT_EQ(alone.flow.gameState, GameState::INIT_TYPE_SELECTION);

    GameContext linked;
    linked.flow.gameState            = GameState::TITLE_SCREEN;
    linked.flow.timer1               = 5;
    linked.multiplayer.isMultiplayer = true;
    linked.link.linked               = true;
    press(linked, {Action::Start});
    kirpich::systems::titleScreen(linked, {}, {}, neverAsked);
    EXPECT_EQ(linked.flow.gameState, GameState::TITLE_SCREEN) << "the handshake is clocked instead";
}

// ── The mouse ───────────────────────────────────────────────────────────────────────────────────────
// The cursor follows the mouse onto an item, and a click there is Start on it.
namespace {

GameContext titleWithMouse(retropp::Vec2i at, bool clicked) {
    GameContext game;
    game.flow.gameState = GameState::TITLE_SCREEN;
    game.flow.timer1    = 5;
    game.joypad.pointer = {.cursor = at, .onScreen = true, .moved = true, .clicked = clicked};
    return game;
}

}  // namespace

TEST(TitleScreens, TheMouseFindsTheItemItIsOver) {
    using kirpich::systems::TitleItem;
    using kirpich::systems::titleItemAt;
    for (const bool two : {false, true}) {
        EXPECT_EQ(titleItemAt(0, 112, two), TitleItem::ONE_PLAYER);
        EXPECT_EQ(titleItemAt(79, 121, two), TitleItem::ONE_PLAYER);
        EXPECT_EQ(titleItemAt(80, 112, two), TitleItem::TWO_PLAYER);
        EXPECT_EQ(titleItemAt(0, 122, two), TitleItem::SETTINGS);
        EXPECT_EQ(titleItemAt(159, 133, two), two ? TitleItem::STATS : TitleItem::SETTINGS);
        for (const retropp::Vec2i off : {retropp::Vec2i{40, 111}, {40, 134}, {-1, 115}, {160, 115}}) {
            EXPECT_FALSE(titleItemAt(off.x, off.y, two).has_value()) << off.x << "," << off.y;
        }
    }
}

TEST(TitleScreens, TheCursorFollowsTheMouse) {
    const auto stats = [] { return true; };
    GameContext game = titleWithMouse({120, 116}, false);
    kirpich::systems::titleScreen(game, {}, stats);
    EXPECT_TRUE(game.multiplayer.isMultiplayer);
    EXPECT_EQ(game.engine.oam[0].x, kCursorX2P) << "the selector is there the same frame";
    EXPECT_EQ(game.flow.gameState, GameState::TITLE_SCREEN);
    EXPECT_EQ(game.audioCues.square, kirpich::SquareSfxId::NONE);

    game.joypad.pointer.cursor = {30, 126};
    kirpich::systems::titleScreen(game, {}, stats);
    EXPECT_TRUE(game.screens.titleSettingsSelected);
    EXPECT_FALSE(game.screens.titleStatsColumn);
    EXPECT_TRUE(game.multiplayer.isMultiplayer) << "the player count is left where it was";
    game.joypad.pointer.cursor = {120, 126};
    kirpich::systems::titleScreen(game, {}, stats);
    EXPECT_TRUE(game.screens.titleStatsColumn);

    game.joypad.pointer.cursor = {30, 50};
    kirpich::systems::titleScreen(game, {}, stats);
    EXPECT_TRUE(game.screens.titleStatsColumn) << "over the picture nothing moves";
    game.joypad.pointer = {.cursor = {30, 116}, .onScreen = true};
    kirpich::systems::titleScreen(game, {}, stats);
    EXPECT_TRUE(game.screens.titleSettingsSelected) << "a mouse lying still leaves the cursor to the pad";
    press(game, {Action::MenuUp});
    kirpich::systems::titleScreen(game, {}, stats);
    EXPECT_FALSE(game.screens.titleSettingsSelected);
}

TEST(TitleScreens, AClickStartsTheItemUnderIt) {
    const auto yes = [] { return true; };
    const auto no  = [] { return false; };
    GameContext one = titleWithMouse({30, 116}, true);
    one.multiplayer.isMultiplayer = true;  // the cursor was on the other item
    kirpich::systems::titleScreen(one, {}, yes, yes);
    EXPECT_EQ(one.flow.gameState, GameState::INIT_TYPE_SELECTION);

    GameContext two = titleWithMouse({120, 116}, true);
    kirpich::systems::titleScreen(two, {}, yes, yes);
    EXPECT_EQ(two.flow.gameState, GameState::CONNECT_MENU);
    GameContext unnamed = titleWithMouse({120, 116}, true);
    kirpich::systems::titleScreen(unnamed, {}, yes, no);
    EXPECT_EQ(unnamed.flow.gameState, GameState::USERNAME_REQUIRED);

    // The bottom row opens what a Start pressed there opens.
    for (const bool statsShown : {false, true}) {
        for (const int x : {30, 120}) {
            const auto  shown   = [statsShown] { return statsShown; };
            GameContext clicked = titleWithMouse({x, 126}, true);
            kirpich::systems::titleScreen(clicked, {}, shown);
            GameContext pressed;
            pressed.flow.gameState                = GameState::TITLE_SCREEN;
            pressed.flow.timer1                   = 5;
            pressed.screens.titleSettingsSelected = true;
            pressed.screens.titleStatsColumn      = statsShown && x == 120;
            press(pressed, {Action::Start});
            kirpich::systems::titleScreen(pressed, {}, shown);
            EXPECT_EQ(clicked.flow.gameState, pressed.flow.gameState) << x;
            EXPECT_NE(clicked.flow.gameState, GameState::TITLE_SCREEN) << x;
        }
    }

    GameContext held = titleWithMouse({30, 116}, true);
    held.joypad.held = actionSet({Action::SoftDrop, Action::MenuDown});
    kirpich::systems::titleScreen(held, {}, yes, yes);
    EXPECT_EQ(held.flow.gameState, GameState::INIT_TYPE_SELECTION);
    EXPECT_EQ(held.flow.heartMode, 0) << "a click with Down held is not the cartridge's held-Down Start";

    GameContext nowhere = titleWithMouse({30, 50}, true);
    kirpich::systems::titleScreen(nowhere, {}, yes, yes);
    EXPECT_EQ(nowhere.flow.gameState, GameState::TITLE_SCREEN);
    GameContext right          = titleWithMouse({30, 116}, false);
    right.joypad.pointer.rightClicked = true;
    kirpich::systems::titleScreen(right, {}, yes, yes);
    EXPECT_EQ(right.flow.gameState, GameState::TITLE_SCREEN) << "there is no screen to go back to";
}

// ── Test 6: TitleHeartModeToggleVectors ─────────────────────────────────────────────────────────────
// Select turns heart mode on and off. It is the port's own way in: Down is bound to the cursor as well
// as to soft drop, so the cartridge's held-Down latch at Start (tetris.asm:698-706) can no longer be
// reached from the title screen.
TEST(TitleScreens, TitleHeartModeToggleVectors) {
    auto titleContext = []() {
        GameContext game;
        game.flow.gameState = GameState::TITLE_SCREEN;
        game.flow.timer1 = 5;  // non-zero: the attract countdown is skipped, isolating the input
        return game;
    };

    // On, then off again, and nothing else in the flow state moves either way. The whole struct is
    // compared rather than the one field, so a toggle that also cleared a level or a timer would show.
    {
        GameContext            game   = titleContext();
        const kirpich::GameFlowState before = game.flow;

        press(game, {Action::Select});
        kirpich::systems::titleScreen(game);
        EXPECT_NE(game.flow.heartMode, 0);
        {
            kirpich::GameFlowState rest = game.flow;
            rest.heartMode = before.heartMode;
            EXPECT_EQ(rest, before);
        }

        press(game, {Action::Select});
        kirpich::systems::titleScreen(game);
        EXPECT_EQ(game.flow.heartMode, 0);
        EXPECT_EQ(game.flow, before);
    }
    // A value latched by the held-Down path clears to exactly zero rather than being flipped bitwise.
    {
        GameContext game = titleContext();
        game.flow.heartMode = 0x08;  // a raw held-joypad byte, as the cartridge would have left it
        press(game, {Action::Select});
        kirpich::systems::titleScreen(game);
        EXPECT_EQ(game.flow.heartMode, 0);
    }
    // Both directions cue the menu-move sound, which is the only feedback the press has where it
    // happens — the heart itself is a screen later.
    {
        GameContext game = titleContext();
        press(game, {Action::Select});
        kirpich::systems::titleScreen(game);
        EXPECT_EQ(game.audioCues.square, kirpich::SquareSfxId::TINK);

        game.audioCues.square = kirpich::SquareSfxId::NONE;
        press(game, {Action::Select});
        kirpich::systems::titleScreen(game);
        EXPECT_EQ(game.flow.heartMode, 0);
        EXPECT_EQ(game.audioCues.square, kirpich::SquareSfxId::TINK);
    }
    // Select means heart mode wherever the cursor is standing: from the bottom row it toggles too, and
    // leaves the cursor and the row's own column where the player left them.
    {
        GameContext game = titleContext();
        game.screens.titleSettingsSelected = true;
        game.screens.titleStatsColumn      = true;
        press(game, {Action::Select});
        kirpich::systems::titleScreen(game);
        EXPECT_NE(game.flow.heartMode, 0);
        EXPECT_TRUE(game.screens.titleSettingsSelected);
        EXPECT_TRUE(game.screens.titleStatsColumn);
        EXPECT_EQ(game.flow.gameState, GameState::TITLE_SCREEN);  // it does not open the screen below
    }
    // Neither does it move the player count, which is the button's cartridge meaning.
    {
        GameContext game = titleContext();
        game.multiplayer.isMultiplayer = false;
        press(game, {Action::Select});
        kirpich::systems::titleScreen(game);
        EXPECT_FALSE(game.multiplayer.isMultiplayer);
    }
    // Through the dispatcher, from held levels: the press edge fires once and the mode stays on while
    // the button is held, so a held Select does not flicker the setting every frame.
    {
        GameStateDispatcher dispatcher;
        kirpich::systems::installTitleScreenHandlers(dispatcher);
        GameContext game;
        game.flow.gameState = GameState::TITLE_SCREEN;
        game.flow.timer1 = 5;

        dispatcher.tick(game, actionSet({Action::Select}));
        EXPECT_NE(game.flow.heartMode, 0);
        dispatcher.tick(game, actionSet({Action::Select}));  // still held: no new edge
        EXPECT_NE(game.flow.heartMode, 0);
        dispatcher.tick(game, retropp::ActionSet{});         // released
        dispatcher.tick(game, actionSet({Action::Select}));  // pressed again
        EXPECT_EQ(game.flow.heartMode, 0);
    }
}

// ── Test 7: TitleHeartCursorVectors ─────────────────────────────────────────────────────────────────
// The selector cursor (OAM object 0) IS the heart while heart mode is on. With the mode off the cursor is
// exactly the tile the cartridge shipped ($58); the heart is a pure addition that appears only under the
// port's own heart mode. The init seeds it (the mode is sticky across the session, so a re-entered title
// shows the heart if the mode is already on), and Select flips it live as it toggles the mode.
TEST(TitleScreens, TitleHeartCursorVectors) {
    constexpr std::uint8_t kHeartTile = static_cast<std::uint8_t>(CharTile::HEART);

    // Init with heart mode off: the cursor is the cartridge's own selector, unchanged.
    {
        GameContext game;
        game.flow.heartMode = 0;
        kirpich::systems::initTitleScreen(game);
        EXPECT_EQ(game.engine.oam[0].tile, kCursorTile);
    }
    // Init with heart mode already on: the cursor is seeded as the heart.
    {
        GameContext game;
        game.flow.heartMode = 1;
        kirpich::systems::initTitleScreen(game);
        EXPECT_EQ(game.engine.oam[0].tile, kHeartTile);
    }
    // Select flips the cursor's tile live: off -> on paints the heart, on -> off restores the selector.
    {
        GameContext game;
        game.flow.gameState = GameState::TITLE_SCREEN;
        game.flow.timer1 = 5;                     // non-zero: skip the attract countdown
        game.engine.oam[0].tile = kCursorTile;    // the selector, as the init leaves it with heart mode off

        press(game, {Action::Select});
        kirpich::systems::titleScreen(game);
        EXPECT_NE(game.flow.heartMode, 0);
        EXPECT_EQ(game.engine.oam[0].tile, kHeartTile);

        press(game, {Action::Select});
        kirpich::systems::titleScreen(game);
        EXPECT_EQ(game.flow.heartMode, 0);
        EXPECT_EQ(game.engine.oam[0].tile, kCursorTile);
    }
    // Optical kerning: the heart glyph stands flush against the "2" but has a gap before the "1", so
    // the 2P heart cursor is nudged one pixel left. The 1P cursor and the plain selector are unmoved.
    {
        GameContext game;
        game.flow.gameState            = GameState::TITLE_SCREEN;
        game.flow.timer1               = 5;  // skip the attract countdown
        game.flow.heartMode            = 1;
        game.multiplayer.isMultiplayer = false;

        press(game, {Action::MenuRight});  // 1P -> 2P
        kirpich::systems::titleScreen(game);
        ASSERT_TRUE(game.multiplayer.isMultiplayer);
        EXPECT_EQ(game.engine.oam[0].x, static_cast<std::uint8_t>(kCursorX2P - 1))
            << "the heart is nudged a pixel left of the 2";

        press(game, {Action::MenuLeft});  // back to 1P: no nudge
        kirpich::systems::titleScreen(game);
        ASSERT_FALSE(game.multiplayer.isMultiplayer);
        EXPECT_EQ(game.engine.oam[0].x, kCursorX1P);

        game.flow.heartMode = 0;           // the plain selector is not nudged
        press(game, {Action::MenuRight});
        kirpich::systems::titleScreen(game);
        ASSERT_TRUE(game.multiplayer.isMultiplayer);
        EXPECT_EQ(game.engine.oam[0].x, kCursorX2P);
    }
}

// ── Test 5: TitleStartAndAttractVectors ─────────────────────────────────────────────────────────────
// GameState_07 Start + attract countdown (tetris.asm:632-706): the 1P Start transition and its zeroing,
// the heart-mode held-fork, the deferred 2P Start, and the countdown / demo-launch seam.
TEST(TitleScreens, TitleStartAndAttractVectors) {
    auto startContext = []() {
        GameContext game;
        game.flow.gameState = GameState::TITLE_SCREEN;
        game.flow.timer1 = 5;  // non-zero: skip the countdown, reach the input
        game.multiplayer.isMultiplayer = false;
        // Dirty the fields the entry zeroing clears.
        game.flow.typeALevel = 7;
        game.flow.typeBLevel = 8;
        game.flow.typeBStartHeight = 3;
        game.demo.activeDemo = ActiveDemo::TYPE_A;
        return game;
    };

    // 1P Start (Down not held): enter the config screen with the entry zeroing; heart mode stays off.
    {
        GameContext game = startContext();
        press(game, {Action::Start});
        kirpich::systems::titleScreen(game);
        EXPECT_EQ(game.flow.gameState, GameState::INIT_TYPE_SELECTION);
        EXPECT_EQ(game.flow.timer1, 0);
        EXPECT_EQ(game.flow.typeALevel, 0);
        EXPECT_EQ(game.flow.typeBLevel, 0);
        EXPECT_EQ(game.flow.typeBStartHeight, 0);
        EXPECT_EQ(game.demo.activeDemo, ActiveDemo::NONE);
        EXPECT_EQ(game.flow.heartMode, 0);
    }
    // 1P Start with Down held: heart mode latches non-zero.
    {
        GameContext game = startContext();
        game.joypad.pressed = actionSet({Action::Start});
        game.joypad.held = actionSet({Action::Start, Action::SoftDrop});  // Down held
        kirpich::systems::titleScreen(game);
        EXPECT_EQ(game.flow.gameState, GameState::INIT_TYPE_SELECTION);
        EXPECT_NE(game.flow.heartMode, 0);
    }
    // 2P Start with nobody linked: the connection menu opens, the cursor on `direct`, with the
    // screen-change cue, and no handshake is clocked.
    {
        GameContext game = startContext();
        game.multiplayer.isMultiplayer = true;
        press(game, {Action::Start});
        kirpich::systems::titleScreen(game);
        EXPECT_EQ(game.flow.gameState, GameState::CONNECT_MENU);
        EXPECT_EQ(game.connect.menuRow, kirpich::ConnectMenuRow::DIRECT);
        EXPECT_EQ(game.audioCues.square, kirpich::SquareSfxId::CHANGE_SCREEN);
        EXPECT_TRUE(game.link.outgoing.empty());
        EXPECT_EQ(game.multiplayer.transferCompleted, 0);
    }
    // 2P Start with another copy linked - the two are back at their titles: the MASTER code is
    // clocked to it and the wait for the answer starts, on the title screen.
    {
        GameContext game = startContext();
        game.multiplayer.isMultiplayer = true;
        game.link.linked               = true;
        press(game, {Action::Start});
        kirpich::systems::titleScreen(game);
        EXPECT_EQ(game.flow.gameState, GameState::TITLE_SCREEN);
        ASSERT_EQ(game.link.outgoing.size(), 1u);
        EXPECT_EQ(game.link.outgoing[0].kind, kirpich::LinkByteKind::CLOCK);
        EXPECT_EQ(game.link.outgoing[0].byte, static_cast<std::uint8_t>(kirpich::SerialRole::MASTER));
        EXPECT_GT(game.link.handshakeWait, 0);
    }
    // Attract countdown: fires the demo seam exactly when it reaches zero, re-arms otherwise.
    {
        int demos = 0;
        auto hook = [&](GameContext&) { ++demos; };

        GameContext atZero;
        atZero.flow.gameState = GameState::TITLE_SCREEN;
        atZero.flow.timer1 = 0;
        atZero.flow.coarseCountdown = 1;
        kirpich::systems::titleScreen(atZero, hook);  // 1 -> 0 -> launch
        EXPECT_EQ(demos, 1);
        EXPECT_EQ(atZero.flow.gameState, GameState::TITLE_SCREEN);  // the launch does not transition state

        GameContext notYet;
        notYet.flow.gameState = GameState::TITLE_SCREEN;
        notYet.flow.timer1 = 0;
        notYet.flow.coarseCountdown = 3;
        kirpich::systems::titleScreen(notYet, hook);  // 3 -> 2, re-arm timer
        EXPECT_EQ(demos, 1);  // unchanged
        EXPECT_EQ(notYet.flow.coarseCountdown, 2);
        EXPECT_EQ(notYet.flow.timer1, kTitleTimer);

        // Default (no hook installed): a build without the demo system idles at the title.
        GameContext idle;
        idle.flow.gameState = GameState::TITLE_SCREEN;
        idle.flow.timer1 = 0;
        idle.flow.coarseCountdown = 1;
        kirpich::systems::titleScreen(idle);
        EXPECT_EQ(idle.flow.gameState, GameState::TITLE_SCREEN);
    }
    // Through the dispatcher: the timer reload composes with the per-frame decrement.
    {
        GameStateDispatcher dispatcher;
        kirpich::systems::installTitleScreenHandlers(dispatcher);
        GameContext game;
        game.flow.gameState = GameState::TITLE_SCREEN;
        game.flow.timer1 = 0;
        game.flow.coarseCountdown = 5;
        dispatcher.tick(game, retropp::ActionSet{});  // 0 -> countdown 5->4, timer 125 -> 124
        EXPECT_EQ(game.flow.coarseCountdown, 4);
        EXPECT_EQ(game.flow.timer1, kTitleTimer - 1);
    }
}
