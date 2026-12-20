// The end of a two-player round and of the match - GameState_1B, 1D, 1E, 20, 21 and 1F - against
// docs/contracts/serial-multiplayer-state.md and the tetris.asm lines named there: the round-end
// barrier, the victory and defeat screens, their stamps and animations, and the rematch.
//
// Device-free: a master and a slave GameContext stand for the two Game Boys (two_player_test_support.h).

#include <gtest/gtest.h>

#include <cstdint>

#include <kirpich/action.h>
#include <kirpich/game_state.h>
#include <kirpich/serial_code.h>
#include <kirpich/serial_role.h>
#include <kirpich/serial_state.h>
#include <kirpich/sprite_id.h>

#include "data/misc.h"
#include "data/music.h"
#include "data/sfx.h"
#include "data/tilemaps.h"
#include "render/screens/room/room_screens.h"
#include "state/display_state.h"
#include "systems/game_context.h"
#include "systems/game_state_dispatcher.h"
#include "systems/two_player_victory.h"
#include "two_player_test_support.h"

namespace {

using kirpich::Action;
using kirpich::GameState;
using kirpich::MusicId;
using kirpich::RoundOutcome;
using kirpich::SerialRole;
using kirpich::SpriteId;
using kirpich::systems::GameContext;
namespace sys = kirpich::systems;
using namespace two_player_test;

constexpr auto kLinesDone = static_cast<std::uint8_t>(RoundOutcome::WE_LOST);  // $77 on the wire
constexpr auto kToppedOut = static_cast<std::uint8_t>(RoundOutcome::WE_WON);   // $AA on the wire

// One side whose round has ended, its timer run out.
GameContext roundOver(SerialRole role, RoundOutcome outcome) {
    GameContext game;
    game.multiplayer.role          = role;
    game.multiplayer.isMultiplayer = true;
    game.multiplayer.roundOutcome  = outcome;
    game.flow.gameState            = GameState::TWO_PLAYER_END_JINGLE;
    return game;
}

// One side about to draw its result screen.
GameContext atResult(SerialRole role, std::uint8_t ourWins, std::uint8_t theirWins, bool won) {
    GameContext game;
    game.multiplayer.role          = role;
    game.multiplayer.isMultiplayer = true;
    game.multiplayer.ourWins       = ourWins;
    game.multiplayer.theirWins     = theirWins;
    game.flow.gameState = won ? GameState::INIT_2P_VICTORY : GameState::INIT_2P_DEFEAT;
    game.flow.timer1    = 0;
    return game;
}

// A result screen that has been drawn, its first beat due.
GameContext onScreen(SerialRole role, std::uint8_t ourWins, std::uint8_t theirWins, bool won) {
    GameContext game = atResult(role, ourWins, theirWins, won);
    if (won) {
        sys::initTwoPlayerVictory(game);
    } else {
        sys::initTwoPlayerDefeat(game);
    }
    game.flow.timer1          = 0;
    game.flow.timer2          = 1;  // no cry this frame
    game.flow.coarseCountdown = 29;
    return game;
}

// Run both sides through a barrier handler until each has left `state`, as the cable would carry it.
void throughBarrier(Pair& p, GameState state, void (*handler)(GameContext&)) {
    p.master.multiplayer.transferCompleted = 1;  // the round's last transfer, still flagged
    for (int tick = 0; tick < 20; ++tick) {
        const bool masterIn = p.master.flow.gameState == state;
        const bool slaveIn  = p.slave.flow.gameState == state;
        if (!masterIn && !slaveIn) return;
        step(p, masterIn ? handler : nullptr, slaveIn ? handler : nullptr);
    }
}

std::uint8_t at(const GameContext& game, std::size_t row, std::size_t col) {
    return game.display.map[row][col];
}

// How many stamps of `base` stand along `row` from column 7.
int stampsAlong(const GameContext& game, std::size_t row, std::uint8_t base) {
    int count = 0;
    for (std::size_t col = 7; col + 1 < 20; col += 3) {
        if (at(game, row, col) == base && at(game, row, col + 1) == base + 1 &&
            at(game, row + 1, col) == base + 2 && at(game, row + 1, col + 1) == base + 3) {
            ++count;
        }
    }
    return count;
}

}  // namespace

// GameState_1B (tetris.asm:1962-1965): nothing until timer1 has run out.
TEST(TwoPlayerVictory, TheRoundEndWaitsForItsTimer) {
    GameContext game = roundOver(SerialRole::MASTER, RoundOutcome::WE_WON);
    game.flow.timer1 = 3;
    const GameContext before = game;
    sys::twoPlayerRoundEnd(game);
    EXPECT_EQ(game, before);
}

// GameState_1B (tetris.asm:1970-1986): a round both sides ended the same way does not count.
TEST(TwoPlayerVictory, TheSimultaneousEndIsCaughtBothWays) {
    struct Case {
        RoundOutcome  outcome;
        std::uint8_t  rx;
        bool          drawn;
    };
    for (const Case c : {Case{RoundOutcome::WE_LOST, kToppedOut, true},
                         Case{RoundOutcome::WE_WON, kLinesDone, true},
                         Case{RoundOutcome::WE_WON, kToppedOut, false},
                         Case{RoundOutcome::WE_LOST, kLinesDone, false}}) {
        GameContext game    = roundOver(SerialRole::SLAVE, c.outcome);
        game.multiplayer.rx = c.rx;
        sys::twoPlayerRoundEnd(game);
        EXPECT_EQ(game.multiplayer.winDoesNotCount, c.drawn)
            << "outcome " << static_cast<int>(c.outcome) << ", read " << static_cast<int>(c.rx);
        EXPECT_EQ(game.multiplayer.protocolState, kirpich::SerialState::ACKNOWLEDGE);
    }
}

// GameState_1B (tetris.asm:1987-2004): both sides held at the barrier, then each to its screen.
TEST(TwoPlayerVictory, TheBarrierSendsEachSideToItsScreen) {
    Pair p;
    p.master = roundOver(SerialRole::MASTER, RoundOutcome::WE_WON);
    p.slave  = roundOver(SerialRole::SLAVE, RoundOutcome::WE_LOST);
    p.master.flow.wipeCounter = 3;
    p.slave.flow.wipeCounter  = 3;

    sys::twoPlayerRoundEnd(p.slave);
    EXPECT_EQ(p.slave.flow.gameState, GameState::TWO_PLAYER_END_JINGLE) << "held until both cross";

    throughBarrier(p, GameState::TWO_PLAYER_END_JINGLE, sys::twoPlayerRoundEnd);
    EXPECT_EQ(p.master.flow.gameState, GameState::INIT_2P_VICTORY);
    EXPECT_EQ(p.slave.flow.gameState, GameState::INIT_2P_DEFEAT);
    for (const GameContext* g : {&p.master, &p.slave}) {
        EXPECT_EQ(g->flow.wipeCounter, 0);
        EXPECT_EQ(g->flow.timer1, 40);
        EXPECT_EQ(g->flow.coarseCountdown, 29);
    }
}

// GameState_1D (tetris.asm:2007-2047): the tally, the winner's sprites, the round music.
TEST(TwoPlayerVictory, TheVictoryInitRaisesTheTallyAndLoadsTheWinner) {
    GameContext master = atResult(SerialRole::MASTER, 1, 2, true);
    sys::initTwoPlayerVictory(master);
    EXPECT_EQ(master.multiplayer.ourWins, 2);
    EXPECT_EQ(master.multiplayer.theirWins, 2);
    EXPECT_EQ(master.spriteRenderer.slots[0].spriteId, SpriteId::JUMPING_LARGE_MARIO_1);
    EXPECT_EQ(master.spriteRenderer.slots[2].spriteId, SpriteId::CRYING_SMALL_LUIGI_1);
    EXPECT_FALSE(master.spriteRenderer.slots[2].hidden);
    EXPECT_EQ(master.audioCues.music, MusicId::ROUND_OVER);
    EXPECT_EQ(master.flow.gameState, GameState::TWO_PLAYER_VICTORY);
    EXPECT_EQ(master.flow.timer1, 25);

    GameContext slave = atResult(SerialRole::SLAVE, 0, 0, true);
    sys::initTwoPlayerVictory(slave);
    EXPECT_EQ(slave.spriteRenderer.slots[0].spriteId, SpriteId::JUMPING_LARGE_LUIGI_1);
    EXPECT_EQ(slave.spriteRenderer.slots[2].spriteId, SpriteId::CRYING_SMALL_MARIO_1);

    GameContext waiting = atResult(SerialRole::MASTER, 1, 2, true);
    waiting.flow.timer1 = 4;
    const GameContext before = waiting;
    sys::initTwoPlayerVictory(waiting);
    EXPECT_EQ(waiting, before);
}

// GameState_1E (tetris.asm:2163-2203): the other side's tally, the loser's two sprites.
TEST(TwoPlayerVictory, TheDefeatInitRaisesTheirTallyAndLoadsTheLoser) {
    GameContext slave = atResult(SerialRole::SLAVE, 0, 1, false);
    sys::initTwoPlayerDefeat(slave);
    EXPECT_EQ(slave.multiplayer.theirWins, 2);
    EXPECT_EQ(slave.multiplayer.ourWins, 0);
    EXPECT_EQ(slave.spriteRenderer.slots[0].spriteId, SpriteId::CRYING_LARGE_LUIGI_1);
    EXPECT_EQ(slave.spriteRenderer.slots[1].spriteId, SpriteId::JUMPING_SMALL_MARIO_1);
    EXPECT_EQ(slave.audioCues.music, MusicId::ROUND_OVER);
    EXPECT_EQ(slave.flow.gameState, GameState::TWO_PLAYER_DEFEAT);
}

// The fourth win is shown as five and plays the match music.
TEST(TwoPlayerVictory, TheFourthWinIsPromotedToFive) {
    GameContext fourth = atResult(SerialRole::MASTER, 3, 1, true);
    sys::initTwoPlayerVictory(fourth);
    EXPECT_EQ(fourth.multiplayer.ourWins, 5);
    EXPECT_EQ(fourth.audioCues.music, MusicId::MULTIPLAYER_VICTORY);

    GameContext third = atResult(SerialRole::MASTER, 2, 1, true);
    sys::initTwoPlayerVictory(third);
    EXPECT_EQ(third.multiplayer.ourWins, 3);
    EXPECT_EQ(third.audioCues.music, MusicId::ROUND_OVER);

    GameContext theirs = atResult(SerialRole::SLAVE, 1, 3, false);
    sys::initTwoPlayerDefeat(theirs);
    EXPECT_EQ(theirs.multiplayer.theirWins, 5);
    EXPECT_EQ(theirs.audioCues.music, MusicId::MULTIPLAYER_VICTORY);
}

// A round that does not count raises no tally, is not promoted, and hides the crying loser.
TEST(TwoPlayerVictory, ADrawnRoundRaisesNothing) {
    GameContext won = atResult(SerialRole::MASTER, 4, 1, true);
    won.multiplayer.winDoesNotCount = true;
    sys::initTwoPlayerVictory(won);
    EXPECT_EQ(won.multiplayer.ourWins, 4) << "neither raised nor promoted";
    EXPECT_TRUE(won.spriteRenderer.slots[2].hidden);

    GameContext lost = atResult(SerialRole::SLAVE, 1, 2, false);
    lost.multiplayer.winDoesNotCount = true;
    sys::initTwoPlayerDefeat(lost);
    EXPECT_EQ(lost.multiplayer.theirWins, 2);
    EXPECT_TRUE(lost.spriteRenderer.slots[1].hidden);
}

// DrawVictoryScreen (tetris.asm:2369-2405): the two banners, and the names swapped on the master.
TEST(TwoPlayerVictory, TheMasterSwapsTheNames) {
    GameContext master = atResult(SerialRole::MASTER, 0, 0, true);
    sys::initTwoPlayerVictory(master);
    EXPECT_EQ(master.display.sheet, kirpich::TileSheet::MULTIPLAYER_BURAN);
    for (std::size_t col = 0; col < 20; ++col) {
        // Beside the names, short of the stamps from column 7.
        if (col == 0 || col == 6) {
            EXPECT_EQ(at(master, 2, col), kirpich::kMultiplayerVictoryTopTilemap[2][col]);
            EXPECT_EQ(at(master, 16, col), kirpich::kMultiplayerVictoryBottomTilemap[4][col]);
        }
        EXPECT_EQ(at(master, 0, col), kirpich::kMultiplayerVictoryTopTilemap[0][col]);
        EXPECT_EQ(at(master, 12, col), kirpich::kMultiplayerVictoryBottomTilemap[0][col]);
        EXPECT_EQ(at(master, 8, col), 0x2F) << "between the banners, the cleared map";
    }
    for (std::size_t i = 0; i < 5; ++i) {
        EXPECT_EQ(at(master, 2, 1 + i), kirpich::kLuigiWinsText[i]);
        EXPECT_EQ(at(master, 16, 1 + i), kirpich::kMarioWinsText[i]);
    }

    GameContext slave = atResult(SerialRole::SLAVE, 0, 0, true);
    sys::initTwoPlayerVictory(slave);
    for (std::size_t i = 0; i < 5; ++i) {
        EXPECT_EQ(at(slave, 2, 1 + i), kirpich::kMarioWinsText[i]);
        EXPECT_EQ(at(slave, 16, 1 + i), kirpich::kLuigiWinsText[i]);
    }
}

// A player with a username has their plate's five cells blank for the frame to draw on, at the bottom of their
// own copy's screen and at the top of the other's; a player with none keeps the banner's letters.
TEST(TwoPlayerVictory, AUsernamesPlateIsLeftBlank) {
    const kirpich::PlayerProfile named = ownProfile("dana", false);
    for (const SerialRole role : {SerialRole::MASTER, SerialRole::SLAVE}) {
        const bool  master = role == SerialRole::MASTER;
        const auto& ours   = master ? kirpich::kMarioWinsText : kirpich::kLuigiWinsText;
        const auto& theirs = master ? kirpich::kLuigiWinsText : kirpich::kMarioWinsText;

        GameContext own = atResult(role, 0, 0, true);
        sys::initTwoPlayerVictory(own, &named);
        GameContext other = atResult(role, 0, 0, true);
        other.link.opponentProfile = standInProfile("dana", 0);
        sys::initTwoPlayerVictory(other);
        for (std::size_t i = 0; i < 5; ++i) {
            EXPECT_EQ(at(own, 16, 1 + i), 0x2F);
            EXPECT_EQ(at(own, 2, 1 + i), theirs[i]);
            EXPECT_EQ(at(other, 2, 1 + i), 0x2F);
            EXPECT_EQ(at(other, 16, 1 + i), ours[i]);
        }
        for (const GameContext* g : {&own, &other}) {
            EXPECT_EQ(at(*g, 16, 6), 0x79) << "the plate's edge";
            EXPECT_EQ(at(*g, 2, 6), 0x79);
        }
    }
}

// A name longer than the plate has the plate's top edge a row higher and both its rows blank; a shorter one's
// plate stays the banner's.
TEST(TwoPlayerVictory, ALongUsernamesPlateGrowsARow) {
    const kirpich::PlayerProfile named = ownProfile("blocky", false);
    GameContext game = atResult(SerialRole::MASTER, 0, 0, true);
    game.link.opponentProfile = standInProfile("dana", 0);
    sys::initTwoPlayerVictory(game, &named);
    const auto& top    = kirpich::kMultiplayerVictoryTopTilemap;
    const auto& bottom = kirpich::kMultiplayerVictoryBottomTilemap;
    for (std::size_t col = 1; col <= 5; ++col) {
        EXPECT_EQ(at(game, 14, col), bottom[3][col]) << "the top edge";
        EXPECT_EQ(at(game, 15, col), 0x2F);
        EXPECT_EQ(at(game, 16, col), 0x2F);
        EXPECT_EQ(at(game, 17, col), bottom[5][col]);
        EXPECT_EQ(at(game, 0, col), top[0][col]);
        EXPECT_EQ(at(game, 1, col), top[1][col]);
    }
    EXPECT_EQ(at(game, 14, 0), bottom[2][0]);
    EXPECT_EQ(at(game, 14, 6), bottom[2][6]) << "the boxes beside it";
    EXPECT_EQ(at(game, 15, 6), bottom[3][6]);
}

// A player with an icon of their own has no face stamps: their boxes stay empty for the frame to fill.
TEST(TwoPlayerVictory, AnIconsStampsAreNotWritten) {
    const kirpich::PlayerProfile own = ownProfile("dana", true);
    GameContext game = atResult(SerialRole::MASTER, 1, 2, true);
    game.link.opponentProfile             = standInProfile("eric", 0);
    game.link.opponentProfile->iconEdited = false;
    sys::initTwoPlayerVictory(game, &own);
    for (std::size_t col = 7; col <= 17; ++col) {
        EXPECT_EQ(at(game, 15, col), kirpich::kMultiplayerVictoryBottomTilemap[3][col]);
        EXPECT_EQ(at(game, 16, col), kirpich::kMultiplayerVictoryBottomTilemap[4][col]);
    }
    EXPECT_EQ(stampsAlong(game, 1, 0x93), 2) << "the other player has the face";
}

// DrawVictoryScreen (tetris.asm:2407-2479): each side's stamps, its own face on them.
TEST(TwoPlayerVictory, EachSidesStampsShowItsWins) {
    GameContext master = atResult(SerialRole::MASTER, 2, 1, true);  // three after the raise
    sys::initTwoPlayerVictory(master);
    EXPECT_EQ(stampsAlong(master, 15, 0x8F), 3);
    EXPECT_EQ(stampsAlong(master, 1, 0x93), 1);

    GameContext slave = atResult(SerialRole::SLAVE, 0, 0, false);  // their one after the raise
    sys::initTwoPlayerDefeat(slave);
    EXPECT_EQ(stampsAlong(slave, 15, 0x93), 0);
    EXPECT_EQ(stampsAlong(slave, 1, 0x8F), 1);
}

// DrawVictoryScreen (tetris.asm:2416-2427) and PrintUnderlinedText: at five, NAME WINS! underlined and
// four stamps.
TEST(TwoPlayerVictory, AWonMatchSaysWhoWon) {
    GameContext master = atResult(SerialRole::MASTER, 3, 2, true);
    sys::initTwoPlayerVictory(master);
    for (std::size_t i = 0; i < kirpich::kMarioWinsText.size(); ++i) {
        EXPECT_EQ(at(master, 5, 5 + i), kirpich::kMarioWinsText[i]);
        EXPECT_EQ(at(master, 6, 5 + i), 0xB6) << "the underline";
    }
    EXPECT_EQ(stampsAlong(master, 15, 0x8F), 4);
    EXPECT_EQ(stampsAlong(master, 1, 0x93), 2);

    GameContext slave = atResult(SerialRole::SLAVE, 1, 3, false);
    sys::initTwoPlayerDefeat(slave);
    for (std::size_t i = 0; i < kirpich::kMarioWinsText.size(); ++i) {
        EXPECT_EQ(at(slave, 5, 5 + i), kirpich::kMarioWinsText[i]) << "the slave's opponent is Mario";
    }
    EXPECT_EQ(stampsAlong(slave, 1, 0x8F), 4);
}

// A won match's line for a player with a username: blank cells the width of the name, then WINS! after its
// space, and the underline under the whole of it - whichever side won.
TEST(TwoPlayerVictory, AWonMatchLeavesRoomForAUsername) {
    const auto check = [](const GameContext& game, std::size_t nameLength) {
        for (std::size_t i = 0; i < nameLength; ++i) EXPECT_EQ(at(game, 5, 5 + i), 0x2F);
        for (std::size_t i = 0; i < 6; ++i) {
            EXPECT_EQ(at(game, 5, 5 + nameLength + i), kirpich::kMarioWinsText[5 + i]);
        }
        for (std::size_t i = 0; i < nameLength + 6; ++i) EXPECT_EQ(at(game, 6, 5 + i), 0xB6);
        EXPECT_EQ(at(game, 5, 4), 0x2F);
        EXPECT_EQ(at(game, 6, 4), 0x2F);
        EXPECT_EQ(at(game, 5, 5 + nameLength + 6), 0x2F);
        EXPECT_EQ(at(game, 6, 5 + nameLength + 6), 0x2F);
    };
    const kirpich::PlayerProfile named = ownProfile("blockman", false);
    GameContext won = atResult(SerialRole::MASTER, 3, 2, true);
    sys::initTwoPlayerVictory(won, &named);
    check(won, 8);

    GameContext lost = atResult(SerialRole::MASTER, 1, 3, false);
    lost.link.opponentProfile = standInProfile("al", 0);
    sys::initTwoPlayerDefeat(lost, &named);
    check(lost, 2);
}

// DrawVictoryScreen ends by clearing the objects; only the screen's own sprites are drawn after it.
TEST(TwoPlayerVictory, TheScreenClearsTheObjects) {
    GameContext game = atResult(SerialRole::MASTER, 0, 0, true);
    for (auto& entry : game.engine.oam) entry.y = 0x55;
    sys::initTwoPlayerVictory(game);
    for (std::size_t i = 24; i < 40; ++i) EXPECT_EQ(game.engine.oam[i].y, 0) << "object " << i;
}

// GameState_20 (tetris.asm:2049-2066, :2085-2089): the master's Start leaves and sends the start code.
TEST(TwoPlayerVictory, TheMastersStartLeaves) {
    GameContext game = onScreen(SerialRole::MASTER, 1, 0, true);
    press(game, {Action::Start});
    sys::twoPlayerVictoryScreen(game);
    EXPECT_EQ(game.flow.gameState, GameState::INIT_2P_GAME_3);
    EXPECT_EQ(game.multiplayer.tx, kirpich::kSerialStartGame);
    EXPECT_EQ(game.multiplayer.sendPending, kirpich::kSerialStartGame);
    EXPECT_EQ(game.multiplayer.transferCompleted, static_cast<std::uint8_t>(GameState::INIT_2P_GAME_3))
        << "the state byte, where a clear was meant";
    EXPECT_EQ(game.flow.coarseCountdown, 29) << "no beat on the frame it leaves";
}

// At a tally of five the master's screen leaves by itself when the beats run out, not on Start.
TEST(TwoPlayerVictory, AWonMatchLeavesWhenItsBeatsRunOut) {
    GameContext game = onScreen(SerialRole::MASTER, 4, 0, true);
    ASSERT_EQ(game.multiplayer.ourWins, 5);
    game.flow.coarseCountdown = 3;
    press(game, {Action::Start});
    sys::twoPlayerVictoryScreen(game);
    EXPECT_EQ(game.flow.gameState, GameState::TWO_PLAYER_VICTORY) << "Start does not leave at five";

    game.flow.coarseCountdown = 0;
    release(game);
    sys::twoPlayerVictoryScreen(game);
    EXPECT_EQ(game.flow.gameState, GameState::INIT_2P_GAME_3);
    EXPECT_EQ(game.multiplayer.sendPending, kirpich::kSerialStartGame);
}

// GameState_20, the slave (tetris.asm:2076-2078): it leaves on the start code, sending nothing.
TEST(TwoPlayerVictory, TheSlaveLeavesOnTheStartCode) {
    GameContext game = onScreen(SerialRole::SLAVE, 1, 0, true);
    press(game, {Action::Start});
    sys::twoPlayerVictoryScreen(game);
    EXPECT_EQ(game.flow.gameState, GameState::TWO_PLAYER_VICTORY) << "the slave's Start does nothing";

    game.multiplayer.rx = kirpich::kSerialStartGame;
    sys::twoPlayerVictoryScreen(game);
    EXPECT_EQ(game.flow.gameState, GameState::INIT_2P_GAME_3);
    EXPECT_EQ(game.multiplayer.sendPending, 0);
}

// AnimateVictoryScreen (tetris.asm:2091-2115): a beat every 25 frames; the big winner's halves move
// together; PUSH START on the high half, on the master, below five.
TEST(TwoPlayerVictory, TheWinnerJumpsOnTheBeat) {
    GameContext game = onScreen(SerialRole::MASTER, 0, 0, true);
    const SpriteId first = game.spriteRenderer.slots[0].spriteId;

    sys::twoPlayerVictoryScreen(game);
    EXPECT_EQ(game.flow.coarseCountdown, 28);
    EXPECT_EQ(game.flow.timer1, 25);
    EXPECT_EQ(game.spriteRenderer.slots[0].y, 0x50);
    EXPECT_EQ(game.spriteRenderer.slots[1].y, 0x50);
    EXPECT_NE(game.spriteRenderer.slots[0].spriteId, first);
    EXPECT_EQ(game.spriteRenderer.slots[1].spriteId, game.spriteRenderer.slots[0].spriteId);
    EXPECT_EQ(game.engine.oam[24].y, 0) << "PUSH START hidden on the low half";

    sys::twoPlayerVictoryScreen(game);
    EXPECT_EQ(game.flow.coarseCountdown, 28) << "no beat while timer1 runs";

    game.flow.timer1 = 0;
    sys::twoPlayerVictoryScreen(game);
    EXPECT_EQ(game.spriteRenderer.slots[0].y, 0x60);
    EXPECT_EQ(game.spriteRenderer.slots[0].spriteId, first);
    for (std::size_t i = 0; i < kirpich::kPushStartObjects.size(); ++i) {
        EXPECT_EQ(game.engine.oam[24 + i].y, kirpich::kPushStartObjects[i].y);
        EXPECT_EQ(game.engine.oam[24 + i].tile, kirpich::kPushStartObjects[i].tile);
    }

    GameContext slave = onScreen(SerialRole::SLAVE, 0, 0, true);
    sys::twoPlayerVictoryScreen(slave);
    slave.flow.timer1 = 0;
    sys::twoPlayerVictoryScreen(slave);
    EXPECT_EQ(slave.spriteRenderer.slots[0].y, 0x60);
    EXPECT_EQ(slave.engine.oam[24].y, 0) << "only the master shows PUSH START";

    GameContext won = onScreen(SerialRole::MASTER, 4, 0, true);
    won.flow.coarseCountdown = 20;
    sys::twoPlayerVictoryScreen(won);
    won.flow.timer1 = 0;
    sys::twoPlayerVictoryScreen(won);
    EXPECT_EQ(won.engine.oam[24].y, 0) << "not once the match is won";
}

// .animateLoserCry (tetris.asm:2150-2160): the loser cries every 15 frames.
TEST(TwoPlayerVictory, TheLoserCriesEveryFifteenFrames) {
    GameContext game = onScreen(SerialRole::MASTER, 0, 0, true);
    game.flow.timer1 = 10;
    const SpriteId first = game.spriteRenderer.slots[2].spriteId;
    sys::twoPlayerVictoryScreen(game);
    EXPECT_EQ(game.spriteRenderer.slots[2].spriteId, first) << "timer2 still running";

    game.flow.timer2 = 0;
    sys::twoPlayerVictoryScreen(game);
    EXPECT_EQ(game.spriteRenderer.slots[2].spriteId,
              static_cast<SpriteId>(static_cast<std::uint8_t>(first) ^ 1));
    EXPECT_EQ(game.flow.timer2, 15);
}

// .animateSmallLoser at five (tetris.asm:2117-2148): the loser sinks, becomes smoke, and goes.
TEST(TwoPlayerVictory, AtFiveTheSmallLoserSinksIntoSmoke) {
    GameContext game = onScreen(SerialRole::SLAVE, 4, 0, true);
    ASSERT_EQ(game.multiplayer.ourWins, 5);
    game.flow.timer1          = 10;
    game.flow.coarseCountdown = 7;
    kirpich::SpriteSlot& loser = game.spriteRenderer.slots[2];
    ASSERT_EQ(loser.y, 0x68);

    for (int frame = 0; frame < 5; ++frame) sys::twoPlayerVictoryScreen(game);
    EXPECT_EQ(loser.y, 0x72);
    sys::twoPlayerVictoryScreen(game);
    EXPECT_EQ(loser.y, 0x69);
    EXPECT_EQ(loser.spriteId, SpriteId::VICTORY_CRASH_SMOKE_SMALL);
    EXPECT_EQ(game.audioCues.square, kirpich::SquareSfxId::LINE_CLEAR);
    sys::twoPlayerVictoryScreen(game);
    EXPECT_EQ(loser.y, 0x69) << "the smoke stays where it landed";

    game.flow.coarseCountdown = 6;
    sys::twoPlayerVictoryScreen(game);
    EXPECT_TRUE(loser.hidden);
}

// AnimateDefeatScreen (tetris.asm:2248-2318): the small winner jumps; at five the big loser sinks out
// of sight, and smoke stands where it went.
TEST(TwoPlayerVictory, TheDefeatScreenAnimates) {
    GameContext game = onScreen(SerialRole::MASTER, 0, 0, false);
    sys::twoPlayerDefeatScreen(game);
    EXPECT_EQ(game.spriteRenderer.slots[1].y, 0x60);
    EXPECT_EQ(game.engine.oam[24].y, 0);
    game.flow.timer1 = 0;
    sys::twoPlayerDefeatScreen(game);
    EXPECT_EQ(game.spriteRenderer.slots[1].y, 0x68);
    EXPECT_EQ(game.engine.oam[24].y, kirpich::kPushStartObjects[0].y);

    GameContext lost = onScreen(SerialRole::SLAVE, 0, 4, false);
    ASSERT_EQ(lost.multiplayer.theirWins, 5);
    kirpich::SpriteSlot& loser = lost.spriteRenderer.slots[0];
    lost.flow.timer1          = 10;
    lost.flow.coarseCountdown = 7;
    ASSERT_EQ(loser.y, 0x60);
    for (int frame = 0; frame < 4; ++frame) sys::twoPlayerDefeatScreen(lost);
    EXPECT_EQ(loser.y, 0x70);
    EXPECT_FALSE(loser.hidden);
    sys::twoPlayerDefeatScreen(lost);
    sys::twoPlayerDefeatScreen(lost);
    EXPECT_TRUE(loser.hidden) << "sunk below the ground";

    lost.flow.coarseCountdown = 6;
    sys::twoPlayerDefeatScreen(lost);
    EXPECT_FALSE(loser.hidden);
    EXPECT_EQ(loser.y, 0x61);
    EXPECT_EQ(loser.spriteId, SpriteId::VICTORY_CRASH_SMOKE_LARGE);
    EXPECT_EQ(lost.audioCues.square, kirpich::SquareSfxId::LINE_CLEAR);

    lost.flow.coarseCountdown = 5;
    sys::twoPlayerDefeatScreen(lost);
    EXPECT_TRUE(loser.hidden);
}

// GameState_1F (tetris.asm:2635-2659): the rematch barrier, then the next round or a new match.
TEST(TwoPlayerVictory, TheRematchGoesOnOrStartsAgain) {
    GameContext waiting;
    waiting.multiplayer.role = SerialRole::MASTER;
    waiting.flow.gameState   = GameState::INIT_2P_GAME_3;
    waiting.flow.timer1      = 2;
    const GameContext before = waiting;
    sys::twoPlayerRematch(waiting);
    EXPECT_EQ(waiting, before);

    Pair p = linkedPair();
    for (GameContext* g : {&p.master, &p.slave}) {
        g->flow.gameState              = GameState::INIT_2P_GAME_3;
        g->flow.timer1                 = 0;
        g->multiplayer.protocolState   = kirpich::SerialState::ACKNOWLEDGE;  // as the round end left it
        g->multiplayer.winDoesNotCount = true;
        g->multiplayer.ourWins         = 2;
        g->multiplayer.theirWins       = 1;
        g->engine.oam[30].y            = 0x40;
    }
    sys::twoPlayerRematch(p.slave);
    EXPECT_EQ(p.slave.flow.gameState, GameState::INIT_2P_GAME_3) << "held at the barrier";
    EXPECT_FALSE(p.slave.multiplayer.winDoesNotCount);
    EXPECT_EQ(p.slave.engine.oam[30].y, 0);

    throughBarrier(p, GameState::INIT_2P_GAME_3, sys::twoPlayerRematch);
    for (const GameContext* g : {&p.master, &p.slave}) {
        EXPECT_EQ(g->flow.gameState, GameState::INIT_2P_DIFFICULTY);
        EXPECT_TRUE(g->multiplayer.subsequentRound);
        EXPECT_TRUE(g->audioCues.resetRequested);
    }

    Pair won = linkedPair();
    for (GameContext* g : {&won.master, &won.slave}) {
        g->flow.gameState            = GameState::INIT_2P_GAME_3;
        g->flow.timer1               = 0;
        g->multiplayer.protocolState = kirpich::SerialState::ACKNOWLEDGE;
        g->multiplayer.ourWins       = 5;
    }
    won.slave.multiplayer.ourWins   = 0;
    won.slave.multiplayer.theirWins = 5;
    throughBarrier(won, GameState::INIT_2P_GAME_3, sys::twoPlayerRematch);
    // A won match has its end-of-match screen. In a Host Game the protocol stays as it is, since the next match
    // is started over it.
    for (const GameContext* g : {&won.master, &won.slave}) {
        EXPECT_EQ(g->flow.gameState, GameState::ROOM_RESULT);
        EXPECT_TRUE(g->roomScreen.played);
        EXPECT_FALSE(g->roomScreen.reportOwed) << "nobody to report to";
        EXPECT_NE(g->multiplayer.role, SerialRole{});
    }
    EXPECT_TRUE(won.master.roomScreen.won);
    EXPECT_FALSE(won.slave.roomScreen.won);
}

// In a room a won match's end-of-match screen owes the host the result, and the protocol returns to boot for the
// next match's handshake, the copy still a two-player one.
TEST(TwoPlayerVictory, ARoomsMatchEndsOnTheEndOfMatchScreen) {
    Pair won = linkedPair();
    for (GameContext* g : {&won.master, &won.slave}) {
        g->flow.gameState            = GameState::INIT_2P_GAME_3;
        g->flow.timer1               = 0;
        g->multiplayer.protocolState = kirpich::SerialState::ACKNOWLEDGE;
        g->multiplayer.isMultiplayer = true;
        g->room.inRoom               = true;
    }
    won.master.multiplayer.ourWins  = 5;
    won.slave.multiplayer.theirWins = 5;
    throughBarrier(won, GameState::INIT_2P_GAME_3, sys::twoPlayerRematch);
    EXPECT_TRUE(won.master.roomScreen.won);
    EXPECT_FALSE(won.slave.roomScreen.won);
    for (GameContext* g : {&won.master, &won.slave}) {
        EXPECT_EQ(g->flow.gameState, GameState::ROOM_RESULT);
        EXPECT_TRUE(g->roomScreen.reportOwed);
        EXPECT_TRUE(g->roomScreen.protocolResetOwed) << "not before the barrier's last code has gone out";

        bool reported    = false;
        bool reportedWon = false;
        const sys::RoomWiring wiring{.report = [&](bool w) { reported = true; reportedWon = w; }};
        sys::roomResult(*g, wiring, {});
        EXPECT_TRUE(reported);
        EXPECT_EQ(reportedWon, g == &won.master);
        EXPECT_FALSE(g->roomScreen.reportOwed) << "once";
        EXPECT_EQ(g->multiplayer.role, SerialRole{});
        EXPECT_EQ(g->multiplayer.protocolState, kirpich::SerialState::HANDSHAKE);
        EXPECT_TRUE(g->multiplayer.isMultiplayer);
    }
}

// The installer binds each of the six states to its handler.
TEST(TwoPlayerVictory, TheInstallerFillsTheSixSlots) {
    sys::GameStateDispatcher dispatcher;
    sys::installTwoPlayerVictoryHandlers(dispatcher);
    const auto run = [&dispatcher](GameContext game) {
        dispatcher.tick(game, retropp::ActionSet{});
        return game;
    };

    GameContext ending = roundOver(SerialRole::SLAVE, RoundOutcome::WE_WON);
    ending.multiplayer.rx = kLinesDone;
    EXPECT_TRUE(run(ending).multiplayer.winDoesNotCount);

    EXPECT_EQ(run(atResult(SerialRole::MASTER, 0, 0, true)).flow.gameState,
              GameState::TWO_PLAYER_VICTORY);
    EXPECT_EQ(run(atResult(SerialRole::MASTER, 0, 0, false)).flow.gameState,
              GameState::TWO_PLAYER_DEFEAT);

    GameContext victory = onScreen(SerialRole::SLAVE, 0, 0, true);
    victory.multiplayer.rx = kirpich::kSerialStartGame;
    EXPECT_EQ(run(victory).flow.gameState, GameState::INIT_2P_GAME_3);
    GameContext defeat = onScreen(SerialRole::SLAVE, 0, 0, false);
    defeat.multiplayer.rx = kirpich::kSerialStartGame;
    EXPECT_EQ(run(defeat).flow.gameState, GameState::INIT_2P_GAME_3);

    GameContext rematch;
    rematch.multiplayer.role = SerialRole::SLAVE;
    rematch.flow.gameState   = GameState::INIT_2P_GAME_3;
    rematch.engine.oam[5].y  = 9;
    EXPECT_EQ(run(rematch).engine.oam[5].y, 0);
}

// A match to another number of wins: never promoted, won at the rule's tally - with the won match's music, its
// line and the leave on the beats - and played on below it.
TEST(TwoPlayerVictory, AMatchIsWonAtTheRulesTally) {
    GameContext one = atResult(SerialRole::MASTER, 0, 0, true);
    one.flow.twoPlayerRules.wins = 1;
    sys::initTwoPlayerVictory(one);
    EXPECT_EQ(one.multiplayer.ourWins, 1) << "won at one";
    EXPECT_EQ(one.audioCues.music, MusicId::MULTIPLAYER_VICTORY);
    EXPECT_EQ(at(one, 5, 5), kirpich::kMarioWinsText[0]) << "the won match's line";
    EXPECT_EQ(stampsAlong(one, 15, 0x8F), 1);

    GameContext fourth = atResult(SerialRole::MASTER, 3, 0, true);
    fourth.flow.twoPlayerRules.wins = 7;
    sys::initTwoPlayerVictory(fourth);
    EXPECT_EQ(fourth.multiplayer.ourWins, 4) << "four is not promoted in a match to seven";
    EXPECT_EQ(fourth.audioCues.music, MusicId::ROUND_OVER);
    EXPECT_NE(at(fourth, 5, 5), kirpich::kMarioWinsText[0]);

    GameContext fifth = atResult(SerialRole::MASTER, 4, 0, true);
    fifth.flow.twoPlayerRules.wins = 5;
    sys::initTwoPlayerVictory(fifth);
    EXPECT_EQ(fifth.multiplayer.ourWins, 5);
    EXPECT_EQ(fifth.audioCues.music, MusicId::MULTIPLAYER_VICTORY);

    GameContext won = atResult(SerialRole::SLAVE, 2, 6, false);
    won.flow.twoPlayerRules.wins = 7;
    sys::initTwoPlayerDefeat(won);
    EXPECT_EQ(won.multiplayer.theirWins, 7);
    EXPECT_EQ(won.audioCues.music, MusicId::MULTIPLAYER_VICTORY);

    GameContext master = atResult(SerialRole::MASTER, 6, 0, true);
    master.flow.twoPlayerRules.wins = 7;
    sys::initTwoPlayerVictory(master);
    master.flow.timer1          = 0;
    master.flow.coarseCountdown = 3;
    press(master, {Action::Start});
    sys::twoPlayerVictoryScreen(master);
    EXPECT_EQ(master.flow.gameState, GameState::TWO_PLAYER_VICTORY) << "Start does not leave a won match";
}

// Past four wins the strip holds the side's face in its first box and nothing in the rest - the tally's digits are
// the frame's - and no face before the side has won a round.
TEST(TwoPlayerVictory, PastFourWinsTheStripHoldsOneFace) {
    GameContext three = atResult(SerialRole::MASTER, 2, 0, true);
    three.flow.twoPlayerRules.wins = 7;
    sys::initTwoPlayerVictory(three);
    EXPECT_EQ(stampsAlong(three, 15, 0x8F), 1);
    EXPECT_EQ(at(three, 15, 10), at(three, 1, 13)) << "the second box is left blank";
    EXPECT_EQ(stampsAlong(three, 1, 0x93), 0) << "a side with no wins has no face";

    for (const std::uint8_t wins : {std::uint8_t{1}, std::uint8_t{2}, std::uint8_t{3}, std::uint8_t{4}}) {
        GameContext game = atResult(SerialRole::MASTER, 0, 0, true);
        game.flow.twoPlayerRules.wins = wins;
        sys::initTwoPlayerVictory(game);
        EXPECT_EQ(stampsAlong(game, 15, 0x8F), 1) << "a stamp a win, to four wins or fewer";
    }
}

// The rematch starts a new match after one won at the rule's tally, and plays on below it.
TEST(TwoPlayerVictory, TheRematchReadsTheRulesTally) {
    for (const std::uint8_t ours : {std::uint8_t{5}, std::uint8_t{7}}) {
        Pair p = linkedPair();
        for (GameContext* g : {&p.master, &p.slave}) {
            g->flow.gameState            = GameState::INIT_2P_GAME_3;
            g->flow.timer1               = 0;
            g->flow.twoPlayerRules.wins  = 7;
            g->multiplayer.protocolState = kirpich::SerialState::ACKNOWLEDGE;
            g->multiplayer.ourWins       = ours;
        }
        throughBarrier(p, GameState::INIT_2P_GAME_3, sys::twoPlayerRematch);
        EXPECT_EQ(p.master.multiplayer.subsequentRound, ours != 7) << +ours;
    }
}
