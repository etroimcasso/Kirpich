// Watching a room's match (src/systems/spectate.h) and what carries it (src/systems/link_transport.h): the
// screen a master sends and when it crosses, what a watcher keeps, the SCREEN message's shape, the master
// sending only a screen that has changed, the room's host feeding every watcher the master's screen and the
// challenger's field whichever part it plays or none, a player seated mid-match watching from where the match
// stands, and nothing of a match kept once it ends; and the watcher's picture (src/render/watched.h,
// src/render/screens/room/spectate_screen.h) read back from what it keeps.
//
// The link moves bytes on a thread of its own, so each wait over it is bounded by a deadline. The pictures are
// pure functions over the room, so their atlas is a plain value with distinguishable handles, and every asserted
// place comes from the approved picture of a watched round.

#include <gtest/gtest.h>

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <thread>
#include <variant>

#include <kirpich/game_state.h>
#include <kirpich/serial_role.h>
#include <kirpich/sprite_id.h>

#include "data/tilemaps.h"
#include "render/components/glyphs.h"
#include "render/components/player_card.h"
#include "render/components/profile_icon.h"
#include "render/glyph_extras.h"
#include "render/opponent_field.h"
#include "render/screens/get_ready/screen.h"
#include "render/screens/room/spectate_screen.h"
#include "render/tile_atlas.h"
#include "render/two_player_names.h"
#include "render/watched.h"
#include "retropp/messages.h"
#include "state/display_state.h"
#include "state/link_state.h"
#include "state/room_state.h"
#include "systems/game_context.h"
#include "systems/link_transport.h"
#include "systems/gameplay.h"  // printTwoPlayerPause
#include "systems/opponent_field.h"
#include "systems/spectate.h"
#include "systems/two_player_names.h"  // TwoPlayerSides
#include "systems/two_player_victory.h"  // kBigWinnerSlot
#include "room_test_support.h"
#include "two_player_test_support.h"  // standInProfile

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
void playRound(GameContext& game, SerialRole role, std::uint8_t mark);

// The same copy on its victory screen at the match's end, as `role`: the link-cable art up, the round won, and
// the big winner standing with its arms up.
void celebrate(GameContext& game, SerialRole role) {
    game.multiplayer.isMultiplayer = true;
    game.multiplayer.role          = role;
    game.multiplayer.roundOutcome  = kirpich::RoundOutcome::WE_WON;
    game.flow.gameState            = GameState::TWO_PLAYER_VICTORY;
    game.display.sheet             = TileSheet::MULTIPLAYER_BURAN;
    game.spriteRenderer.slots[sys::kBigWinnerSlot].spriteId = kirpich::SpriteId::JUMPING_LARGE_LUIGI_2;
}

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
// set, whether the round's screen is up, the countdown's number only while the copy counts, and whether it is the
// copy's victory screen with its role, both tallies and the big winner's pose.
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
    EXPECT_FALSE(sys::screenFrame(game).celebration) << "the round's art is still up";

    celebrate(game, SerialRole::SLAVE);
    game.multiplayer.ourWins   = 3;
    game.multiplayer.theirWins = 2;
    const ScreenFrame won      = sys::screenFrame(game);
    EXPECT_TRUE(won.celebration);
    EXPECT_EQ(won.role, static_cast<std::uint8_t>(SerialRole::SLAVE));
    EXPECT_EQ(won.ourWins, 3);
    EXPECT_EQ(won.theirWins, 2);
    EXPECT_EQ(won.winnerPose, static_cast<std::uint8_t>(kirpich::SpriteId::JUMPING_LARGE_LUIGI_2));
}

// The round crosses from a room match's master while its round is up, and the victory screen from whichever
// player won; the music and height screens, the defeat screen and a win that does not count never cross.
TEST(Spectating, TheRoundCrossesFromTheMasterAndTheVictoryFromTheWinner) {
    GameContext game;
    playRound(game, SerialRole::MASTER, 0);
    game.room.inRoom = true;
    EXPECT_TRUE(sys::screenCrossesThisTick(game));
    for (const GameState state : {GameState::GET_READY, GameState::INIT_2P_GAME_2, GameState::INIT_2P_VICTORY,
                                  GameState::INIT_2P_DEFEAT}) {
        game.flow.gameState = state;
        EXPECT_TRUE(sys::screenCrossesThisTick(game)) << static_cast<int>(state);
    }
    for (const GameState state : {GameState::INIT_2P_MUSIC_SELECTION, GameState::SELECT_2P_MUSIC,
                                  GameState::SELECT_2P_HEIGHT, GameState::TWO_PLAYER_DEFEAT}) {
        game.flow.gameState = state;
        EXPECT_FALSE(sys::screenCrossesThisTick(game)) << static_cast<int>(state);
    }
    game.flow.gameState = GameState::TWO_PLAYER_GAME;

    GameContext slave = game;
    slave.multiplayer.role = SerialRole::SLAVE;
    EXPECT_FALSE(sys::screenCrossesThisTick(slave)) << "the challenger's round crosses as its field";

    for (const SerialRole role : {SerialRole::MASTER, SerialRole::SLAVE}) {
        GameContext winner = game;
        celebrate(winner, role);
        EXPECT_TRUE(sys::celebrationShown(winner));
        EXPECT_TRUE(sys::screenCrossesThisTick(winner)) << "the winner's victory screen, either role";
        GameContext board = winner;
        board.flow.gameState = GameState::INIT_2P_VICTORY;
        board.display.sheet  = TileSheet::GAMEPLAY;
        EXPECT_FALSE(sys::celebrationShown(board)) << "the final board, before the victory screen is drawn";
        winner.multiplayer.winDoesNotCount = true;
        EXPECT_FALSE(sys::screenCrossesThisTick(winner)) << "a win that does not count";
        GameContext loser = game;
        celebrate(loser, role);
        loser.flow.gameState            = GameState::TWO_PLAYER_DEFEAT;
        loser.multiplayer.roundOutcome  = kirpich::RoundOutcome::WE_LOST;
        EXPECT_FALSE(sys::screenCrossesThisTick(loser)) << "the defeat screen";
    }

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

// Once the winner's victory screen is held, a round's screen arriving after it does not replace it; a newer
// victory screen does, and a match's turn forgets it.
TEST(Spectating, AVictoryScreenStandsUntilTheMatchEnds) {
    GameContext game;
    ScreenFrame round;
    round.roundOnScreen = true;
    round.cells[0]      = 0x41;
    ScreenFrame victory;
    victory.celebration = true;
    victory.cells[0]    = 0x51;
    sys::onScreenArrived(game, round);
    sys::onScreenArrived(game, victory);
    EXPECT_EQ(game.room.watched.screen, victory);
    sys::onScreenArrived(game, round);
    EXPECT_EQ(game.room.watched.screen, victory) << "the loser's last round does not replace it";
    ScreenFrame later = victory;
    later.cells[0]    = 0x52;
    sys::onScreenArrived(game, later);
    EXPECT_EQ(game.room.watched.screen, later);
    sys::setWatching(game.room, false);
    sys::onScreenArrived(game, round);
    EXPECT_EQ(game.room.watched.screen, round);
}

// A watcher has a match to show once it watches and holds the master's round or the winner's victory screen.
TEST(Spectating, AWatcherHasAMatchToShowOnceTheRoundReachesIt) {
    kirpich::RoomState room;
    EXPECT_FALSE(sys::watchedMatchShown(room));
    room.watched.screen.roundOnScreen = true;
    EXPECT_FALSE(sys::watchedMatchShown(room)) << "not watching";
    room.watching = true;
    EXPECT_TRUE(sys::watchedMatchShown(room));
    room.watched.screen.roundOnScreen = false;
    EXPECT_FALSE(sys::watchedMatchShown(room)) << "the music or height screen";
    room.watched.screen.celebration = true;
    EXPECT_TRUE(sys::watchedMatchShown(room));
}

// SCREEN is the frame's fields, 608 bytes, behind the engine's header; REMOVED is one; the wire is version 12.
TEST(Spectating, TheWatchersMessagesAreTheirFields) {
    using Screen = decltype(net::wire(&ScreenFrame::cells, &ScreenFrame::objectY, &ScreenFrame::objectX,
                                      &ScreenFrame::objectTile, &ScreenFrame::objectXflip,
                                      &ScreenFrame::objectYflip, &ScreenFrame::objectPalette1,
                                      &ScreenFrame::sheet, &ScreenFrame::roundOnScreen,
                                      &ScreenFrame::countdown, &ScreenFrame::celebration, &ScreenFrame::role,
                                      &ScreenFrame::ourWins, &ScreenFrame::theirWins, &ScreenFrame::winnerPose));
    EXPECT_EQ(Screen::kSize, 608u);
    EXPECT_EQ(net::kFrameHeaderBytes + Screen::kSize, 611u);
    EXPECT_EQ(decltype(net::wire(&sys::RemovedFrame::reason))::kSize, 1u);
    EXPECT_EQ(sys::kLinkWireVersion, 12);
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

    // The host, the challenger, wins: its own victory screen reaches the watcher in place of the master's round.
    celebrate(r.host.game, SerialRole::SLAVE);
    ann.game.flow.gameState = GameState::TWO_PLAYER_DEFEAT;
    ASSERT_TRUE(drainAllUntil({&r.host, &ann, &bob}, [&] {
        return bob.game.room.watched.screen.celebration &&
               bob.game.room.watched.screen == sys::screenFrame(r.host.game);
    }));
}

// Two joiners play, relayed: the host watches - it keeps the master's screen and the challenger's field, then the
// winning challenger's victory screen - and neither player's screen crosses to the other.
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

    // The challenger wins: its victory screen reaches the host from the challenger's side.
    celebrate(bob.game, SerialRole::SLAVE);
    ann.game.flow.gameState = GameState::TWO_PLAYER_DEFEAT;
    ASSERT_TRUE(drainAllUntil({&r.host, &ann, &bob}, [&] {
        return r.host.game.room.watched.screen == sys::screenFrame(bob.game);
    }));
    settle({&r.host, &ann, &bob});
    EXPECT_EQ(bob.game.room.watched.screen, ScreenFrame{}) << "a player's screen is the watchers' alone";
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

// ── The watcher's picture ─────────────────────────────────────────────────────────────────────────

namespace {

namespace r = kirpich::render;

constexpr std::uint8_t kRamp = 2;

r::TileAtlas makeAtlas() {
    r::TileAtlas atlas{
        .font             = static_cast<retropp::AtlasId>(11),
        .copyrightTitle   = static_cast<retropp::AtlasId>(22),
        .gameplay         = static_cast<retropp::AtlasId>(33),
        .multiplayerBuran = static_cast<retropp::AtlasId>(44),
    };
    atlas.glyphExtras = static_cast<retropp::AtlasId>(55);
    for (std::size_t ramp = 0; ramp < r::kShadeRampCount; ++ramp) {
        auto&      set = atlas.palettes[ramp];
        const auto id  = [ramp](int kind) { return static_cast<retropp::PaletteId>(1000 * kind + ramp); };
        set.font       = id(1);
        set.content    = id(2);
        set.fontSprite = id(4);
        set.sprite0    = id(5);
        set.sprite1    = id(6);
    }
    return atlas;
}

const r::TileAtlas kAtlas = makeAtlas();

// Seat 0's and seat 1's uploaded icons.
const std::array<r::IconSheet, 2> kSeatIcons{
    r::IconSheet{.id = static_cast<retropp::AtlasId>(70), .uploaded = true},
    r::IconSheet{.id = static_cast<retropp::AtlasId>(71), .uploaded = true},
};

std::span<const retropp::Sprite> spritesOf(const retropp::DrawLayer& layer) {
    return std::get<retropp::SpriteContent>(layer.content).sprites;
}

std::optional<retropp::Sprite> find(std::span<const retropp::Sprite> sprites, std::string_view key) {
    for (const retropp::Sprite& s : sprites) {
        if (s.key.value == key) return s;
    }
    return std::nullopt;
}

const retropp::DrawLayer* layerOf(const r::Layers& layers, std::string_view key) {
    for (const retropp::DrawLayer& layer : layers) {
        if (layer.key.value == key) return &layer;
    }
    return nullptr;
}

// Whether the sprites hold every sprite of `expected`, by name, with its place, tile, sheet and palette.
void expectDrawn(std::span<const retropp::Sprite> sprites, const r::Sprites& expected, std::string_view what) {
    ASSERT_FALSE(expected.empty()) << what;
    for (const retropp::Sprite& want : expected) {
        const auto got = find(sprites, want.key.value);
        ASSERT_TRUE(got.has_value()) << what << " is missing " << want.key.value;
        EXPECT_EQ(got->x, want.x) << what << ": " << want.key.value;
        EXPECT_EQ(got->y, want.y) << what << ": " << want.key.value;
        EXPECT_EQ(got->tile, want.tile) << what << ": " << want.key.value;
        EXPECT_EQ(got->atlas, want.atlas) << what << ": " << want.key.value;
        EXPECT_EQ(got->palette, want.palette) << what << ": " << want.key.value;
    }
}

// A room of three seen from the third seat while the first two play: the master's round on the relayed screen -
// the two-player backdrop, an object in every entry - and the challenger's field.
kirpich::RoomState watchingARound() {
    kirpich::RoomState room;
    room.inRoom   = true;
    room.ownSeat  = 2;
    room.watching = true;
    for (const std::string_view name : {"ann", "bob", "cat"}) {
        kirpich::LinkedProfile profile = two_player_test::standInProfile(name, 100);
        profile.iconEdited             = false;
        room.roster.push_back(profile);
    }
    ScreenFrame& frame = room.watched.screen;
    for (std::size_t row = 0; row < kirpich::kScreenRows; ++row) {
        for (std::size_t col = 0; col < kirpich::kScreenCols; ++col) {
            frame.cells[row * kirpich::kScreenCols + col] = kirpich::kMultiplayerGameplayTilemap[row][col];
        }
    }
    for (std::size_t i = 0; i < kirpich::kScreenObjects; ++i) {
        frame.objectX[i]    = static_cast<std::uint8_t>(8 + 2 * i);
        frame.objectY[i]    = static_cast<std::uint8_t>(16 + 3 * i);
        frame.objectTile[i] = static_cast<std::uint8_t>(0x80 + i);
    }
    frame.sheet         = static_cast<std::uint8_t>(TileSheet::GAMEPLAY);
    frame.roundOnScreen = true;
    room.watched.field.cells.fill(0x84);
    return room;
}

const kirpich::GameRules kRoomRules{.wins = 1};
const r::IconLibrary     kNoLibrary{};

r::Layers pictureOf(const kirpich::RoomState& room, std::uint16_t tick = 7) {
    return r::SpectateScreen(room, kRoomRules, kSeatIcons, kNoLibrary, tick, kAtlas, kRamp);
}

}  // namespace

TEST(Spectating, TheWatchedMatchIsItsOwnScreen) {
    EXPECT_TRUE(r::spectateShown(GameState::SPECTATING));
    EXPECT_FALSE(r::spectateShown(GameState::ROOM_LOBBY));
    EXPECT_FALSE(r::spectateShown(GameState::TWO_PLAYER_GAME));
}

// The relayed map is every cell of the frame, row by row, through the tile set it names and the watcher's palette.
TEST(Spectating, TheRelayedMapIsDrawnThroughItsTileSet) {
    kirpich::RoomState room = watchingARound();
    room.watched.screen.cells[0]   = 0x2F;
    room.watched.screen.cells[359] = 0x9A;
    const r::Layers           layers = pictureOf(room);
    const retropp::DrawLayer* screen = layerOf(layers, "watched-screen");
    ASSERT_NE(screen, nullptr);
    EXPECT_EQ(screen->z, r::kBackgroundLayerZ);
    const auto& cells = std::get<retropp::TileContent>(screen->content);
    ASSERT_EQ(cells.cells.size(), kirpich::kScreenCells);
    const r::ResolvedTile first = r::resolveTile(0x2F, TileSheet::GAMEPLAY, kAtlas, kRamp);
    const r::ResolvedTile last  = r::resolveTile(0x9A, TileSheet::GAMEPLAY, kAtlas, kRamp);
    EXPECT_EQ(cells.cells[0].tile, first.cell);
    EXPECT_EQ(cells.cells[0].atlas, first.atlas);
    EXPECT_EQ(cells.cells[0].palette, first.palette);
    EXPECT_EQ(cells.cells[359].tile, last.cell);
    EXPECT_EQ(cells.cells[359].atlas, last.atlas);

    room.watched.screen.sheet = static_cast<std::uint8_t>(TileSheet::MULTIPLAYER_BURAN);
    const r::Cells buran = r::WatchedScreen(room.watched.screen, kAtlas, kRamp);
    EXPECT_EQ(buran[359].atlas, r::resolveTile(0x9A, TileSheet::MULTIPLAYER_BURAN, kAtlas, kRamp).atlas);
    room.watched.screen.sheet = 9;  // names no tile set
    EXPECT_EQ(r::watchedSheet(room.watched.screen), TileSheet::GAMEPLAY);
}

// The relayed objects are drawn as the sprite bridge draws the object buffer: an entry off the screen is left out,
// its place is the stored one less the hardware's offsets, its palette bit and flips are kept, a lower entry is
// drawn over a higher one, and the next piece's four are left out while the round is up.
TEST(Spectating, TheRelayedObjectsAreTheMastersObjects) {
    kirpich::RoomState room   = watchingARound();
    ScreenFrame&       frame  = room.watched.screen;
    frame.objectY[3]          = 0;  // above the screen
    frame.objectXflip[5]      = true;
    frame.objectYflip[5]      = true;
    frame.objectPalette1[5]   = true;
    const r::Layers           layers  = pictureOf(room, 9);
    const retropp::DrawLayer* objects = layerOf(layers, "watched-objects");
    ASSERT_NE(objects, nullptr);
    EXPECT_EQ(objects->z, r::kSpriteLayerZ);
    const auto sprites = spritesOf(*objects);

    EXPECT_FALSE(find(sprites, "w3.9").has_value()) << "off the screen";
    const auto five = find(sprites, "w5.9");
    ASSERT_TRUE(five.has_value());
    const r::ResolvedTile art = r::resolveSpriteTile(0x85, TileSheet::GAMEPLAY, true, kAtlas, kRamp);
    EXPECT_EQ(five->x, 10);
    EXPECT_EQ(five->y, 15);
    EXPECT_EQ(five->tile, art.cell);
    EXPECT_EQ(five->palette, art.palette);
    EXPECT_TRUE(five->flipX);
    EXPECT_TRUE(five->flipY);
    const auto six = find(sprites, "w6.9");
    ASSERT_TRUE(six.has_value());
    EXPECT_GT(five->z, six->z) << "a lower entry over a higher one";
    for (int i = 8; i < 12; ++i) {
        EXPECT_FALSE(find(sprites, "w" + std::to_string(i) + ".9").has_value()) << "the next piece, entry " << i;
    }
    EXPECT_TRUE(find(sprites, "w12.9").has_value());

    frame.roundOnScreen = false;  // the master's height screen
    const r::Layers height = pictureOf(room, 9);
    EXPECT_TRUE(find(spritesOf(*layerOf(height, "watched-objects")), "w8.9").has_value())
        << "every entry off the round";
}

// Over the master's round: the master's own icon in the face box, and the challenger's picture where the next
// piece would be - centered in its box, at (128, 112).
TEST(Spectating, TheChallengersPortraitTakesTheNextPiecesPlace) {
    kirpich::RoomState room = watchingARound();
    {
        const r::Layers layers  = pictureOf(room);
        const auto      sprites = spritesOf(*layerOf(layers, "watched-objects"));
        expectDrawn(sprites,
                    r::PlayerPicture("watched-challenger", room.roster[1], SerialRole::SLAVE, kSeatIcons[1], 128,
                                     112, kAtlas, kRamp),
                    "the challenger's face");
        EXPECT_FALSE(find(sprites, "watched-master").has_value()) << "a master with no icon has the round's face";
    }
    room.roster[0].iconEdited = true;
    room.roster[1].iconEdited = true;
    const r::Layers layers  = pictureOf(room);
    const auto      sprites = spritesOf(*layerOf(layers, "watched-objects"));
    expectDrawn(sprites, r::ProfileIcon("watched-master", 124, 8, kSeatIcons[0], kAtlas, kRamp), "the master's icon");
    expectDrawn(sprites,
                r::PlayerPicture("watched-challenger", room.roster[1], SerialRole::SLAVE, kSeatIcons[1], 128, 112,
                                 kAtlas, kRamp),
                "the challenger's icon");

    room.watched.screen.roundOnScreen = false;
    const r::Layers off = pictureOf(room);
    EXPECT_FALSE(find(spritesOf(*layerOf(off, "watched-objects")), "watched-master").has_value());
    EXPECT_FALSE(find(spritesOf(*layerOf(off, "watched-objects")), "watched-challenger-icon").has_value());
}

// The glasses stand centered in the bar's blank strip, (128, 56), in the ramp's lightest shade; once the round
// prints PAUSE there, they give way to it.
TEST(Spectating, TheGlassesStandInTheBarUntilAPause) {
    kirpich::RoomState room = watchingARound();
    const retropp::PaletteId lightest =
        r::paletteFrom({.palette = kAtlas.palettes[kRamp].content, .index = kirpich::kLightestShade});
    {
        const r::Layers layers  = pictureOf(room);
        const auto      sprites = spritesOf(*layerOf(layers, "watched-objects"));
        const auto      left    = find(sprites, "watched-glasses-left");
        const auto      right   = find(sprites, "watched-glasses-right");
        ASSERT_TRUE(left.has_value());
        ASSERT_TRUE(right.has_value());
        EXPECT_EQ(left->x, 128);
        EXPECT_EQ(left->y, 56);
        EXPECT_EQ(right->x, 136);
        EXPECT_EQ(right->y, 56);
        EXPECT_EQ(left->atlas, kAtlas.glyphExtras);
        EXPECT_EQ(left->tile, r::kGlassesLeftCell);
        EXPECT_EQ(right->tile, r::kGlassesRightCell);
        EXPECT_EQ(left->palette, lightest);
        EXPECT_EQ(right->palette, lightest);
    }

    kirpich::BackgroundMap map{};
    for (std::size_t row = 0; row < kirpich::kScreenRows; ++row) {
        for (std::size_t col = 0; col < kirpich::kScreenCols; ++col) {
            map[row][col] = room.watched.screen.cells[row * kirpich::kScreenCols + col];
        }
    }
    sys::printTwoPlayerPause(map);
    for (std::size_t row = 0; row < kirpich::kScreenRows; ++row) {
        for (std::size_t col = 0; col < kirpich::kScreenCols; ++col) {
            room.watched.screen.cells[row * kirpich::kScreenCols + col] = map[row][col];
        }
    }
    const r::Layers paused = pictureOf(room);
    EXPECT_FALSE(find(spritesOf(*layerOf(paused, "watched-objects")), "watched-glasses-left").has_value());
    EXPECT_FALSE(find(spritesOf(*layerOf(paused, "watched-objects")), "watched-glasses-right").has_value());

    kirpich::RoomState height = watchingARound();
    height.watched.screen.roundOnScreen = false;
    const r::Layers off = pictureOf(height);
    EXPECT_FALSE(find(spritesOf(*layerOf(off, "watched-objects")), "watched-glasses-left").has_value())
        << "the glasses are the round's";
}

// While the master counts down, the count stands inside both fields as the players see it; otherwise, nothing.
TEST(Spectating, TheCountdownStandsInBothFields) {
    kirpich::RoomState room        = watchingARound();
    room.watched.screen.countdown  = 2;
    const r::Layers layers         = pictureOf(room);
    const auto      sprites        = spritesOf(*layerOf(layers, "watched-objects"));
    expectDrawn(sprites, r::FieldCountdown(16, 2, kAtlas, kRamp), "the master's field");
    expectDrawn(sprites, r::FieldCountdown(168, 2, kAtlas, kRamp), "the challenger's field");

    room.watched.screen.countdown = kirpich::kNoCountdown;
    const r::Layers after = pictureOf(room);
    EXPECT_FALSE(find(spritesOf(*layerOf(after, "watched-objects")), "countdown-16-rule-0").has_value());
}

// The challenger's field stands beside the screen, and its falling piece among the objects, while the round is up;
// off the round the master's screen stands alone.
TEST(Spectating, TheChallengersFieldStandsBesideTheRound) {
    kirpich::RoomState room = watchingARound();
    room.watched.field.pieceX = {40, 48, 56, 64};
    room.watched.field.pieceY = {40, 40, 40, 40};
    room.watched.field.pieceTile.fill(0x84);
    const r::Layers           layers = pictureOf(room, 11);
    const retropp::DrawLayer* field  = layerOf(layers, r::kOpponentFieldLayerKey);
    ASSERT_NE(field, nullptr);
    EXPECT_EQ(field->scroll.x, -r::kOpponentFieldX);
    const auto& cells = std::get<retropp::TileContent>(field->content).cells;
    const r::Cells expected = r::OpponentField(room.watched.field, kAtlas, kRamp);
    ASSERT_EQ(cells.size(), expected.size());
    EXPECT_EQ(cells[1].tile, expected[1].tile);
    expectDrawn(spritesOf(*layerOf(layers, "watched-objects")), r::OpponentPiece(room.watched.field, 11, kAtlas, kRamp),
                "the challenger's piece");

    room.watched.screen.roundOnScreen = false;
    const r::Layers alone = pictureOf(room, 11);
    EXPECT_EQ(layerOf(alone, r::kOpponentFieldLayerKey), nullptr);
    EXPECT_FALSE(find(spritesOf(*layerOf(alone, "watched-objects")), "opp0.11").has_value());
}

// A match the host starts that a watcher plays closes the settings it has open over the match it watches, so the
// dispatch finds the watched match; a match it does not play, a match's end, and the settings over anything else
// stay as they are.
TEST(Spectating, AMatchItPlaysClosesAWatchersSettings) {
    const auto overSpectating = [] {
        GameContext game;
        game.room.inRoom            = true;
        game.screens.settingsOpen   = true;
        game.screens.settingsReturn = GameState::SPECTATING;
        game.flow.gameState         = GameState::SETTINGS;
        return game;
    };
    GameContext named      = overSpectating();
    named.room.matchStart  = kirpich::RoomMatchStart{.opponentSeat = 0};
    sys::leaveSettingsForMatch(named);
    EXPECT_FALSE(named.screens.settingsOpen);
    EXPECT_EQ(named.flow.gameState, GameState::SPECTATING);

    GameContext unnamed     = overSpectating();
    unnamed.room.matchStart = kirpich::RoomMatchStart{};
    sys::leaveSettingsForMatch(unnamed);
    EXPECT_TRUE(unnamed.screens.settingsOpen);
    EXPECT_EQ(unnamed.flow.gameState, GameState::SETTINGS);

    GameContext ended    = overSpectating();
    ended.room.lastMatch = kirpich::MatchEnd{};
    sys::leaveSettingsForMatch(ended);
    EXPECT_TRUE(ended.screens.settingsOpen);

    GameContext overRound             = overSpectating();
    overRound.screens.settingsReturn  = GameState::TWO_PLAYER_GAME;
    overRound.room.matchStart         = kirpich::RoomMatchStart{.opponentSeat = 0};
    sys::leaveSettingsForMatch(overRound);
    EXPECT_TRUE(overRound.screens.settingsOpen);
}

// The winner's victory screen, as the watcher draws it: the winner's map and objects, and over them what the
// winner's own copy draws there - the usernames, the stamps' icons and the big winner's icon - with the
// cartridge's head under the icon left out; no field beside it and no glasses.
TEST(Spectating, TheWinnersVictoryScreenIsDrawnAsTheWinnerDrawsIt) {
    // The winner's own copy, the challenger, on its victory screen.
    GameContext winner;
    playRound(winner, SerialRole::SLAVE, 0x10);
    celebrate(winner, SerialRole::SLAVE);
    winner.spriteRenderer.slots[sys::kBigWinnerSlot].spriteId = kirpich::SpriteId::JUMPING_LARGE_LUIGI_1;
    winner.multiplayer.ourWins   = 1;
    winner.engine.oam[1]         = kirpich::OamEntry{.y = 72, .x = 64, .tile = 0x40};  // the head's upper left
    winner.engine.oam[3]         = kirpich::OamEntry{.y = 80, .x = 64, .tile = 0x41};
    winner.engine.oam[10]        = kirpich::OamEntry{.y = 90, .x = 90, .tile = 0x42};  // the small loser's

    kirpich::RoomState room = watchingARound();
    room.roster[0].iconEdited = true;
    room.roster[1].iconEdited = true;
    room.watched.screen       = sys::screenFrame(winner);
    ASSERT_TRUE(room.watched.screen.celebration);

    const r::Layers layers = pictureOf(room, 5);
    EXPECT_EQ(layerOf(layers, r::kOpponentFieldLayerKey), nullptr) << "the victory screen stands alone";
    const auto sprites = spritesOf(*layerOf(layers, "watched-objects"));
    EXPECT_FALSE(find(sprites, "watched-glasses-left").has_value());
    EXPECT_FALSE(find(sprites, "w1.5").has_value()) << "the head under the icon";
    EXPECT_FALSE(find(sprites, "w3.5").has_value());
    EXPECT_TRUE(find(sprites, "w10.5").has_value()) << "the rest of the winner's objects";

    // The overlays, as the winner's own copy draws them from its two sides.
    const sys::TwoPlayerSides sides{.master = {.name = room.roster[0].name, .ownIcon = true},
                                    .slave  = {.name = room.roster[1].name, .ownIcon = true}};
    expectDrawn(sprites, r::ResultNames(sides, winner.multiplayer, kRoomRules, kAtlas, kRamp), "the usernames");
    expectDrawn(sprites,
                r::ResultIcons(sides, winner.multiplayer, kRoomRules, kSeatIcons[0], kSeatIcons[1], kAtlas, kRamp),
                "the stamps' icons");
    expectDrawn(sprites, r::WinnerIcon(winner, sides.slave, kSeatIcons[1], kAtlas, kRamp), "the big winner's icon");
}
