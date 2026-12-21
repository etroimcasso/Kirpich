// The two-player setup screens, from the music screen to the round's first piece, against
// docs/contracts/serial-multiplayer-state.md and the tetris.asm lines named there.
//
// Device-free: a master and a slave GameContext stand for the two Game Boys, each tick runs both
// handlers and both link beats, and step() hands each side's queued bytes - and the bulk transfer's two
// messages - to the other, as the transport would.

#include <gtest/gtest.h>

#include <array>
#include <cstdint>
#include <functional>
#include <initializer_list>

#include <kirpich/action.h>
#include <kirpich/char_tile.h>
#include <kirpich/game_state.h>
#include <kirpich/game_type.h>
#include <kirpich/music_type.h>
#include <kirpich/serial_code.h>
#include <kirpich/serial_role.h>
#include <kirpich/serial_state.h>
#include <kirpich/sprite_id.h>

#include "data/garbage.h"
#include "data/misc.h"
#include "data/sfx.h"
#include "data/tilemaps.h"
#include "render/screens/get_ready/get_ready.h"
#include "retropp/input.h"
#include "state/link_state.h"
#include "state/playing_field_state.h"
#include "systems/game_context.h"
#include "systems/game_state_dispatcher.h"
#include "systems/gameplay.h"
#include "systems/link_transport.h"
#include "systems/menu_screens.h"
#include "systems/serial_link.h"
#include "systems/sprite_renderer.h"
#include "systems/two_player_setup.h"
#include "vm/garbage_fill.h"
#include "vm/piece_random.h"

#include "two_player_test_support.h"

namespace {

using kirpich::Action;
using kirpich::BulkStep;
using kirpich::GameState;
using kirpich::GameType;
using kirpich::LinkByte;
using kirpich::LinkByteKind;
using kirpich::MusicType;
using kirpich::OamEntry;
using kirpich::OamObject;
using kirpich::Piece;
using kirpich::SerialRole;
using kirpich::SerialState;
using kirpich::SpriteId;
using kirpich::SquareSfxId;
using kirpich::systems::GameContext;
namespace sys = kirpich::systems;

constexpr auto kSpace       = static_cast<std::uint8_t>(kirpich::CharTile::SPACE);
constexpr auto kMasterCode  = static_cast<std::uint8_t>(SerialRole::MASTER);
constexpr std::size_t kCols = kirpich::kPlayingFieldCols;
constexpr std::size_t kOrigin = kirpich::kPlayingFieldOriginCol;

using namespace two_player_test;

OamEntry entryOf(const OamObject& object) {
    OamEntry entry;
    entry.y     = object.y;
    entry.x     = object.x;
    entry.tile  = object.tile;
    entry.xflip = object.xflip;
    return entry;
}

// Run the bulk transfer to its end on both sides, counting the master's clocks.
int runBulkTransfer(Pair& p) {
    int clocks = 0;
    for (int tick = 0; tick < 40; ++tick) {
        const bool masterIn = p.master.flow.gameState == GameState::INIT_2P_GAME_2;
        const bool slaveIn  = p.slave.flow.gameState == GameState::INIT_2P_GAME_2;
        if (!masterIn && !slaveIn) break;
        if (masterIn) sys::twoPlayerBulkTransfer(p.master);
        if (slaveIn) sys::twoPlayerBulkTransfer(p.slave);
        for (const LinkByte& b : p.master.link.outgoing) {
            if (b.kind == LinkByteKind::CLOCK) ++clocks;
        }
        deliver(p.master, p.slave);
        deliver(p.slave, p.master);
    }
    return clocks;
}

// Run the countdown the round init starts out to its end, on one copy.
void countDown(GameContext& game) {
    while (game.flow.gameState == GameState::GET_READY) sys::getReadyFrame(game);
}

// Both sides through the round init and its countdown, the master's field filled, ready for the bulk transfer.
Pair pairAtBulkTransfer(std::uint8_t masterHeight, std::uint8_t slaveHeight) {
    Pair p = linkedPair();
    for (GameContext* g : {&p.master, &p.slave}) {
        g->multiplayer.marioStartHeight = masterHeight;
        g->multiplayer.luigiStartHeight = slaveHeight;
        sys::fillPlayingFieldAndWipe(*g, kSpace);
    }
    const sys::TwoPlayerWiring w = wiring();
    for (Piece& piece : p.master.engine.pieceList) piece = kirpich::vm::pickRandomPiece(w.draw, p.master.flow);
    kirpich::vm::initGarbage(p.master, w.garbageFold, kirpich::vm::kMultiplayerGarbageTopRow);
    sys::initTwoPlayerRound(p.master);
    sys::initTwoPlayerRound(p.slave);
    countDown(p.master);
    countDown(p.slave);
    return p;
}

}  // namespace

// The round's rules on the slave: both the heart rule and the game's rules become its own. The master
// keeps its own whatever arrives.
TEST(TwoPlayerSetup, TheSlaveTakesTheRoundsRules) {
    GameContext slave;
    slave.multiplayer.role = SerialRole::SLAVE;
    sys::onRulesArrived(slave, {.heart = 1, .ghost = true});
    EXPECT_EQ(slave.flow.twoPlayerHeart, 1);
    EXPECT_TRUE(slave.flow.twoPlayerRules.ghost);
    sys::onRulesArrived(slave, {.heart = 1, .ghost = false});
    EXPECT_FALSE(slave.flow.twoPlayerRules.ghost);
    EXPECT_EQ(slave.flow.twoPlayerRules.wins, kirpich::kDefaultWins);
    sys::onRulesArrived(slave, {.heart = 1, .ghost = false, .wins = 12});
    EXPECT_EQ(slave.flow.twoPlayerRules.wins, 12);
    sys::onRulesArrived(slave, {.heart = 1, .ghost = false, .wins = 0});
    EXPECT_EQ(slave.flow.twoPlayerRules.wins, kirpich::kWinsLow) << "no match is won at zero";

    GameContext master;
    master.multiplayer.role = SerialRole::MASTER;
    sys::onRulesArrived(master, {.heart = 1, .ghost = true});
    EXPECT_EQ(master.flow.twoPlayerHeart, 0);
    EXPECT_FALSE(master.flow.twoPlayerRules.ghost);
}

// GameState_2A (tetris.asm:880-904).
TEST(TwoPlayerSetup, TheMusicInitHidesTheGameTypeCursorAndResetsThePipeline) {
    Pair p = linkedPair();
    GameContext& game = p.slave;
    game.multiplayer.sendPending         = 7;
    game.multiplayer.tx                  = 9;
    game.link.staged                     = 5;
    game.multiplayer.garbageRowsToSend   = 2;
    game.multiplayer.garbageRowsReceived = 3;
    game.multiplayer.garbageRowsPending  = 0x81;
    game.multiplayer.garbageWipeActive   = true;
    game.multiplayer.linesGoalReached    = true;
    game.flow.wipeCounter                = 4;

    sys::initTwoPlayerMusicSelection(game);

    EXPECT_EQ(game.multiplayer.protocolState, SerialState::ACKNOWLEDGE);
    EXPECT_TRUE(game.spriteRenderer.slots[1].hidden);
    EXPECT_EQ(game.multiplayer.sendPending, 0);
    EXPECT_EQ(game.multiplayer.tx, 0);
    EXPECT_EQ(game.link.staged, 0);
    EXPECT_EQ(game.multiplayer.garbageRowsToSend, 0);
    EXPECT_EQ(game.multiplayer.garbageRowsReceived, 0);
    EXPECT_EQ(game.multiplayer.garbageRowsPending, 0);
    EXPECT_FALSE(game.multiplayer.garbageWipeActive);
    EXPECT_FALSE(game.multiplayer.linesGoalReached);
    EXPECT_EQ(game.flow.wipeCounter, 0);
    EXPECT_TRUE(game.audioCues.resetRequested);
    EXPECT_EQ(game.flow.gameState, GameState::SELECT_2P_MUSIC);
}

// GameState_2B, the master (tetris.asm:952-981).
TEST(TwoPlayerSetup, TheMasterSendsItsMusicEveryExchangeUntilItConfirms) {
    Pair p = linkedPair();
    sys::initTwoPlayerMusicSelection(p.master);
    sys::initTwoPlayerMusicSelection(p.slave);
    p.master.flow.musicType = MusicType::MUSIC_B;
    // The handshake's completed transfer is still set on both sides when the music screen starts.
    p.master.multiplayer.transferCompleted = 1;
    p.slave.multiplayer.transferCompleted  = 1;

    const auto music = static_cast<std::uint8_t>(MusicType::MUSIC_B);
    for (int i = 0; i < 3; ++i) {
        sys::selectTwoPlayerMusic(p.master);
        sys::selectTwoPlayerMusic(p.slave);
        sys::linkBeat(p.master);
        ASSERT_EQ(p.master.link.outgoing.size(), 1u);
        EXPECT_EQ(p.master.link.outgoing[0], (LinkByte{LinkByteKind::CLOCK, music}));
        deliver(p.master, p.slave);
        deliver(p.slave, p.master);
    }

    press(p.master, {Action::Start});
    step(p, sys::selectTwoPlayerMusic, sys::selectTwoPlayerMusic);
    EXPECT_EQ(p.master.flow.gameState, GameState::SELECT_2P_MUSIC);
    release(p.master);
    sys::selectTwoPlayerMusic(p.master);
    EXPECT_EQ(p.master.flow.gameState, GameState::INIT_2P_DIFFICULTY);
}

// GameState_2B, the slave (tetris.asm:932-950).
TEST(TwoPlayerSetup, TheSlaveAcksAndFollowsTheMastersMusic) {
    Pair p = linkedPair();
    sys::initTwoPlayerMusicSelection(p.master);
    sys::initTwoPlayerMusicSelection(p.slave);
    p.master.flow.musicType = MusicType::MUSIC_C;
    p.slave.flow.musicType  = MusicType::MUSIC_A;

    p.master.multiplayer.transferCompleted = 1;  // the master's first send
    sys::selectTwoPlayerMusic(p.master);
    sys::linkBeat(p.master);
    deliver(p.master, p.slave);
    deliver(p.slave, p.master);

    sys::selectTwoPlayerMusic(p.slave);
    EXPECT_EQ(p.slave.multiplayer.tx, kirpich::kSerialMusicAck);
    EXPECT_EQ(p.slave.flow.musicType, MusicType::MUSIC_C);
    EXPECT_TRUE(p.slave.multiplayer.musicSelectionChanged);

    sys::selectTwoPlayerMusic(p.slave);  // the redraw, without a completed transfer
    EXPECT_FALSE(p.slave.multiplayer.musicSelectionChanged);
    EXPECT_EQ(p.slave.spriteRenderer.slots[0].spriteId, static_cast<SpriteId>(MusicType::MUSIC_C));

    press(p.master, {Action::Confirm});
    for (int i = 0; i < 4 && p.slave.flow.gameState == GameState::SELECT_2P_MUSIC; ++i) {
        step(p, sys::selectTwoPlayerMusic, sys::selectTwoPlayerMusic);
        EXPECT_EQ(p.slave.flow.musicType, MusicType::MUSIC_C);
    }
    EXPECT_EQ(p.slave.flow.gameState, GameState::INIT_2P_DIFFICULTY);
}

// The slave's first exchange reads a receive byte nobody sent (tetris.asm:932-950).
TEST(TwoPlayerSetup, TheFirstExchangesStrayByteIsHarmless) {
    Pair p = linkedPair();
    p.slave.flow.musicType = MusicType::MUSIC_A;  // what boot leaves
    sys::initTwoPlayerMusicSelection(p.slave);
    p.slave.multiplayer.transferCompleted = 1;
    p.slave.multiplayer.rx                = 0;

    sys::selectTwoPlayerMusic(p.slave);
    EXPECT_EQ(static_cast<std::uint8_t>(p.slave.flow.musicType), 0);
    EXPECT_TRUE(p.slave.multiplayer.musicSelectionChanged);

    const auto cursorBefore = p.slave.spriteRenderer.slots[0];
    p.slave.audioCues.reset();
    sys::selectTwoPlayerMusic(p.slave);
    EXPECT_EQ(p.slave.spriteRenderer.slots[0], cursorBefore);
    EXPECT_EQ(p.slave.audioCues.music, kirpich::MusicId::NONE);

    p.master.flow.musicType = MusicType::MUSIC_B;
    p.master.multiplayer.tx = static_cast<std::uint8_t>(MusicType::MUSIC_B);
    p.master.multiplayer.sendPending = 1;
    sys::linkBeat(p.master);
    deliver(p.master, p.slave);
    sys::selectTwoPlayerMusic(p.slave);
    EXPECT_EQ(p.slave.flow.musicType, MusicType::MUSIC_B);
}

// GameState_16 (tetris.asm:995-1004): three warm-ups, then 256 draws, on the master alone.
TEST(TwoPlayerSetup, OnlyTheMasterFillsThePieceList) {
    Pair p = linkedPair();
    p.slave.engine.pieceList.fill(Piece{0x18});

    GameContext expected = p.master;
    const auto  draw     = standInDraw();
    for (int i = 0; i < 3; ++i) (void)kirpich::vm::pickRandomPiece(draw, expected.flow);
    for (Piece& piece : expected.engine.pieceList) piece = kirpich::vm::pickRandomPiece(draw, expected.flow);

    sys::initTwoPlayerDifficulty(p.master, wiring());
    sys::initTwoPlayerDifficulty(p.slave, wiring());

    EXPECT_EQ(p.master.engine.pieceList, expected.engine.pieceList);
    for (const Piece& piece : p.slave.engine.pieceList) {
        EXPECT_EQ(piece.raw, 0x18);
    }
}

// GameState_16, the first round (tetris.asm:1005-1056).
TEST(TwoPlayerSetup, TheDifficultyInitLaysTheScreen) {
    Pair p = linkedPair();
    GameContext& game = p.master;
    game.multiplayer.marioStartHeight = 4;
    game.multiplayer.luigiStartHeight = 1;
    game.multiplayer.ourWins          = 3;
    game.multiplayer.theirWins        = 2;
    game.flow.wipeCounter             = 7;
    game.field.fieldCell(5, 5)        = 0x80;

    sys::initTwoPlayerDifficulty(game, wiring());

    EXPECT_EQ(game.display.sheet, kirpich::TileSheet::GAMEPLAY);
    // With no profile on either side the names are MARIO and LUIGI, the stored screen's own cells.
    for (std::size_t row = 0; row < kirpich::kTilemapScreenRows; ++row) {
        for (std::size_t col = 0; col < kirpich::kTilemapScreenCols; ++col) {
            EXPECT_EQ(game.display.map[row][col], kirpich::kMultiplayerDifficultyTilemap[row][col])
                << row << "," << col;
        }
    }
    for (std::size_t row = 0; row < kirpich::kPlayingFieldRows; ++row) {
        for (std::size_t col = 0; col < kCols; ++col) {
            EXPECT_EQ(game.field.fieldCell(row, col), kSpace);
        }
    }
    EXPECT_EQ(game.flow.wipeCounter, 0);
    for (const std::uint8_t cell : game.field.attackRow) {
        EXPECT_EQ(cell, kirpich::kAttackRowBrickTile);
    }
    for (std::size_t i = 0; i < kirpich::kMarioLuigiFaceObjects.size(); ++i) {
        EXPECT_EQ(game.engine.oam[32 + i], entryOf(kirpich::kMarioLuigiFaceObjects[i]));
    }
    EXPECT_EQ(game.spriteRenderer.slots[0].y, kirpich::kMarioStartHeightCursorCoordinates[4].y);
    EXPECT_EQ(game.spriteRenderer.slots[0].x, kirpich::kMarioStartHeightCursorCoordinates[4].x);
    EXPECT_EQ(game.spriteRenderer.slots[1].y, kirpich::kLuigiStartHeightCursorCoordinates[1].y);
    EXPECT_EQ(game.spriteRenderer.slots[1].x, kirpich::kLuigiStartHeightCursorCoordinates[1].x);
    EXPECT_EQ(game.multiplayer.ourWins, 0);
    EXPECT_EQ(game.multiplayer.theirWins, 0);
    EXPECT_EQ(game.multiplayer.sendPending, 3);
    EXPECT_EQ(game.multiplayer.protocolState, SerialState::ACKNOWLEDGE);
    EXPECT_EQ(game.flow.gameState, GameState::SELECT_2P_HEIGHT);
}

// The usernames of both players on the height screen: this copy's from its own profile, the other's from the
// one the link holds.
TEST(TwoPlayerSetup, TheDifficultyInitWritesTheUsernames) {
    Pair p = linkedPair();
    const kirpich::PlayerProfile own = ownProfile("eric", false);
    sys::TwoPlayerWiring w = wiring();
    w.profile              = &own;
    for (GameContext* g : {&p.master, &p.slave}) {
        g->link.opponentProfile = standInProfile("blocky7", 0);
        sys::initTwoPlayerDifficulty(*g, w);
    }
    EXPECT_EQ(mapText(p.master, 9, 3, 4), "eric");
    EXPECT_EQ(mapText(p.master, 16, 2, 7), "blocky7");
    EXPECT_EQ(mapText(p.master, 2, 3, 15), "eric vs.blocky7");
    EXPECT_EQ(mapText(p.slave, 9, 2, 7), "blocky7");
    EXPECT_EQ(mapText(p.slave, 16, 3, 4), "eric");
    EXPECT_EQ(mapText(p.slave, 2, 3, 15), "blocky7 vs.eric");
}

// A side with an icon of its own gets no face objects on the height screen; the other side's are written.
TEST(TwoPlayerSetup, TheDifficultyInitWritesNoFaceWhereAnIconStands) {
    for (const bool masterHasIcon : {true, false}) {
        Pair p = linkedPair();
        const kirpich::PlayerProfile own = ownProfile("eric", masterHasIcon);
        sys::TwoPlayerWiring w = wiring();
        w.profile              = &own;
        p.master.link.opponentProfile             = standInProfile("dana", 0);
        p.master.link.opponentProfile->iconEdited = !masterHasIcon;
        sys::initTwoPlayerDifficulty(p.master, w);
        for (std::size_t i = 0; i < 4; ++i) {
            EXPECT_EQ(p.master.engine.oam[32 + i],
                      masterHasIcon ? OamEntry{} : entryOf(kirpich::kMarioLuigiFaceObjects[i]));
            EXPECT_EQ(p.master.engine.oam[36 + i],
                      masterHasIcon ? entryOf(kirpich::kMarioLuigiFaceObjects[4 + i]) : OamEntry{});
        }
    }
}

// The round's own box: no face for a player with an icon of their own, whatever the other player has, on a
// first round and on the rematch that runs the round init in the difficulty init's tick.
TEST(TwoPlayerSetup, TheRoundWritesNoFaceWhereAnIconStands) {
    const kirpich::PlayerProfile own   = ownProfile("eric", true);
    const kirpich::PlayerProfile plain = ownProfile("eric", false);
    for (const SerialRole role : {SerialRole::MASTER, SerialRole::SLAVE}) {
        const auto& face = role == SerialRole::MASTER ? kirpich::kMarioFaceObjects : kirpich::kLuigiFaceObjects;
        for (const bool rematch : {false, true}) {
            for (const kirpich::PlayerProfile* profile : {&own, &plain}) {
                GameContext game;
                game.multiplayer.role            = role;
                game.multiplayer.subsequentRound = rematch;
                game.link.opponentProfile        = standInProfile("dana", 0);  // with an icon
                if (rematch) {
                    sys::TwoPlayerWiring w = wiring();
                    w.profile              = profile;
                    sys::initTwoPlayerDifficulty(game, w);
                } else {
                    sys::initTwoPlayerRound(game, profile);
                }
                ASSERT_EQ(game.flow.gameState, GameState::GET_READY);
                for (std::size_t i = 0; i < 4; ++i) {
                    EXPECT_EQ(game.engine.oam[32 + i], profile == &own ? OamEntry{} : entryOf(face[i]));
                }
            }
        }
    }
}

// GameState_16 on a rematch (`jp nz, $76D` -> GameState_17.startGameplay + 3 -> `jp $828`, the whole
// of GameState_18): one tick from the difficulty init through the round init into the countdown, with no send
// left pending, and the bulk transfer when the countdown ends.
TEST(TwoPlayerSetup, ARematchGoesStraightIntoTheRoundAndCountsDown) {
    Pair p = linkedPair();
    for (GameContext* g : {&p.master, &p.slave}) {
        g->multiplayer.subsequentRound = true;
        g->multiplayer.ourWins         = 2;
        g->flow.gameState              = GameState::INIT_2P_DIFFICULTY;
        g->flow.musicType              = MusicType::MUSIC_A;
        g->engine.oam[37]              = OamEntry{.y = 0x44};
    }
    p.slave.engine.pieceList.fill(Piece{0x18});

    sys::initTwoPlayerDifficulty(p.master, wiring());
    sys::initTwoPlayerDifficulty(p.slave, wiring());
    for (GameContext* g : {&p.master, &p.slave}) {
        ASSERT_EQ(g->flow.gameState, GameState::GET_READY);
        EXPECT_EQ(g->getReady, kirpich::GetReadyState{}) << "counting from 3";
        EXPECT_EQ(g->multiplayer.sendPending, 0) << "nothing goes out while it counts";
        EXPECT_EQ(g->flow.level, 1) << "the round is laid before the count";
    }
    const auto count = [](GameContext& g) {
        if (g.flow.gameState == GameState::GET_READY) sys::getReadyFrame(g);
    };
    for (int tick = 0; tick < 89; ++tick) step(p, count, count);
    EXPECT_EQ(p.master.flow.gameState, GameState::GET_READY) << "a second and a half";
    EXPECT_EQ(p.master.multiplayer.sendPending, 0);
    step(p, count, count);

    for (GameContext* g : {&p.master, &p.slave}) {
        EXPECT_EQ(g->flow.gameState, GameState::INIT_2P_GAME_2);
        EXPECT_EQ(g->multiplayer.protocolState, SerialState::RECEIVE);
        EXPECT_EQ(g->audioCues.music, kirpich::MusicId::NONE);
        EXPECT_EQ(g->multiplayer.ourWins, 2);
        EXPECT_EQ(g->multiplayer.sendPending, 0);
        for (std::size_t col = 0; col < kirpich::kTilemapScreenCols; ++col) {
            EXPECT_EQ(g->display.map[0][col], kirpich::kMultiplayerGameplayTilemap[0][col]);
            EXPECT_EQ(g->display.secondMap[0][col], kirpich::kMultiplayerGameplayTilemap[0][col]);
        }
        for (std::size_t i = 36; i < 40; ++i) {
            EXPECT_EQ(g->engine.oam[i], OamEntry{});
        }
        EXPECT_EQ(g->flow.level, 1);
        EXPECT_EQ(g->flow.gameType, GameType::TYPE_B);
    }
    for (std::size_t i = 0; i < 4; ++i) {
        EXPECT_EQ(p.master.engine.oam[32 + i], entryOf(kirpich::kMarioFaceObjects[i]));
        EXPECT_EQ(p.slave.engine.oam[32 + i], entryOf(kirpich::kLuigiFaceObjects[i]));
    }
    for (std::size_t row = kirpich::vm::kMultiplayerGarbageTopRow; row < kirpich::kPlayingFieldRows; ++row) {
        EXPECT_EQ(p.master.field.fieldCell(row, 0), kirpich::kGarbageBlockTileBase);
        EXPECT_EQ(p.slave.field.fieldCell(row, 0), kSpace);
    }
    EXPECT_NE(p.master.engine.pieceList[0].raw, 0x18);
    EXPECT_EQ(p.slave.engine.pieceList[0].raw, 0x18);
}

// GameState_17's cursor walk (tetris.asm:1158-1196).
TEST(TwoPlayerSetup, TheHeightWalkIsTwoByThree) {
    struct Move {
        Action action;
        int    delta;
        bool (*allowed)(int);
    };
    const std::array<Move, 4> moves{{
        {Action::MenuRight, +1, [](int h) { return h != 5; }},
        {Action::MenuLeft, -1, [](int h) { return h != 0; }},
        {Action::MenuUp, -3, [](int h) { return h >= 3; }},
        {Action::MenuDown, +3, [](int h) { return h < 3; }},
    }};
    for (int start = 0; start < 6; ++start) {
        for (const Move& move : moves) {
            Pair p = linkedPair();
            GameContext& game = p.master;
            game.multiplayer.marioStartHeight = static_cast<std::uint8_t>(start);
            press(game, {move.action});
            sys::selectTwoPlayerHeight(game, wiring());

            const int expected = move.allowed(start) ? start + move.delta : start;
            EXPECT_EQ(game.multiplayer.marioStartHeight, expected) << start;
            EXPECT_EQ(game.audioCues.square, expected != start ? SquareSfxId::TINK : SquareSfxId::NONE);
            EXPECT_EQ(game.spriteRenderer.slots[0].y,
                      kirpich::kMarioStartHeightCursorCoordinates[static_cast<std::size_t>(expected)].y);
            EXPECT_EQ(game.spriteRenderer.slots[0].x,
                      kirpich::kMarioStartHeightCursorCoordinates[static_cast<std::size_t>(expected)].x);
        }
    }
}

// GameState_17 (tetris.asm:1074-1157): each side's height reaches the other.
TEST(TwoPlayerSetup, EachSideMovesItsOwnCursorAndTheOtherSeesIt) {
    Pair p = linkedPair();
    sys::initTwoPlayerDifficulty(p.master, wiring());
    sys::initTwoPlayerDifficulty(p.slave, wiring());
    for (GameContext* g : {&p.master, &p.slave}) g->flow.timer1 = 5;

    press(p.master, {Action::MenuRight});
    const auto select = [](GameContext& g) { sys::selectTwoPlayerHeight(g, wiring()); };
    step(p, select, select);
    release(p.master);
    step(p, select, select);
    step(p, select, select);
    EXPECT_EQ(p.master.multiplayer.marioStartHeight, 1);
    EXPECT_EQ(p.slave.multiplayer.marioStartHeight, 1);
    EXPECT_EQ(p.slave.spriteRenderer.slots[0].x, kirpich::kMarioStartHeightCursorCoordinates[1].x);

    press(p.slave, {Action::MenuDown});
    step(p, select, select);
    release(p.slave);
    for (int i = 0; i < 6 && p.master.multiplayer.luigiStartHeight != 3; ++i) {
        step(p, select, select);
    }
    EXPECT_EQ(p.slave.multiplayer.luigiStartHeight, 3);
    EXPECT_EQ(p.master.multiplayer.luigiStartHeight, 3);
    EXPECT_EQ(p.master.spriteRenderer.slots[1].y, kirpich::kLuigiStartHeightCursorCoordinates[3].y);
}

// GameState_17 Start and .startGameplay on a first round (tetris.asm:1097-1127). A starts the round as
// Start does, as it confirms the music on the screen before.
TEST(TwoPlayerSetup, StartCarriesTheStartCodeAndBothSidesEnterTheRound) {
    for (const Action act : {Action::Start, Action::Confirm}) {
        Pair p = linkedPair();
        sys::initTwoPlayerDifficulty(p.master, wiring());
        sys::initTwoPlayerDifficulty(p.slave, wiring());
        const auto select = [](GameContext& g) {
            if (g.flow.gameState == GameState::SELECT_2P_HEIGHT) sys::selectTwoPlayerHeight(g, wiring());
        };
        step(p, select, select);  // the difficulty init's own send

        press(p.master, {act});
        sys::selectTwoPlayerHeight(p.master, wiring());
        EXPECT_EQ(p.master.multiplayer.tx, kirpich::kSerialStartGame) << static_cast<int>(act);
        release(p.master);
        for (int i = 0; i < 4; ++i) step(p, select, select);

        EXPECT_EQ(p.master.flow.gameState, GameState::INIT_2P_GAME) << static_cast<int>(act);
        EXPECT_EQ(p.slave.flow.gameState, GameState::INIT_2P_GAME) << static_cast<int>(act);
        for (std::size_t row = 0; row < kirpich::kPlayingFieldRows; ++row) {
            const bool filled = row >= kirpich::vm::kMultiplayerGarbageTopRow;
            EXPECT_EQ(p.master.field.fieldCell(row, 0), filled ? kirpich::kGarbageBlockTileBase : kSpace) << row;
            EXPECT_EQ(p.slave.field.fieldCell(row, 0), kSpace) << row;
        }
    }
}

// GameState_18 (tetris.asm:1217-1289).
TEST(TwoPlayerSetup, TheRoundInitLaysBothMapsAndTheReadouts) {
    Pair p = linkedPair();
    for (GameContext* g : {&p.master, &p.slave}) {
        g->multiplayer.marioStartHeight = 3;
        g->multiplayer.luigiStartHeight = 2;
        g->multiplayer.roundOutcome     = kirpich::RoundOutcome::WE_WON;
        g->multiplayer.tx               = 0x77;
        g->field.board[30][kOrigin]     = 0x80;
        g->field.board[31][kOrigin + 9] = 0x80;
        g->flow.gameType                = GameType::TYPE_A;
        g->flow.level                   = 9;
        g->getReady                     = kirpich::GetReadyState{.count = 1, .ticks = 7};  // a count left over
        sys::initTwoPlayerRound(*g);
    }

    for (GameContext* g : {&p.master, &p.slave}) {
        EXPECT_EQ(g->display.map[0][0], kirpich::kMultiplayerGameplayTilemap[0][0]);
        EXPECT_EQ(g->display.secondMap[0][0], kirpich::kMultiplayerGameplayTilemap[0][0]);
        for (std::size_t col = 0; col < kirpich::kPauseMessageTilemap[0].size(); ++col) {
            EXPECT_EQ(g->display.secondMap[3][3 + col], kirpich::kPauseMessageTilemap[0][col]);
        }
        EXPECT_EQ(g->display.map[10][16], 3);
        EXPECT_EQ(g->display.map[10][17], 0);
        EXPECT_EQ(g->flow.lines, 30);
        EXPECT_EQ(g->flow.level, 1);
        EXPECT_EQ(g->flow.gameType, GameType::TYPE_B);
        EXPECT_TRUE(g->multiplayer.isMultiplayer);
        EXPECT_EQ(g->multiplayer.protocolState, SerialState::RECEIVE);
        EXPECT_EQ(g->multiplayer.roundOutcome, kirpich::RoundOutcome::NONE);
        EXPECT_EQ(g->multiplayer.tx, 0);
        for (std::size_t col = 0; col < kCols; ++col) {
            EXPECT_EQ(g->field.board[30][kOrigin + col], kSpace);
            EXPECT_EQ(g->field.board[31][kOrigin + col], kSpace);
        }
        EXPECT_EQ(g->flow.gameState, GameState::GET_READY) << "the countdown over the round's screen";
        EXPECT_EQ(g->getReady, kirpich::GetReadyState{}) << "from 3";
    }
    EXPECT_EQ(p.master.display.map[5][16], 3);
    EXPECT_EQ(p.master.display.secondMap[5][16], 3);
    EXPECT_EQ(p.slave.display.map[5][16], 2);
    EXPECT_EQ(p.slave.display.secondMap[5][16], 2);
    for (std::size_t i = 0; i < 4; ++i) {
        EXPECT_EQ(p.master.engine.oam[32 + i], entryOf(kirpich::kMarioFaceObjects[i]));
        EXPECT_EQ(p.slave.engine.oam[32 + i], entryOf(kirpich::kLuigiFaceObjects[i]));
    }
}

// GameState_19 (tetris.asm:1299-1551), both sides end to end.
TEST(TwoPlayerSetup, TheBulkTransferSyncsThenMovesTheBoardThenTheList) {
    Pair p = pairAtBulkTransfer(5, 5);
    p.slave.engine.pieceList.fill(Piece{0x18});

    EXPECT_EQ(runBulkTransfer(p), 3) << "one clock for each of the three syncs";

    EXPECT_EQ(p.slave.engine.pieceList, p.master.engine.pieceList);
    for (GameContext* g : {&p.master, &p.slave}) {
        EXPECT_EQ(g->flow.gameState, GameState::PREPARE_GARBAGE);
        EXPECT_EQ(g->flow.wipeCounter, 2);
        EXPECT_EQ(g->multiplayer.protocolState, SerialState::ACKNOWLEDGE);
        EXPECT_EQ(g->link.bulk, BulkStep::NONE);
        EXPECT_EQ(g->spriteRenderer.slots[kirpich::kActivePieceSlot].spriteId,
                  static_cast<SpriteId>(p.master.engine.pieceList[0].raw));
        EXPECT_EQ(g->spriteRenderer.slots[kirpich::kPreviewPieceSlot].spriteId,
                  static_cast<SpriteId>(p.master.engine.pieceList[1].raw));
        EXPECT_EQ(g->flow.numPiecesPlayed, 2);
        for (std::size_t col = 0; col < kCols; ++col) {
            EXPECT_EQ(g->field.board[18][kOrigin + col], 0x80);
        }
    }
}

// GameState_19's syncs (tetris.asm:1307-1319): a reply that is not SLAVE is clocked again.
TEST(TwoPlayerSetup, AnUnreadyPeerIsClockedAgain) {
    Pair p = linkedPair();
    p.master.link.bulk                     = BulkStep::SYNC_BOARD;
    p.master.multiplayer.transferCompleted = 1;
    p.master.multiplayer.rx                = 0;

    sys::twoPlayerBulkTransfer(p.master);

    EXPECT_EQ(p.master.link.bulk, BulkStep::SYNC_BOARD);
    ASSERT_EQ(p.master.link.outgoing.size(), 1u);
    EXPECT_EQ(p.master.link.outgoing[0], (LinkByte{LinkByteKind::CLOCK, kMasterCode}));
    EXPECT_FALSE(p.master.link.sendBoard);
}

// The block lands by the receiving side's own height (tetris.asm:1457-1500), and the floor comes
// back over it (:1543-1551).
TEST(TwoPlayerSetup, TheBlockLandsByEachSidesOwnHeight) {
    sys::BoardFrame block;
    for (std::size_t i = 0; i < block.cells.size(); ++i) block.cells[i] = static_cast<std::uint8_t>(i + 1);

    for (const std::uint8_t height : {0, 1, 3, 5}) {
        Pair p = linkedPair();
        GameContext& slave = p.slave;
        for (std::size_t row = 8; row < 18; ++row) {
            for (std::size_t col = 0; col < kCols; ++col) slave.field.fieldCell(row, col) = 0x11;
        }
        slave.multiplayer.luigiStartHeight = height;
        slave.link.bulk                    = BulkStep::BOARD;

        sys::onBoardArrived(slave, block);
        EXPECT_EQ(slave.link.bulk, BulkStep::SYNC_LIST);

        const std::size_t top = 18 - 2 * std::size_t{height};
        for (std::size_t row = 8; row < top; ++row) {
            for (std::size_t col = 0; col < kCols; ++col) {
                EXPECT_EQ(slave.field.board[row][kOrigin + col], kSpace) << int{height} << " row " << row;
            }
        }
        for (std::size_t r = 0; r < 10; ++r) {
            for (std::size_t col = 0; col < kCols; ++col) {
                EXPECT_EQ(slave.field.board[top + r][kOrigin + col], block.cells[r * kCols + col])
                    << int{height} << " row " << top + r;
            }
        }

        slave.link.bulk                        = BulkStep::SYNC_DONE;
        slave.multiplayer.transferCompleted    = 1;
        slave.multiplayer.rx                   = kirpich::kSerialBulkDone;
        slave.flow.gameState                   = GameState::INIT_2P_GAME_2;
        sys::twoPlayerBulkTransfer(slave);
        for (std::size_t col = 0; col < kCols; ++col) {
            EXPECT_EQ(slave.field.board[18][kOrigin + col], 0x80);
        }
    }
}

// Both sides play the master's fill: at equal heights the fields are the same, and otherwise the
// slave's shows the same block raised or lowered by the difference.
TEST(TwoPlayerSetup, TheMasterAndSlaveHoldTheSameFieldAfterTheTransfer) {
    Pair same = pairAtBulkTransfer(3, 3);
    runBulkTransfer(same);
    for (std::size_t row = 0; row < kirpich::kPlayingFieldRows; ++row) {
        EXPECT_EQ(same.slave.field.board[row], same.master.field.board[row]) << row;
    }

    Pair apart = pairAtBulkTransfer(2, 4);
    runBulkTransfer(apart);
    for (std::size_t r = 0; r < 4; ++r) {
        EXPECT_EQ(apart.slave.field.board[10 + r], apart.master.field.board[14 + r]) << r;
    }
}

// GameState_1C at the reveal's fifth step (tetris.asm:1635-1667).
TEST(TwoPlayerSetup, TheGaugeAndTheHoleArePreparedAtStepFive) {
    Pair p = linkedPair();
    GameContext& game = p.master;
    game.field.attackRow.fill(kirpich::kAttackRowBrickTile);
    game.engine.pieceList[255] = Piece{0x0C};
    game.flow.wipeCounter      = 4;
    sys::prepareTwoPlayerRound(game);
    EXPECT_EQ(game.multiplayer.sendPending, 0) << "only the fifth step prepares";

    game.flow.wipeCounter = 5;
    sys::prepareTwoPlayerRound(game);

    OamEntry gauge;
    gauge.y        = 0xF0;
    gauge.x        = 0x10;
    gauge.tile     = 0xB6;
    gauge.behindBg = true;
    for (std::size_t i = 12; i < 30; ++i) {
        EXPECT_EQ(game.engine.oam[i], gauge) << i;
    }
    EXPECT_EQ(game.engine.oam[11], OamEntry{});
    EXPECT_EQ(game.engine.oam[30], OamEntry{});
    const std::size_t hole = sys::attackRowHoleColumn(0x0C);
    EXPECT_EQ(hole, 1u);
    for (std::size_t col = 0; col < kCols; ++col) {
        EXPECT_EQ(game.field.attackRow[col], col == hole ? kSpace : kirpich::kAttackRowBrickTile);
    }
    EXPECT_EQ(game.multiplayer.sendPending, 3);
    EXPECT_EQ(game.flow.gameState, GameState{});
}

// The hole's count (tetris.asm:1651-1661).
TEST(TwoPlayerSetup, TheHoleColumnWrapsEveryTen) {
    EXPECT_EQ(sys::attackRowHoleColumn(1), 0u);
    EXPECT_EQ(sys::attackRowHoleColumn(10), 9u);
    EXPECT_EQ(sys::attackRowHoleColumn(11), 0u);
    EXPECT_EQ(sys::attackRowHoleColumn(0), 5u);
    EXPECT_EQ(sys::attackRowHoleColumn(255), 4u);
}

// GameState_1C at the reveal's end (tetris.asm:1615-1633): the barrier, then the round.
TEST(TwoPlayerSetup, TheRoundWaitsAtTheBarrierThenStarts) {
    Pair p = linkedPair();
    for (GameContext* g : {&p.master, &p.slave}) {
        g->flow.gameState              = GameState::PREPARE_GARBAGE;
        g->flow.musicType              = MusicType::MUSIC_A;
        g->multiplayer.protocolState   = SerialState::ACKNOWLEDGE;
        g->multiplayer.subsequentRound = true;
    }
    p.master.multiplayer.sendPending = 3;  // the fifth step's request
    p.master.engine.hidePreviewPiece = true;

    const auto prepare = [](GameContext& g) {
        if (g.flow.gameState == GameState::PREPARE_GARBAGE) sys::prepareTwoPlayerRound(g);
    };
    step(p, prepare, prepare);
    EXPECT_EQ(p.master.flow.gameState, GameState::PREPARE_GARBAGE);
    EXPECT_EQ(p.slave.flow.gameState, GameState::PREPARE_GARBAGE);
    for (int i = 0; i < 10; ++i) step(p, prepare, prepare);

    for (GameContext* g : {&p.master, &p.slave}) {
        EXPECT_EQ(g->flow.gameState, GameState::TWO_PLAYER_GAME);
        EXPECT_EQ(g->multiplayer.protocolState, SerialState::EXCHANGE);
        EXPECT_FALSE(g->multiplayer.subsequentRound);
        EXPECT_EQ(g->audioCues.music, kirpich::MusicId::TYPE_A);
    }
    EXPECT_TRUE(p.master.spriteRenderer.slots[kirpich::kPreviewPieceSlot].hidden);
    EXPECT_FALSE(p.slave.spriteRenderer.slots[kirpich::kPreviewPieceSlot].hidden);
}

// The installer binds each of the seven states to its handler, and the countdown to GET_READY; each goes on
// to the state after it.
TEST(TwoPlayerSetup, TheInstallerFillsTheEightSlots) {
    sys::GameStateDispatcher dispatcher;
    sys::installTwoPlayerSetupHandlers(dispatcher, wiring());

    const auto run = [&dispatcher](GameContext game, GameState state) {
        game.flow.gameState = state;
        dispatcher.tick(game, retropp::ActionSet{});
        return game;
    };

    Pair p = linkedPair();
    EXPECT_EQ(run(p.slave, GameState::INIT_2P_MUSIC_SELECTION).flow.gameState, GameState::SELECT_2P_MUSIC);

    GameContext music = p.slave;
    music.multiplayer.transferCompleted = 1;
    music.multiplayer.rx                = kirpich::kSerialMusicChosen;
    EXPECT_EQ(run(music, GameState::SELECT_2P_MUSIC).flow.gameState, GameState::INIT_2P_DIFFICULTY);

    EXPECT_EQ(run(p.master, GameState::INIT_2P_DIFFICULTY).flow.gameState, GameState::SELECT_2P_HEIGHT);

    GameContext height = p.slave;
    height.multiplayer.transferCompleted = 1;
    height.multiplayer.rx                = kirpich::kSerialStartGame;
    EXPECT_EQ(run(height, GameState::SELECT_2P_HEIGHT).flow.gameState, GameState::INIT_2P_GAME);

    EXPECT_EQ(run(p.slave, GameState::INIT_2P_GAME).flow.gameState, GameState::GET_READY);

    GameContext counted = p.slave;
    counted.getReady    = kirpich::GetReadyState{.count = 1, .ticks = sys::kGetReadyCountTicks - 1};
    EXPECT_EQ(run(counted, GameState::GET_READY).flow.gameState, GameState::INIT_2P_GAME_2);

    EXPECT_EQ(run(p.slave, GameState::INIT_2P_GAME_2).link.bulk, BulkStep::SYNC_BOARD);

    GameContext prepare = p.slave;
    prepare.flow.wipeCounter = 5;
    EXPECT_EQ(run(prepare, GameState::PREPARE_GARBAGE).multiplayer.sendPending, 3);
}

// GameState_2A writes what it says and nothing else: the shared config body's effects, then its own.
TEST(TwoPlayerSetup, TheHandlersTouchNoOtherState) {
    Pair p = linkedPair();
    GameContext before = p.slave;
    before.multiplayer.sendPending       = 5;
    before.multiplayer.tx                = 9;
    before.multiplayer.rx                = 0x1D;
    before.multiplayer.garbageRowsToSend = 2;
    before.multiplayer.ourWins           = 3;
    before.multiplayer.marioStartHeight  = 4;
    before.link.staged                   = 0x55;
    before.flow.wipeCounter              = 4;
    before.flow.lines                    = 12;

    GameContext actual = before;
    sys::initTwoPlayerMusicSelection(actual);

    GameContext expected = before;
    sys::loadConfigScreenBody(expected);
    expected.spriteRenderer.slots[1].hidden = true;
    sys::renderCursors(expected);
    expected.multiplayer.protocolState       = SerialState::ACKNOWLEDGE;
    expected.multiplayer.sendPending         = 0;
    expected.multiplayer.tx                  = 0;
    expected.multiplayer.garbageRowsToSend   = 0;
    expected.link.staged                     = 0;
    expected.flow.wipeCounter                = 0;
    expected.audioCues.resetRequested        = true;
    expected.flow.gameState                  = GameState::SELECT_2P_MUSIC;

    EXPECT_EQ(actual, expected);
    EXPECT_EQ(actual.multiplayer.rx, 0x1D);
    EXPECT_EQ(actual.multiplayer.ourWins, 3);
    EXPECT_EQ(actual.flow.lines, 12);
}

// ── The mouse (systems/menu_screens.h § The mouse) ────────────────────────────────────────────────

namespace {

// A left click on the cell a cursor stands on at `at`: an object stored at (x, y) draws its top-left
// corner at (x - 8, y - 16).
void clickOn(GameContext& game, kirpich::SpriteCoordinate at) {
    game.joypad.pointer = {.cursor = {at.x - 8 + 2, at.y - 16 + 2}, .onScreen = true, .moved = true,
                           .clicked = true};
}

}  // namespace

// The music screen is the master's: a click on another choice moves its cursor there and switches the
// music; a click on the choice the cursor is on confirms it, as A and Start do. The slave takes no click,
// and the right button does nothing on either.
TEST(TwoPlayerSetup, TheMastersMusicTakesTheMouse) {
    Pair p = linkedPair();
    sys::initTwoPlayerMusicSelection(p.master);
    sys::initTwoPlayerMusicSelection(p.slave);
    p.master.flow.musicType = MusicType::MUSIC_A;
    p.master.audioCues      = {};

    clickOn(p.master, kirpich::kMusicTypeSpriteCoordinates[1]);
    sys::selectTwoPlayerMusic(p.master);
    EXPECT_EQ(p.master.flow.musicType, MusicType::MUSIC_B);
    EXPECT_EQ(p.master.audioCues.music, kirpich::MusicId::TYPE_B);
    EXPECT_NE(p.master.multiplayer.tx, kirpich::kSerialMusicChosen);

    clickOn(p.master, kirpich::kMusicTypeSpriteCoordinates[1]);
    sys::selectTwoPlayerMusic(p.master);
    EXPECT_EQ(p.master.multiplayer.tx, kirpich::kSerialMusicChosen);

    p.slave.flow.musicType = MusicType::MUSIC_A;
    clickOn(p.slave, kirpich::kMusicTypeSpriteCoordinates[3]);
    sys::selectTwoPlayerMusic(p.slave);
    EXPECT_EQ(p.slave.flow.musicType, MusicType::MUSIC_A);

    for (GameContext* g : {&p.master, &p.slave}) {
        const GameState before = g->flow.gameState;
        g->joypad.pointer = {.cursor = {80, 72}, .onScreen = true, .rightClicked = true};
        sys::selectTwoPlayerMusic(*g);
        EXPECT_EQ(g->flow.gameState, before);
    }
}

// On the height screen each copy clicks its own cursor's heights: the master's moves Mario's cursor and,
// on the height it is on, sends the start code as Start does; the slave's moves Luigi's and starts
// nothing. The other side's heights are not a copy's to click.
TEST(TwoPlayerSetup, EachSideClicksItsOwnHeight) {
    Pair p = linkedPair();
    sys::initTwoPlayerDifficulty(p.master, wiring());
    sys::initTwoPlayerDifficulty(p.slave, wiring());
    for (GameContext* g : {&p.master, &p.slave}) g->flow.timer1 = 5;
    p.master.multiplayer.marioStartHeight = 0;
    p.slave.multiplayer.luigiStartHeight  = 0;
    p.master.audioCues = {};

    clickOn(p.master, kirpich::kMarioStartHeightCursorCoordinates[4]);
    sys::selectTwoPlayerHeight(p.master, wiring());
    EXPECT_EQ(p.master.multiplayer.marioStartHeight, 4);
    EXPECT_EQ(p.master.audioCues.square, SquareSfxId::TINK);
    EXPECT_EQ(p.master.spriteRenderer.slots[0].x, kirpich::kMarioStartHeightCursorCoordinates[4].x);
    EXPECT_NE(p.master.multiplayer.tx, kirpich::kSerialStartGame);

    clickOn(p.master, kirpich::kLuigiStartHeightCursorCoordinates[2]);
    sys::selectTwoPlayerHeight(p.master, wiring());
    EXPECT_EQ(p.master.multiplayer.marioStartHeight, 4);
    EXPECT_EQ(p.master.multiplayer.luigiStartHeight, 0);

    clickOn(p.master, kirpich::kMarioStartHeightCursorCoordinates[4]);
    sys::selectTwoPlayerHeight(p.master, wiring());
    EXPECT_EQ(p.master.multiplayer.tx, kirpich::kSerialStartGame);

    clickOn(p.slave, kirpich::kLuigiStartHeightCursorCoordinates[5]);
    sys::selectTwoPlayerHeight(p.slave, wiring());
    EXPECT_EQ(p.slave.multiplayer.luigiStartHeight, 5);
    EXPECT_EQ(p.slave.spriteRenderer.slots[1].x, kirpich::kLuigiStartHeightCursorCoordinates[5].x);

    const std::uint8_t sent = p.slave.multiplayer.tx;
    clickOn(p.slave, kirpich::kLuigiStartHeightCursorCoordinates[5]);
    sys::selectTwoPlayerHeight(p.slave, wiring());
    EXPECT_EQ(p.slave.multiplayer.tx, sent);
    EXPECT_EQ(p.slave.flow.gameState, GameState::SELECT_2P_HEIGHT);

    clickOn(p.slave, kirpich::kMarioStartHeightCursorCoordinates[1]);
    sys::selectTwoPlayerHeight(p.slave, wiring());
    EXPECT_EQ(p.slave.multiplayer.marioStartHeight, 0);
}
