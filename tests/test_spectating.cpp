// Watching a room's match (src/systems/spectate.h) and what carries it (src/systems/link_transport.h): the
// screen a master sends and when it crosses, what a watcher keeps, the SCREEN message's shape, the master
// sending only a screen that has changed, the room's host feeding every watcher the master's screen and the
// challenger's field whichever part it plays or none, a player seated mid-match watching from where the match
// stands, and nothing of a match kept once it ends.
//
// The link moves bytes on a thread of its own, so each wait over it is bounded by a deadline.

#include <gtest/gtest.h>

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <span>
#include <thread>

#include <kirpich/game_state.h>
#include <kirpich/serial_role.h>

#include "retropp/messages.h"
#include "state/display_state.h"
#include "state/link_state.h"
#include "state/room_state.h"
#include "systems/game_context.h"
#include "systems/link_transport.h"
#include "systems/opponent_field.h"
#include "systems/spectate.h"
#include "room_test_support.h"

namespace {

namespace net = retropp::net;
namespace sys = kirpich::systems;
using kirpich::FieldFrame;
using kirpich::GameState;
using kirpich::ScreenFrame;
using kirpich::SerialRole;
using kirpich::TileSheet;
using kirpich::WatchedMatch;
using kirpich::systems::GameContext;
using room_test::drainAllUntil;
using room_test::RelayedRoom;
using room_test::RoomCopy;
using room_test::RoomOf;
using room_test::settle;

// A copy playing a two-player round as `role`, its displayed map and object buffer marked with `mark`, so two
// copies' screens and fields differ.
void playRound(GameContext& game, SerialRole role, std::uint8_t mark) {
    game.multiplayer.isMultiplayer = true;
    game.multiplayer.role          = role;
    game.flow.gameState            = GameState::TWO_PLAYER_GAME;
    game.display.sheet             = TileSheet::GAMEPLAY;
    for (std::size_t row = 0; row < kirpich::kScreenRows; ++row) {
        for (std::size_t col = 0; col < kirpich::kScreenCols; ++col) {
            game.display.map[row][col] = static_cast<std::uint8_t>(mark + row + col);
        }
    }
    for (std::size_t i = 0; i < kirpich::kScreenObjects; ++i) {
        game.engine.oam[i].y    = static_cast<std::uint8_t>(mark + i);
        game.engine.oam[i].tile = static_cast<std::uint8_t>(mark ^ i);
    }
}

}  // namespace

// ── The screen ────────────────────────────────────────────────────────────────────────────────────

// The frame is the displayed map's visible window row by row, every object's place, tile and three flags, the tile
// set, whether the round's screen is up, and the countdown's number only while the copy counts.
TEST(Spectating, TheScreenFrameIsTheWholeScreen) {
    GameContext game;
    playRound(game, SerialRole::MASTER, 0x30);
    game.display.map[0][kirpich::kScreenCols] = 0xEE;   // past the window's right edge
    game.display.map[kirpich::kScreenRows][0] = 0xEE;   // and below it
    game.engine.oam[39] = kirpich::OamEntry{.y = 9, .x = 17, .tile = 0x42, .yflip = true, .xflip = true,
                                            .palette1 = true};

    const ScreenFrame frame = sys::screenFrame(game);
    for (std::size_t row = 0; row < kirpich::kScreenRows; ++row) {
        for (std::size_t col = 0; col < kirpich::kScreenCols; ++col) {
            EXPECT_EQ(frame.cells[row * kirpich::kScreenCols + col], game.display.map[row][col]) << row << "," << col;
        }
    }
    for (const std::uint8_t cell : frame.cells) {
        EXPECT_NE(cell, 0xEE) << "nothing outside the window";
    }
    EXPECT_EQ(frame.objectY[0], 0x30);
    EXPECT_EQ(frame.objectTile[1], 0x31);
    EXPECT_EQ(frame.objectY[39], 9);
    EXPECT_EQ(frame.objectX[39], 17);
    EXPECT_EQ(frame.objectTile[39], 0x42);
    EXPECT_TRUE(frame.objectXflip[39]);
    EXPECT_TRUE(frame.objectYflip[39]);
    EXPECT_TRUE(frame.objectPalette1[39]);
    EXPECT_FALSE(frame.objectXflip[38]);
    EXPECT_EQ(frame.sheet, static_cast<std::uint8_t>(TileSheet::GAMEPLAY));
    EXPECT_TRUE(frame.roundOnScreen);
    EXPECT_EQ(frame.countdown, kirpich::kNoCountdown) << "not counting";

    game.flow.gameState  = GameState::GET_READY;
    game.getReady.count  = 2;
    EXPECT_EQ(sys::screenFrame(game).countdown, 2);
    EXPECT_TRUE(sys::screenFrame(game).roundOnScreen) << "the round is under the count";

    // A pause shows the second map, and the frame is what is shown.
    game.flow.gameState          = GameState::TWO_PLAYER_GAME;
    game.display.secondMap[3][4] = 0x77;
    game.display.displayed       = kirpich::DisplayedMap::SECOND;
    EXPECT_EQ(sys::screenFrame(game).cells[3 * kirpich::kScreenCols + 4], 0x77);

    game.flow.gameState = GameState::TWO_PLAYER_VICTORY;
    EXPECT_FALSE(sys::screenFrame(game).roundOnScreen) << "the result screen stands alone";
}

// The screen crosses from a room match's master while the match is up, and from nobody else.
TEST(Spectating, TheScreenCrossesFromARoomMatchsMasterAlone) {
    GameContext game;
    playRound(game, SerialRole::MASTER, 0);
    game.room.inRoom = true;
    EXPECT_TRUE(sys::screenCrossesThisTick(game));
    for (const GameState state : {GameState::SELECT_2P_MUSIC, GameState::SELECT_2P_HEIGHT, GameState::GET_READY,
                                  GameState::TWO_PLAYER_VICTORY, GameState::TWO_PLAYER_DEFEAT}) {
        game.flow.gameState = state;
        EXPECT_TRUE(sys::screenCrossesThisTick(game)) << static_cast<int>(state);
    }

    GameContext slave = game;
    slave.multiplayer.role = SerialRole::SLAVE;
    EXPECT_FALSE(sys::screenCrossesThisTick(slave)) << "the challenger sends its field, not its screen";

    GameContext hostGame = game;
    hostGame.room.inRoom = false;
    EXPECT_FALSE(sys::screenCrossesThisTick(hostGame)) << "a Host Game has nobody watching";

    GameContext result = game;
    result.flow.gameState = GameState::ROOM_RESULT;
    EXPECT_FALSE(sys::screenCrossesThisTick(result)) << "the end-of-match screen is not the match";

    GameContext settings = game;
    settings.flow.gameState          = GameState::SETTINGS;
    settings.screens.settingsOpen    = true;
    settings.screens.settingsReturn  = GameState::TWO_PLAYER_GAME;
    EXPECT_FALSE(sys::screenCrossesThisTick(settings)) << "the settings over a pause are this copy's own";
}

// What a watcher keeps: the newest screen and field, gone whenever it starts or stops watching.
TEST(Spectating, AWatcherKeepsTheNewestAndForgetsItAtEveryTurn) {
    GameContext game;
    ScreenFrame screen;
    screen.cells[0] = 0x41;
    FieldFrame field;
    field.cells[0] = 0x42;
    sys::onScreenArrived(game, screen);
    sys::onWatchedFieldArrived(game, field);
    EXPECT_EQ(game.room.watched.screen, screen);
    EXPECT_EQ(game.room.watched.field, field);
    EXPECT_EQ(game.link.opponent, FieldFrame{}) << "a watched field is not this copy's opponent's";

    sys::setWatching(game.room, true);
    EXPECT_TRUE(game.room.watching);
    EXPECT_EQ(game.room.watched, WatchedMatch{});
    sys::onScreenArrived(game, screen);
    sys::setWatching(game.room, false);
    EXPECT_FALSE(game.room.watching);
    EXPECT_EQ(game.room.watched, WatchedMatch{});
}

// SCREEN is the frame's fields, 603 bytes, behind the engine's header; REMOVED is one; the wire is version 11.
TEST(Spectating, TheWatchersMessagesAreTheirFields) {
    using Screen = decltype(net::wire(&ScreenFrame::cells, &ScreenFrame::objectY, &ScreenFrame::objectX,
                                      &ScreenFrame::objectTile, &ScreenFrame::objectXflip,
                                      &ScreenFrame::objectYflip, &ScreenFrame::objectPalette1,
                                      &ScreenFrame::sheet, &ScreenFrame::roundOnScreen,
                                      &ScreenFrame::countdown));
    EXPECT_EQ(Screen::kSize, 603u);
    EXPECT_EQ(net::kFrameHeaderBytes + Screen::kSize, 606u);
    EXPECT_EQ(decltype(net::wire(&sys::RemovedFrame::reason))::kSize, 1u);
    EXPECT_EQ(sys::kLinkWireVersion, 11);
    EXPECT_EQ(kirpich::kScreenCells, 360u);
    EXPECT_EQ(kirpich::kNoCountdown, 0xFF);
}

// ── Over the link ─────────────────────────────────────────────────────────────────────────────────

// A joiner playing a room's match as its master sends the screen once and again only when it changes; a copy
// not in a room sends none.
TEST(Spectating, AMasterSendsItsScreenOnlyWhenItChanges) {
    sys::LinkTransport master;
    ASSERT_EQ(master.openInProcess("spectate on change", true), net::Status::Ok);
    net::Link far;
    far.messages(sys::linkMessages());
    ASSERT_EQ(far.open(net::InProcess{.pair = "spectate on change"}).status, net::Status::Ok);

    GameContext game;
    playRound(game, SerialRole::MASTER, 0x20);
    game.room.inRoom = true;

    std::size_t received = 0;
    const auto  readFor  = [&](std::chrono::milliseconds wait) {
        const auto end = std::chrono::steady_clock::now() + wait;
        while (std::chrono::steady_clock::now() < end) {
            received += far.arrived<ScreenFrame>(sys::LinkMessage::SCREEN).size();
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
    };

    for (int tick = 0; tick < 3; ++tick) {
        master.send(game);
    }
    readFor(std::chrono::milliseconds(100));
    EXPECT_EQ(received, 1u) << "an unchanged screen is sent once";

    game.display.map[5][5] ^= 0xFF;
    master.send(game);
    master.send(game);
    readFor(std::chrono::milliseconds(100));
    EXPECT_EQ(received, 2u) << "a changed screen is sent again, once";

    game.room.inRoom = false;
    game.display.map[5][5] ^= 0xFF;
    master.send(game);
    readFor(std::chrono::milliseconds(50));
    EXPECT_EQ(received, 2u) << "a Host Game sends no screen";
}

// The host plays as master: the third copy is sent the host's own screen and the challenger's field, and the
// challenger is sent no screen.
TEST(Spectating, TheHostFeedsItsOwnScreenToTheWatchers) {
    RoomOf   r{"spectate host master", 2, 4};
    RoomCopy ann{"ann"};
    RoomCopy bob{"bob"};
    ASSERT_TRUE(r.seat("spectate host master", 0, ann));
    ASSERT_TRUE(r.seat("spectate host master", 1, bob));
    ASSERT_TRUE(r.host.transport.startRoomMatch(r.host.game));
    ASSERT_TRUE(drainAllUntil({&r.host, &ann, &bob}, [&] { return ann.game.room.matchStart && bob.game.room.matchStart; }));
    EXPECT_TRUE(bob.game.room.watching) << "the match does not name bob";
    EXPECT_FALSE(ann.game.room.watching);
    EXPECT_FALSE(r.host.game.room.watching);

    playRound(r.host.game, SerialRole::MASTER, 0x40);
    playRound(ann.game, SerialRole::SLAVE, 0x60);
    ASSERT_TRUE(drainAllUntil({&r.host, &ann, &bob}, [&] {
        return bob.game.room.watched.screen == sys::screenFrame(r.host.game) &&
               bob.game.room.watched.field == sys::fieldFrame(ann.game);
    }));
    settle({&r.host, &ann, &bob});
    EXPECT_EQ(ann.game.room.watched, WatchedMatch{}) << "a player is sent nothing to watch";
    EXPECT_EQ(ann.game.link.opponent, sys::fieldFrame(r.host.game)) << "the round's own field still crosses";
}

// The host is the challenger: the master's screen reaches the watcher through the host, with the host's own field.
TEST(Spectating, TheHostFeedsTheMastersScreenWhenItIsTheChallenger) {
    RoomOf   r{"spectate host challenger", 2, 4};
    RoomCopy ann{"ann"};
    RoomCopy bob{"bob"};
    ASSERT_TRUE(r.seat("spectate host challenger", 0, ann));
    ASSERT_TRUE(r.seat("spectate host challenger", 1, bob));
    ASSERT_TRUE(r.host.transport.startRoomMatch(r.host.game));
    r.host.transport.reportResult(r.host.game, false);  // ann, bob, host
    ASSERT_TRUE(r.host.transport.startRoomMatch(r.host.game));
    ASSERT_TRUE(drainAllUntil({&r.host, &ann, &bob}, [&] {
        return bob.game.room.matchStart && bob.game.room.matchStart->opponentSeat;
    }));
    // Ann's first report answers the first match, which the host's own report ended; her second ends this one.
    ann.transport.reportResult(ann.game, true);
    ann.transport.reportResult(ann.game, true);  // ann, host, bob
    ASSERT_TRUE(drainAllUntil({&r.host, &ann, &bob}, [&] { return !r.room.match(); }));
    ASSERT_EQ(room_test::nameOf(r.room.seats()[1].profile), "host");

    ASSERT_TRUE(r.host.transport.startRoomMatch(r.host.game));
    ASSERT_TRUE(drainAllUntil({&r.host, &ann, &bob}, [&] {
        return bob.game.room.watching && ann.game.room.matchStart && ann.game.room.matchStart->opponentSeat;
    }));
    playRound(ann.game, SerialRole::MASTER, 0x50);
    playRound(r.host.game, SerialRole::SLAVE, 0x70);
    ASSERT_TRUE(drainAllUntil({&r.host, &ann, &bob}, [&] {
        return bob.game.room.watched.screen == sys::screenFrame(ann.game) &&
               bob.game.room.watched.field == sys::fieldFrame(r.host.game);
    }));
}

// Two joiners play, relayed: the host watches - it keeps the master's screen and the challenger's field - and the
// screen never crosses to the challenger.
TEST(Spectating, TheHostWatchesARelayedMatch) {
    RelayedRoom room{"spectate relayed"};
    RoomOf&     r   = room.r;
    RoomCopy&   ann = room.ann;
    RoomCopy&   bob = room.bob;
    EXPECT_TRUE(r.host.game.room.watching);

    playRound(ann.game, SerialRole::MASTER, 0x10);
    playRound(bob.game, SerialRole::SLAVE, 0x90);
    ASSERT_TRUE(drainAllUntil({&r.host, &ann, &bob}, [&] {
        return r.host.game.room.watched.screen == sys::screenFrame(ann.game) &&
               r.host.game.room.watched.field == sys::fieldFrame(bob.game);
    }));
    ASSERT_TRUE(drainAllUntil({&r.host, &ann, &bob}, [&] { return bob.game.link.opponent == sys::fieldFrame(ann.game); }));
    settle({&r.host, &ann, &bob});
    EXPECT_EQ(bob.game.room.watched.screen, ScreenFrame{}) << "the master's screen is the watchers' alone";
    EXPECT_EQ(ann.game.room.watched.screen, ScreenFrame{});
}

// A player seated while a match is played is told it has started without them and sent where it stands.
TEST(Spectating, APlayerSeatedMidMatchWatchesFromWhereItStands) {
    RoomOf   r{"spectate late", 2, 4};
    RoomCopy ann{"ann"};
    RoomCopy bob{"bob"};
    ASSERT_TRUE(r.seat("spectate late", 0, ann));
    ASSERT_TRUE(r.host.transport.startRoomMatch(r.host.game));
    playRound(r.host.game, SerialRole::MASTER, 0x22);
    playRound(ann.game, SerialRole::SLAVE, 0x44);
    ASSERT_TRUE(drainAllUntil({&r.host, &ann}, [&] {
        return r.host.game.room.watched.screen == sys::screenFrame(r.host.game) &&
               r.host.game.room.watched.field == sys::fieldFrame(ann.game);
    }));

    ASSERT_TRUE(r.seat("spectate late", 1, bob));
    ASSERT_TRUE(drainAllUntil({&r.host, &ann, &bob}, [&] {
        return bob.game.room.watching && bob.game.room.watched.screen == sys::screenFrame(r.host.game) &&
               bob.game.room.watched.field == sys::fieldFrame(ann.game);
    }));
    EXPECT_EQ(bob.game.room.matchStart, kirpich::RoomMatchStart{}) << "a match with no opponent for bob";
}

// Once the match ends nobody watches it, and nothing of it is kept.
TEST(Spectating, NothingOfAMatchIsKeptOnceItEnds) {
    RelayedRoom room{"spectate end", 3};
    RoomOf&     r   = room.r;
    RoomCopy&   ann = room.ann;
    RoomCopy&   bob = room.bob;
    RoomCopy    cat{"cat"};
    ASSERT_TRUE(r.seat("spectate end", 2, cat));
    ASSERT_TRUE(drainAllUntil({&r.host, &ann, &bob, &cat}, [&] { return cat.game.room.watching; }));

    playRound(ann.game, SerialRole::MASTER, 0x15);
    playRound(bob.game, SerialRole::SLAVE, 0x35);
    ASSERT_TRUE(drainAllUntil({&r.host, &ann, &bob, &cat}, [&] {
        return cat.game.room.watched.screen == sys::screenFrame(ann.game);
    }));

    ann.game.flow.gameState = GameState::ROOM_RESULT;
    bob.game.flow.gameState = GameState::ROOM_RESULT;
    // Ann's first report answers the first match, which the host's own report ended; her second ends this one.
    ann.transport.reportResult(ann.game, true);
    ann.transport.reportResult(ann.game, true);
    ASSERT_TRUE(drainAllUntil({&r.host, &ann, &bob, &cat}, [&] { return cat.game.room.lastMatch.has_value(); }));
    EXPECT_FALSE(cat.game.room.watching);
    EXPECT_EQ(cat.game.room.watched, WatchedMatch{});
    EXPECT_FALSE(r.host.game.room.watching);
    EXPECT_EQ(r.host.game.room.watched, WatchedMatch{});
}
