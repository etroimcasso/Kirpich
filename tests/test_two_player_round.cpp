// The two-player round, GameState_1A and its helpers, against docs/contracts/serial-multiplayer-state.md
// and the tetris.asm lines named there: the stack measure and the danger music, the status byte
// decoded, the gauge, the attack from compose to apply, the pause, and the round's two ends.
//
// Device-free: each test builds the GameContext a frame would see and calls the handler or the helper.

#include <gtest/gtest.h>

#include <array>
#include <cstdint>
#include <deque>
#include <optional>

#include <kirpich/action.h>
#include <kirpich/char_tile.h>
#include <kirpich/game_state.h>
#include <kirpich/game_type.h>
#include <kirpich/music_type.h>
#include <kirpich/serial_code.h>
#include <kirpich/serial_role.h>

#include "data/misc.h"  // kPauseText
#include "data/music.h"
#include "data/scene_sprites.h"
#include "data/sfx.h"
#include "data/tilemaps.h"
#include "state/display_state.h"
#include "state/playing_field_state.h"
#include "systems/game_context.h"
#include "systems/game_state_dispatcher.h"
#include "systems/gameplay.h"
#include "systems/menu_screens.h"
#include "systems/screen.h"
#include "systems/stats.h"
#include "systems/two_player_round.h"
#include "two_player_test_support.h"

namespace {

using kirpich::Action;
using kirpich::GameState;
using kirpich::MusicId;
using kirpich::RoundOutcome;
using kirpich::SerialRole;
using kirpich::systems::GameContext;
namespace sys = kirpich::systems;
using namespace two_player_test;

constexpr auto kSpace = static_cast<std::uint8_t>(kirpich::CharTile::SPACE);
constexpr std::uint8_t kBlock = 0x80;
constexpr std::size_t kRows  = kirpich::kPlayingFieldRows;
constexpr std::size_t kCols  = kirpich::kPlayingFieldCols;
constexpr auto kLinesDone = static_cast<std::uint8_t>(RoundOutcome::WE_LOST);  // $77 on the wire
constexpr auto kToppedOut = static_cast<std::uint8_t>(RoundOutcome::WE_WON);   // $AA on the wire

// A side in the middle of a round: an empty field, the piece slots from their templates, the gauge
// built, the round being recorded.
GameContext inRound(SerialRole role) {
    GameContext game;
    game.multiplayer.role          = role;
    game.multiplayer.isMultiplayer = true;
    game.flow.gameType             = kirpich::GameType::TYPE_B;
    game.flow.gameState            = GameState::TWO_PLAYER_GAME;
    game.flow.musicType            = kirpich::MusicType::MUSIC_B;
    sys::fillPlayingFieldAndWipe(game, kSpace);
    game.flow.wipeCounter = 0;
    sys::loadSpriteTemplate(game.spriteRenderer.slots[kirpich::kActivePieceSlot],
                            kirpich::activePieceSprite());
    sys::loadSpriteTemplate(game.spriteRenderer.slots[kirpich::kPreviewPieceSlot],
                            kirpich::previewPieceSprite());
    return game;
}

// A field whose highest block is on `row`, 0 at the top.
void blockOnRow(GameContext& game, std::size_t row) { game.field.fieldCell(row, 4) = kBlock; }

// A completed transfer that brought `byte`.
void received(GameContext& game, std::uint8_t byte) {
    game.multiplayer.transferCompleted = 1;
    game.multiplayer.rx                = byte;
}

std::uint8_t gaugeY(const GameContext& game, std::size_t i) {
    return game.engine.oam[sys::kGaugeFirstObject + i].y;
}

// Every gauge object's y: the first `raised` from the bottom, the rest parked.
void expectGauge(const GameContext& game, std::size_t raised) {
    for (std::size_t i = 0; i < sys::kGaugeObjects; ++i) {
        const std::uint8_t want = i < raised ? static_cast<std::uint8_t>(0x98 - 8 * i) : 0xF0;
        EXPECT_EQ(gaugeY(game, i), want) << "gauge object " << i << " with " << raised << " raised";
    }
}

void markGauge(GameContext& game, std::uint8_t y) {
    for (std::size_t i = 0; i < sys::kGaugeObjects; ++i) {
        game.engine.oam[sys::kGaugeFirstObject + i].y = y;
    }
}

}  // namespace

// Call_B9B (tetris.asm:1727-1749): 18 less the first row from the top with anything in it.
TEST(TwoPlayerRound, TheStackIsMeasuredFromTheTop) {
    GameContext game = inRound(SerialRole::MASTER);
    sys::measureStackHeight(game, {});
    EXPECT_EQ(game.multiplayer.outgoingStatus, 0);

    for (const auto& [row, height] : std::array<std::pair<std::size_t, std::uint8_t>, 4>{
             {{17, 1}, {6, 12}, {1, 17}, {0, 18}}}) {
        GameContext g = inRound(SerialRole::MASTER);
        blockOnRow(g, 17);
        blockOnRow(g, row);
        sys::measureStackHeight(g, {});
        EXPECT_EQ(g.multiplayer.outgoingStatus, height) << "highest block on row " << row;
    }
}

// Call_B9B (tetris.asm:1750-1766): the danger music at twelve rows, unless it already plays or the
// game-over buzzer is due; below twelve, danger music gives way to the chosen music.
TEST(TwoPlayerRound, TheDangerMusicFollowsTheStack) {
    const auto playing = [](std::optional<MusicId> id) { return [id] { return id; }; };

    GameContext high = inRound(SerialRole::SLAVE);
    blockOnRow(high, 6);
    sys::measureStackHeight(high, playing(MusicId::TYPE_B));
    EXPECT_EQ(high.audioCues.music, MusicId::DANGER);

    GameContext unset = inRound(SerialRole::SLAVE);
    blockOnRow(unset, 6);
    sys::measureStackHeight(unset, {});
    EXPECT_EQ(unset.audioCues.music, MusicId::DANGER) << "an unset query answers no song";

    GameContext already = inRound(SerialRole::SLAVE);
    blockOnRow(already, 6);
    sys::measureStackHeight(already, playing(MusicId::DANGER));
    EXPECT_EQ(already.audioCues.music, MusicId::NONE);

    GameContext buzzer = inRound(SerialRole::SLAVE);
    blockOnRow(buzzer, 6);
    buzzer.audioCues.wave = kirpich::WaveSfxId::GAME_OVER;
    sys::measureStackHeight(buzzer, playing(std::nullopt));
    EXPECT_EQ(buzzer.audioCues.music, MusicId::NONE);

    GameContext low = inRound(SerialRole::SLAVE);
    blockOnRow(low, 7);
    sys::measureStackHeight(low, playing(MusicId::DANGER));
    GameContext chosen = inRound(SerialRole::SLAVE);
    sys::switchMusic(chosen);
    EXPECT_EQ(low.audioCues.music, chosen.audioCues.music);
    EXPECT_NE(low.audioCues.music, MusicId::NONE);

    GameContext calm = inRound(SerialRole::SLAVE);
    blockOnRow(calm, 7);
    sys::measureStackHeight(calm, playing(MusicId::TYPE_B));
    EXPECT_EQ(calm.audioCues.music, MusicId::NONE);
}

// Call_BF0 (tetris.asm:1798-1824): a height moves the gauge; 0 empties it; 19 and up leave it.
TEST(TwoPlayerRound, TheGaugeShowsTheOtherSidesHeight) {
    for (const std::uint8_t height : {1, 7, 18}) {
        GameContext game = inRound(SerialRole::SLAVE);
        markGauge(game, 0x11);
        received(game, height);
        sys::readRoundStatus(game, 0);
        expectGauge(game, height);
    }

    GameContext empty = inRound(SerialRole::SLAVE);
    markGauge(empty, 0x11);
    received(empty, 0);
    sys::readRoundStatus(empty, 0);
    expectGauge(empty, 0);

    for (const std::uint8_t beyond : {19, 0x7F}) {
        GameContext game = inRound(SerialRole::SLAVE);
        markGauge(game, 0x11);
        received(game, beyond);
        sys::readRoundStatus(game, 0);
        for (std::size_t i = 0; i < sys::kGaugeObjects; ++i) EXPECT_EQ(gaugeY(game, i), 0x11);
    }
}

// Nothing is read without a completed transfer.
TEST(TwoPlayerRound, NothingIsReadWithoutATransfer) {
    GameContext game = inRound(SerialRole::MASTER);
    game.multiplayer.rx = kToppedOut;
    const GameContext before = game;
    sys::readRoundStatus(game, 0);
    EXPECT_EQ(game, before);
}

// .label_C64 (tetris.asm:1864-1876): the other side topped out.
TEST(TwoPlayerRound, TheOtherSidesTopOutWinsTheRound) {
    GameContext game = inRound(SerialRole::SLAVE);
    game.stats.round.active    = true;
    game.stats.round.twoPlayer = true;
    game.multiplayer.outgoingStatus = 9;
    received(game, kToppedOut);
    sys::readRoundStatus(game, 0);

    EXPECT_EQ(game.multiplayer.roundOutcome, RoundOutcome::WE_WON);
    EXPECT_EQ(game.flow.gameState, GameState::TWO_PLAYER_END_JINGLE);
    EXPECT_EQ(game.flow.timer2, 5);
    EXPECT_FALSE(game.multiplayer.winDoesNotCount);
    expectGauge(game, 18);
    EXPECT_FALSE(game.stats.round.active) << "the round's recording is closed";
    EXPECT_EQ(game.multiplayer.rx, kirpich::kSerialConsumed);
    EXPECT_EQ(game.multiplayer.tx, 9);
    EXPECT_EQ(game.multiplayer.transferCompleted, 0);
}

// .label_C64 / .label_C7C: having topped out too, the round is drawn.
TEST(TwoPlayerRound, BothToppingOutIsADraw) {
    GameContext game = inRound(SerialRole::SLAVE);
    game.flow.gameState            = GameState::INIT_GAME_OVER;
    game.multiplayer.roundOutcome  = RoundOutcome::WE_LOST;
    received(game, kToppedOut);
    sys::readRoundStatus(game, 0);
    EXPECT_TRUE(game.multiplayer.winDoesNotCount);
    EXPECT_EQ(game.multiplayer.roundOutcome, RoundOutcome::WE_LOST);
    EXPECT_EQ(game.flow.gameState, GameState::INIT_GAME_OVER);
}

// .label_C50 (tetris.asm:1850-1858): the other side finished its lines.
TEST(TwoPlayerRound, TheOtherSidesLinesLoseTheRound) {
    GameContext game = inRound(SerialRole::MASTER);
    received(game, kLinesDone);
    sys::readRoundStatus(game, 0);
    EXPECT_EQ(game.multiplayer.roundOutcome, RoundOutcome::WE_LOST);
    EXPECT_EQ(game.flow.gameState, GameState::INIT_GAME_OVER);
    EXPECT_FALSE(game.multiplayer.winDoesNotCount);
    EXPECT_EQ(game.multiplayer.sendPending, 1);

    GameContext both = inRound(SerialRole::MASTER);
    both.flow.gameState           = GameState::TWO_PLAYER_END_JINGLE;
    both.multiplayer.roundOutcome = RoundOutcome::WE_WON;
    received(both, kLinesDone);
    sys::readRoundStatus(both, 0);
    EXPECT_TRUE(both.multiplayer.winDoesNotCount) << "both finished their lines";
    EXPECT_EQ(both.multiplayer.roundOutcome, RoundOutcome::WE_WON);
    EXPECT_EQ(both.flow.gameState, GameState::TWO_PLAYER_END_JINGLE);
}

// What the other copy says about its pause takes effect on the next beat, on either copy: the music
// pauses, the round's time is banked and PAUSE is printed, and the exchange is left where it stands.
TEST(TwoPlayerRound, TheOtherCopysPauseStopsThisOne) {
    for (const SerialRole role : {SerialRole::MASTER, SerialRole::SLAVE}) {
        GameContext game = inRound(role);
        sys::loadScreenTilemap(game.display.map, kirpich::kMultiplayerGameplayTilemap);
        received(game, kirpich::kAttackFlag | 2);
        game.multiplayer.tx = 0x0C;
        const auto exchange = game.multiplayer;

        sys::onPauseArrived(game, true);
        EXPECT_FALSE(game.flow.paused) << "nothing happens until the beat";
        sys::twoPlayerPauseBeat(game);
        EXPECT_TRUE(game.flow.paused);
        EXPECT_FALSE(game.link.pausedHere);
        EXPECT_EQ(game.audioCues.pause, sys::AudioPauseCommand::PAUSE);
        for (std::size_t i = 0; i < kirpich::kPauseText.size(); ++i) {
            EXPECT_EQ(game.display.map[7][14 + i], static_cast<std::uint8_t>(kirpich::kPauseText[i]));
        }
        sys::twoPlayerGame(game, wiring());
        EXPECT_EQ(game.multiplayer, exchange) << "a paused frame reads and sends nothing";

        sys::onPauseArrived(game, false);
        sys::twoPlayerPauseBeat(game);
        EXPECT_FALSE(game.flow.paused);
        EXPECT_EQ(game.audioCues.pause, sys::AudioPauseCommand::UNPAUSE);
        EXPECT_EQ(game.display.map[7][14], 0x8E) << "PAUSE is erased";
        sys::twoPlayerGame(game, wiring());
        EXPECT_EQ(game.multiplayer.garbageRowsPending, 2) << "the attack that was waiting is read";
    }
}

// Both copies holding the pause: the slave lets go and says so, and the master keeps it.
TEST(TwoPlayerRound, TheMastersPauseWinsATie) {
    for (const SerialRole role : {SerialRole::MASTER, SerialRole::SLAVE}) {
        GameContext game      = inRound(role);
        game.link.pausedHere  = true;
        game.link.pausedThere = true;
        sys::twoPlayerPauseBeat(game);
        EXPECT_TRUE(game.flow.paused);
        EXPECT_EQ(game.link.pausedHere, role == SerialRole::MASTER);
        EXPECT_EQ(game.link.sendPause, role == SerialRole::SLAVE);
    }
}

// Start pressed at any moment on either copy, with what they tell each other taking up to eight ticks to
// arrive: once everything has arrived, both copies are paused or both are running, a pause has exactly
// one copy holding it, and that copy's Start sets both running.
TEST(TwoPlayerRound, NoTimingLeavesAPauseThatNobodyHolds) {
    struct Sent {
        int  arrives;
        bool held;
    };
    std::uint32_t random = 1;
    const auto    next   = [&random] {  // xorshift, so a failure repeats
        random ^= random << 13;
        random ^= random >> 17;
        random ^= random << 5;
        return random;
    };

    int pauses = 0;
    for (int run = 0; run < 4000; ++run) {
        std::array<GameContext, 2>      copies{inRound(SerialRole::MASTER), inRound(SerialRole::SLAVE)};
        std::array<std::deque<Sent>, 2> wires;  // what each copy has sent
        const int                       delay = static_cast<int>(next() % 9);
        const int                       busy  = 24;  // ticks in which Start may be pressed

        const auto tick = [&](int now, const std::array<bool, 2>& starts) {
            for (std::size_t i = 0; i < 2; ++i) {
                std::deque<Sent>& wire = wires[1 - i];
                while (!wire.empty() && wire.front().arrives <= now) {
                    sys::onPauseArrived(copies[i], wire.front().held);
                    wire.pop_front();
                }
                sys::twoPlayerPauseBeat(copies[i]);
                release(copies[i]);
                if (starts[i]) press(copies[i], {Action::Start});
                (void)sys::handleStartSelect(copies[i]);
            }
            for (std::size_t i = 0; i < 2; ++i) {
                if (copies[i].link.sendPause) {
                    copies[i].link.sendPause = false;
                    wires[i].push_back({now + delay, copies[i].link.pausedHere});
                }
            }
        };

        int now = 0;
        for (; now < busy; ++now) tick(now, {next() % 6 == 0, next() % 6 == 0});
        for (int i = 0; i < 40; ++i) tick(now++, {false, false});

        ASSERT_EQ(copies[0].flow.paused, copies[1].flow.paused) << "run " << run << " delay " << delay;
        if (!copies[0].flow.paused) continue;
        ++pauses;
        ASSERT_NE(copies[0].link.pausedHere, copies[1].link.pausedHere) << "run " << run;
        tick(now++, {copies[0].link.pausedHere, copies[1].link.pausedHere});
        for (int i = 0; i < 40; ++i) tick(now++, {false, false});
        ASSERT_FALSE(copies[0].flow.paused) << "run " << run;
        ASSERT_FALSE(copies[1].flow.paused) << "run " << run;
    }
    EXPECT_GT(pauses, 500) << "the runs reach a pause often enough to say anything";
}

// Outside a round the beat does nothing: a pause waits for a round that has not started, and is not
// shown on one that has ended here.
TEST(TwoPlayerRound, APauseReachesOnlyARoundInPlay) {
    GameContext game = inRound(SerialRole::SLAVE);
    sys::onPauseArrived(game, true);
    for (const GameState state : {GameState::PREPARE_GARBAGE, GameState::GAME_OVER_CURTAIN,
                                  GameState::TWO_PLAYER_END_JINGLE}) {
        game.flow.gameState = state;
        sys::twoPlayerPauseBeat(game);
        EXPECT_FALSE(game.flow.paused) << static_cast<int>(state);
    }
    game.flow.gameState = GameState::TWO_PLAYER_GAME;
    sys::twoPlayerPauseBeat(game);
    EXPECT_TRUE(game.flow.paused);
}

// .label_C82 (tetris.asm:1883-1888): an attack under five rows is staged, and that exchange sends no
// attack of this side's own.
TEST(TwoPlayerRound, AnAttackIsStagedWithoutComposingOurs) {
    GameContext game = inRound(SerialRole::MASTER);
    game.multiplayer.outgoingStatus    = 6;
    game.multiplayer.garbageRowsToSend = 1;
    received(game, kirpich::kAttackFlag | 2);
    sys::readRoundStatus(game, 0);

    EXPECT_EQ(game.multiplayer.garbageRowsReceived, 2);
    EXPECT_EQ(game.multiplayer.garbageRowsToSend, 1) << "this side's attack waits for the next exchange";
    EXPECT_EQ(game.multiplayer.outgoingStatus, 6);
    EXPECT_EQ(game.multiplayer.tx, 6);
    EXPECT_EQ(game.multiplayer.rx, kirpich::kSerialConsumed);
    EXPECT_EQ(game.multiplayer.sendPending, 1);
}

// An attack of five rows or more is not an attack: the exchange goes on as any other.
TEST(TwoPlayerRound, AnAttackOfFiveIsIgnored) {
    GameContext game = inRound(SerialRole::SLAVE);
    game.multiplayer.garbageRowsToSend = 4;
    received(game, kirpich::kAttackFlag | 5);
    sys::readRoundStatus(game, 0);
    EXPECT_EQ(game.multiplayer.garbageRowsReceived, 0);
    EXPECT_EQ(game.multiplayer.outgoingStatus, kirpich::kAttackFlag | 4);
    EXPECT_EQ(game.multiplayer.garbageRowsToSend, 0);
    EXPECT_EQ(game.multiplayer.sendPending, 0) << "only the master asks for a send";
}

// .label_C2E (tetris.asm:1826-1848): a pending attack becomes the status byte and goes out.
TEST(TwoPlayerRound, OurAttackIsComposedAndSent) {
    GameContext game = inRound(SerialRole::MASTER);
    game.stats.match = kirpich::TwoPlayerMatch{.active = true, .height = 2};
    game.multiplayer.garbageRowsToSend = 2;
    received(game, 5);
    sys::readRoundStatus(game, 0);

    EXPECT_EQ(game.multiplayer.outgoingStatus, 0x82);
    EXPECT_EQ(game.multiplayer.tx, 0x82);
    EXPECT_EQ(game.multiplayer.garbageRowsToSend, 0);
    EXPECT_EQ(game.multiplayer.rx, kirpich::kSerialConsumed);
    EXPECT_EQ(game.multiplayer.sendPending, 1);
    EXPECT_EQ(game.stats.twoPlayer[kirpich::twoPlayerRuleSet(false, {})][2].match.garbageRowsSent, 2u);
    EXPECT_EQ(game.stats.twoPlayer[kirpich::twoPlayerRuleSet(false, {})][2].match.attacksSent, 1u);
}

// Call_C8C (tetris.asm:1890-1960): a marked attack raises the field and lays the attack row.
TEST(TwoPlayerRound, AMarkedAttackRaisesTheField) {
    for (const std::uint8_t rows : {1, 2, 4}) {
        GameContext game = inRound(SerialRole::SLAVE);
        // Row r holds the tile 0x40 + r in every column, so each row is told apart after the move.
        for (std::size_t r = 0; r < kRows; ++r) {
            for (std::size_t c = 0; c < kCols; ++c) {
                game.field.fieldCell(r, c) = static_cast<std::uint8_t>(0x40 + r);
            }
        }
        game.field.attackRow.fill(0x83);
        game.field.attackRow[6]           = kSpace;
        game.multiplayer.garbageRowsPending = static_cast<std::uint8_t>(0x80 | rows);

        sys::applyReceivedGarbage(game);

        for (std::size_t r = 0; r < kRows - rows; ++r) {
            const std::uint8_t want = static_cast<std::uint8_t>(0x40 + r + rows);
            EXPECT_EQ(game.field.fieldCell(r, 0), want) << rows << " rows, row " << r;
        }
        for (std::size_t r = kRows - rows; r < kRows; ++r) {
            for (std::size_t c = 0; c < kCols; ++c) {
                EXPECT_EQ(game.field.fieldCell(r, c), game.field.attackRow[c])
                    << rows << " rows, row " << r << " column " << c;
            }
        }
        EXPECT_EQ(game.flow.wipeCounter, 2);
        EXPECT_TRUE(game.multiplayer.garbageWipeActive);
        EXPECT_EQ(game.multiplayer.garbageRowsPending, 0);
    }
}

// Call_C8C.label_C98: an attack just read is staged; a staged one waits for its mark.
TEST(TwoPlayerRound, AnAttackIsStagedUntilTheNextSpawn) {
    GameContext game = inRound(SerialRole::SLAVE);
    game.multiplayer.garbageRowsReceived = 3;
    sys::applyReceivedGarbage(game);
    EXPECT_EQ(game.multiplayer.garbageRowsPending, 3);
    EXPECT_EQ(game.multiplayer.garbageRowsReceived, 0);

    const GameContext staged = game;
    sys::applyReceivedGarbage(game);
    EXPECT_EQ(game, staged) << "unmarked, it waits";
}

// GameState_1A (tetris.asm:1689-1701, :1712-1721): this side's thirty lines end the round.
TEST(TwoPlayerRound, OurLinesEndTheRound) {
    GameContext game = inRound(SerialRole::MASTER);
    game.stats.round.active    = true;
    game.stats.round.twoPlayer = true;
    game.multiplayer.linesGoalReached    = true;
    game.multiplayer.garbageRowsToSend   = 2;
    game.multiplayer.garbageRowsReceived = 1;
    game.multiplayer.garbageRowsPending  = 3;
    game.multiplayer.garbageWipeActive   = true;

    sys::twoPlayerGame(game, wiring());

    EXPECT_EQ(game.multiplayer.tx, kLinesDone);
    EXPECT_EQ(game.multiplayer.outgoingStatus, kLinesDone);
    EXPECT_EQ(game.multiplayer.roundOutcome, RoundOutcome::WE_WON);
    EXPECT_EQ(game.flow.gameState, GameState::TWO_PLAYER_END_JINGLE);
    EXPECT_EQ(game.flow.timer2, 5);
    EXPECT_EQ(game.multiplayer.garbageRowsToSend, 0);
    EXPECT_EQ(game.multiplayer.garbageRowsReceived, 0);
    EXPECT_EQ(game.multiplayer.garbageRowsPending, 0);
    EXPECT_FALSE(game.multiplayer.garbageWipeActive);
    EXPECT_EQ(game.multiplayer.sendPending, static_cast<std::uint8_t>(SerialRole::MASTER));
    EXPECT_FALSE(game.stats.round.active);
}

// GameState_1A (tetris.asm:1703-1711): a top-out this frame sends $AA.
TEST(TwoPlayerRound, OurTopOutEndsTheRound) {
    GameContext game = inRound(SerialRole::SLAVE);
    game.stats.round.active    = true;
    game.stats.round.twoPlayer = true;
    game.flow.gameState        = GameState::INIT_GAME_OVER;  // the lock topped out this frame

    sys::twoPlayerGame(game, wiring());

    EXPECT_EQ(game.multiplayer.tx, kToppedOut);
    EXPECT_EQ(game.multiplayer.outgoingStatus, kToppedOut);
    EXPECT_EQ(game.multiplayer.roundOutcome, RoundOutcome::WE_LOST);
    EXPECT_EQ(game.flow.gameState, GameState::INIT_GAME_OVER);
    EXPECT_EQ(game.multiplayer.sendPending, 0) << "the slave asks for nothing";
    EXPECT_FALSE(game.stats.round.active);
}

// GameState_1A has no score award: a pending clear stays unawarded.
TEST(TwoPlayerRound, TheFrameAwardsNoScore) {
    GameContext game = inRound(SerialRole::MASTER);
    game.flow.gameType      = kirpich::GameType::TYPE_A;
    game.flow.wipeCounter   = 5;
    game.engine.stats.singles = 1;
    sys::twoPlayerGame(game, wiring());
    EXPECT_EQ(game.engine.score, 0u);
    EXPECT_EQ(game.engine.stats.singles, 1);
}

// GameState_1A (tetris.asm:1673-1680): object 39 is a heart at y = 0, every frame.
TEST(TwoPlayerRound, TheHeartObjectIsWrittenOffScreen) {
    GameContext game = inRound(SerialRole::MASTER);
    game.engine.oam[39].y = 0x44;
    sys::twoPlayerGame(game, wiring());
    EXPECT_EQ(game.engine.oam[39].y, 0);
    EXPECT_EQ(game.engine.oam[39].x, 0x50);
    EXPECT_EQ(game.engine.oam[39].tile, static_cast<std::uint8_t>(kirpich::CharTile::HEART));
}

// The reset chord and the pause each end the frame before the stack is measured.
TEST(TwoPlayerRound, TheChordAndThePauseEndTheFrame) {
    GameContext chord = inRound(SerialRole::MASTER);
    blockOnRow(chord, 10);
    chord.multiplayer.outgoingStatus = 99;
    int resets = 0;
    sys::TwoPlayerWiring w = wiring();
    w.softReset = [&resets] { ++resets; };
    press(chord, {Action::Start, Action::Select, Action::RotateClockwise,
                  Action::RotateCounterClockwise});
    sys::twoPlayerGame(chord, w);
    EXPECT_EQ(resets, 1);
    EXPECT_EQ(chord.multiplayer.outgoingStatus, 99);

    GameContext paused = inRound(SerialRole::MASTER);
    blockOnRow(paused, 10);
    paused.flow.paused               = true;
    paused.multiplayer.outgoingStatus = 99;
    sys::twoPlayerGame(paused, wiring());
    EXPECT_EQ(paused.multiplayer.outgoingStatus, 99);
    EXPECT_EQ(paused.multiplayer.sendPending, 0) << "a paused frame asks for no send";
}

// PrintPauseText (tetris.asm:4561-4575) and its erasure (:4547-4554).
TEST(TwoPlayerRound, ThePauseWordIsPrintedAndErased) {
    kirpich::BackgroundMap map{};
    for (std::size_t i = 0; i < 5; ++i) {
        EXPECT_EQ(kirpich::kMultiplayerGameplayTilemap[7][14 + i], 0x8E)
            << "the backdrop under the word is the tile the original erases it with";
    }
    sys::printTwoPlayerPause(map);
    for (std::size_t i = 0; i < 5; ++i) {
        EXPECT_EQ(map[7][14 + i], static_cast<std::uint8_t>(kirpich::kPauseText[i]));
    }
    EXPECT_EQ(map[7][13], 0);
    EXPECT_EQ(map[7][19], 0);
    sys::eraseTwoPlayerPause(map);
    for (std::size_t i = 0; i < 5; ++i) EXPECT_EQ(map[7][14 + i], 0x8E);
}

// HandleStartSelect (tetris.asm:4504-4512) and the unpause (:4538-4554): a pause prints the word in the
// map in play, and unpausing erases it.
TEST(TwoPlayerRound, APausePrintsAndItsUnpauseErases) {
    GameContext game = inRound(SerialRole::SLAVE);
    sys::loadScreenTilemap(game.display.map, kirpich::kMultiplayerGameplayTilemap);
    press(game, {Action::Start});
    ASSERT_TRUE(sys::handleStartSelect(game));
    EXPECT_TRUE(game.flow.paused);
    EXPECT_EQ(game.display.map[7][14], static_cast<std::uint8_t>(kirpich::kPauseText[0]));
    EXPECT_EQ(game.display.displayed, kirpich::DisplayedMap::FIRST);

    press(game, {Action::Start});
    ASSERT_TRUE(sys::handleStartSelect(game));
    EXPECT_FALSE(game.flow.paused);
    EXPECT_EQ(game.display.map[7][14], 0x8E);
}

// The installer binds TWO_PLAYER_GAME.
TEST(TwoPlayerRound, TheInstallerFillsTheSlot) {
    sys::GameStateDispatcher dispatcher;
    sys::installTwoPlayerRoundHandler(dispatcher, wiring());
    GameContext game = inRound(SerialRole::MASTER);
    game.multiplayer.linesGoalReached = true;
    dispatcher.tick(game, retropp::ActionSet{});
    EXPECT_EQ(game.flow.gameState, GameState::TWO_PLAYER_END_JINGLE);
}
