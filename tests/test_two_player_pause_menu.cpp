// The settings screen over a paused two-player round: quitting to the title screen from it on either
// copy, the end of the pause closing it on the copy that did not pause, the other copy leaving while it is up, and a copy
// that hosted one match joining the next.
//
// The cases that need two copies to part run over the engine's real link on its in-process pair, which
// moves bytes on a thread of its own, so each wait is bounded by a deadline. The rest hand each side's
// bytes across with the shared test cable.

#include <gtest/gtest.h>

#include <chrono>
#include <cstdint>
#include <functional>
#include <memory>
#include <thread>
#include <vector>

#include <kirpich/action.h>
#include <kirpich/game_state.h>
#include <kirpich/serial_code.h>
#include <kirpich/serial_role.h>
#include <kirpich/serial_state.h>

#include "data/scene_sprites.h"
#include "data/tilemaps.h"
#include "render/screens/connect/connect.h"
#include "render/screens/room/room_screen_state.h"
#include "state/display_state.h"
#include "state/playing_field_state.h"
#include "state/screen_ui_state.h"
#include "systems/game_context.h"
#include "systems/gameplay.h"
#include "systems/link_notice.h"
#include "systems/link_transport.h"
#include "systems/screen.h"
#include "systems/settings_screen.h"
#include "systems/stats.h"
#include "systems/two_player_round.h"
#include "two_player_test_support.h"

namespace {

using kirpich::Action;
using kirpich::GameState;
using kirpich::RoundOutcome;
using kirpich::SerialRole;
using kirpich::SettingsRow;
using kirpich::systems::GameContext;
using kirpich::systems::LinkTransport;
using kirpich::systems::SettingsWiring;
namespace sys = kirpich::systems;
using namespace two_player_test;

constexpr std::uint64_t kSecond   = 1'000'000'000ULL;
constexpr auto          kDeadline = std::chrono::seconds(5);
constexpr auto          kEmpty    = static_cast<std::uint8_t>(kirpich::CharTile::SPACE);

// Put `game` in the middle of a two-player round that is being recorded.
void layRound(GameContext& game) {
    game.flow.gameType             = kirpich::GameType::TYPE_B;
    game.flow.gameState            = GameState::TWO_PLAYER_GAME;
    game.multiplayer.protocolState = kirpich::SerialState::EXCHANGE;
    sys::fillPlayingFieldAndWipe(game, kEmpty);
    game.flow.wipeCounter = 0;
    sys::loadScreenTilemap(game.display.map, kirpich::kMultiplayerGameplayTilemap);
    sys::loadSpriteTemplate(game.spriteRenderer.slots[kirpich::kActivePieceSlot],
                            kirpich::activePieceSprite());
    sys::loadSpriteTemplate(game.spriteRenderer.slots[kirpich::kPreviewPieceSlot],
                            kirpich::previewPieceSprite());
    sys::beginTwoPlayerRound(game, 0);
}

void playFrame(GameContext& game) { sys::twoPlayerGame(game, wiring()); }

// A pair in a round one copy has paused - the master unless told otherwise - and the other has followed.
Pair pausedPair(bool masterPauses = true) {
    Pair p = linkedPair();
    layRound(p.master);
    layRound(p.slave);
    GameContext& holder = masterPauses ? p.master : p.slave;
    press(holder, {Action::Start});
    step(p, playFrame, playFrame);
    release(holder);
    step(p, playFrame, playFrame);
    step(p, playFrame, playFrame);
    return p;
}

// Open the settings screen from a paused round: A, then the screen's init.
void openSettingsFromPause(GameContext& game, const SettingsWiring& w = {}) {
    press(game, {Action::Confirm});
    ASSERT_TRUE(sys::handleStartSelect(game));
    ASSERT_EQ(game.flow.gameState, GameState::INIT_SETTINGS);
    sys::initSettingsScreen(game, w);
    release(game);
}

// From the settings screen: exit game, then the left answer, "title".
void quitToTitle(GameContext& game, const SettingsWiring& w) {
    game.screens.settingsRow = SettingsRow::EXIT_GAME;
    press(game, {Action::Confirm});
    sys::settingsScreen(game, w);
    ASSERT_EQ(game.flow.gameState, GameState::INIT_RESET_CONFIRM);
    sys::initResetConfirmScreen(game);
    press(game, {Action::Confirm});
    sys::resetConfirmScreen(game, w);
    release(game);
}

bool waitUntil(const std::function<bool()>& done) {
    const auto end = std::chrono::steady_clock::now() + kDeadline;
    while (std::chrono::steady_clock::now() < end) {
        if (done()) return true;
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    return false;
}

}  // namespace

// Quitting to the title screen closes the round and the match as they are read here, closes the link,
// and raises the notice on the other copy - whichever of the two quits.
TEST(TwoPlayerPauseMenu, QuittingToTheTitleDisconnects) {
    for (const bool masterQuits : {true, false}) {
        SCOPED_TRACE(masterQuits ? "the master quits" : "the slave quits");
        LinkTransport quitting{sys::LinkNoticeWiring{.now = [] { return 90 * kSecond; }}};
        LinkTransport staying{sys::LinkNoticeWiring{.now = [] { return 90 * kSecond; }}};
        const char*   name = masterQuits ? "pause menu master quits" : "pause menu slave quits";
        ASSERT_EQ(quitting.openInProcess(name, true), retropp::net::Status::Ok);
        ASSERT_EQ(staying.openInProcess(name, false), retropp::net::Status::Ok);

        Pair         p     = pausedPair();
        GameContext& quits = masterQuits ? p.master : p.slave;
        GameContext& stays = masterQuits ? p.slave : p.master;
        quits.link.linked  = false;
        stays.link.linked  = false;
        ASSERT_TRUE(waitUntil([&] {
            quitting.drain(quits);
            staying.drain(stays);
            return quits.link.linked && stays.link.linked;
        }));

        int            left = 0;
        SettingsWiring w;
        w.leaveRound = [&] {
            ++left;
            EXPECT_TRUE(quits.multiplayer.isMultiplayer) << "called before the machine is reset";
            quitting.reopen();
            sys::endRound(quits, 90 * kSecond);
            sys::recordMatchAbandoned(quits);
        };
        openSettingsFromPause(quits, w);
        quitToTitle(quits, w);

        EXPECT_EQ(left, 1);
        EXPECT_EQ(quits.flow.gameState, GameState::INIT_TITLE_SCREEN);
        EXPECT_FALSE(quits.flow.paused);
        EXPECT_FALSE(quits.stats.round.active);
        EXPECT_FALSE(quits.stats.match.active);
        EXPECT_EQ(quits.stats.twoPlayer[kirpich::twoPlayerRuleSet(false, {})][0].match.matchesAbandoned, 1u);
        EXPECT_FALSE(quitting.accepted());
        quitting.drain(quits);
        EXPECT_FALSE(quits.link.linked) << "two-player Start opens the connection menu";
        EXPECT_EQ(quits.flow.gameState, GameState::INIT_TITLE_SCREEN);
        EXPECT_EQ(quits.stats.linkDrops, 0u) << "the copy that quits is told nothing";

        ASSERT_TRUE(waitUntil([&] {
            staying.drain(stays);
            return stays.flow.gameState == GameState::LINK_DROPPED;
        }));
        EXPECT_FALSE(stays.link.linked);
        EXPECT_FALSE(staying.accepted());
        EXPECT_FALSE(stays.stats.match.active);
        EXPECT_EQ(stays.stats.twoPlayer[kirpich::twoPlayerRuleSet(false, {})][0].match.matchesAbandoned, 1u);
        EXPECT_EQ(stays.stats.linkDrops, 1u);
    }
}

// Ending the pause closes the settings screen the other copy has open, and both play on - whichever of
// the two paused.
TEST(TwoPlayerPauseMenu, TheUnpauseClosesTheOtherCopysSettings) {
    for (const bool masterPauses : {true, false}) {
        SCOPED_TRACE(masterPauses ? "the master paused" : "the slave paused");
        Pair         p      = pausedPair(masterPauses);
        GameContext& holder = masterPauses ? p.master : p.slave;
        GameContext& other  = masterPauses ? p.slave : p.master;
        ASSERT_TRUE(other.flow.paused);
        const auto mapBefore = other.display.map;
        const auto oamBefore = other.engine.oam;

        openSettingsFromPause(other);
        ASSERT_NE(other.display.map, mapBefore);

        // While the pause holds the screen stays up.
        const auto stepHolder = [&] {
            step(p, masterPauses ? std::function<void(GameContext&)>{playFrame} : nullptr,
                 masterPauses ? nullptr : std::function<void(GameContext&)>{playFrame});
        };
        for (int i = 0; i < 5; ++i) {
            stepHolder();
            ASSERT_EQ(other.flow.gameState, GameState::SETTINGS);
        }

        press(holder, {Action::Start});
        stepHolder();
        release(holder);
        ASSERT_FALSE(holder.flow.paused);
        sys::twoPlayerPauseBeat(other);

        EXPECT_FALSE(other.screens.settingsOpen);
        EXPECT_EQ(other.flow.gameState, GameState::TWO_PLAYER_GAME);
        EXPECT_FALSE(other.flow.paused);
        EXPECT_EQ(other.engine.oam, oamBefore);
        EXPECT_EQ(other.display.map[7][14], 0x8E) << "PAUSE is erased";
        auto withWord = other.display.map;
        sys::printTwoPlayerPause(withWord);
        EXPECT_EQ(withWord, mapBefore) << "the round's screen is put back";
    }
}

// Every screen the settings screen opens is closed the same way, and one whose init has not run leaves
// the round's screen as it is.
TEST(TwoPlayerPauseMenu, AnyScreenOverTheRoundIsClosed) {
    for (const GameState screen :
         {GameState::RESET_CONFIRM, GameState::PALETTE_EDITOR, GameState::ROTATION_EDITOR,
          GameState::CONTROLS_SETTINGS, GameState::DMG_SCREEN, GameState::NAME_DIGITS_SCREEN}) {
        Pair       p         = pausedPair();
        const auto mapBefore = p.slave.display.map;
        openSettingsFromPause(p.slave);
        p.slave.flow.gameState = screen;
        sys::onPauseArrived(p.slave, false);
        sys::twoPlayerPauseBeat(p.slave);
        EXPECT_EQ(p.slave.flow.gameState, GameState::TWO_PLAYER_GAME) << int(screen);
        sys::printTwoPlayerPause(p.slave.display.map);
        EXPECT_EQ(p.slave.display.map, mapBefore) << int(screen);
    }

    Pair       p         = pausedPair();
    const auto mapBefore = p.slave.display.map;
    const auto oamBefore = p.slave.engine.oam;
    sys::openSettings(p.slave);
    sys::onPauseArrived(p.slave, false);
    sys::twoPlayerPauseBeat(p.slave);
    EXPECT_EQ(p.slave.flow.gameState, GameState::TWO_PLAYER_GAME);
    sys::printTwoPlayerPause(p.slave.display.map);
    EXPECT_EQ(p.slave.display.map, mapBefore);
    EXPECT_EQ(p.slave.engine.oam, oamBefore);
}

// Nothing is closed on the copy that holds the pause, whatever the other says, or over anything but a
// two-player round.
TEST(TwoPlayerPauseMenu, NothingElseIsClosed) {
    for (const bool masterPauses : {true, false}) {
        Pair         p      = pausedPair(masterPauses);
        GameContext& holder = masterPauses ? p.master : p.slave;
        openSettingsFromPause(holder);
        sys::onPauseArrived(holder, false);
        sys::twoPlayerPauseBeat(holder);
        EXPECT_EQ(holder.flow.gameState, GameState::SETTINGS) << "its own pause is ended from the round";
        EXPECT_TRUE(holder.flow.paused);
    }

    GameContext title;
    title.flow.gameState = GameState::TITLE_SCREEN;
    sys::openSettings(title);
    sys::initSettingsScreen(title, {});
    sys::twoPlayerPauseBeat(title);
    EXPECT_EQ(title.flow.gameState, GameState::SETTINGS);
}

// A pressed on the frame the pause ends opens nothing: the round is already running.
TEST(TwoPlayerPauseMenu, SettingsDoNotOpenOnTheFrameThePauseEnds) {
    Pair p = pausedPair();
    sys::onPauseArrived(p.slave, false);
    press(p.slave, {Action::Confirm});
    sys::twoPlayerPauseBeat(p.slave);
    playFrame(p.slave);
    EXPECT_EQ(p.slave.flow.gameState, GameState::TWO_PLAYER_GAME);
    EXPECT_FALSE(p.slave.flow.paused);
    EXPECT_FALSE(p.slave.screens.settingsOpen);
}

// The other copy leaving while the settings screen is up closes the screen and raises the notice.
TEST(TwoPlayerPauseMenu, APeerLeavingClosesTheSettings) {
    Pair       p         = pausedPair();
    const auto mapBefore = p.master.display.map;
    const auto sheet     = p.master.display.sheet;
    openSettingsFromPause(p.master);
    sys::peerLeft(p.master);
    EXPECT_EQ(p.master.flow.gameState, GameState::LINK_DROPPED);
    EXPECT_FALSE(p.master.screens.settingsOpen);
    EXPECT_EQ(p.master.display.map, mapBefore);
    EXPECT_EQ(p.master.display.sheet, sheet);
}

// Leaving the settings screen with B clears the flag and returns to the paused round.
TEST(TwoPlayerPauseMenu, BackReturnsToThePausedRound) {
    Pair p = pausedPair();
    openSettingsFromPause(p.slave);
    EXPECT_TRUE(p.slave.screens.settingsOpen);
    press(p.slave, {Action::Back});
    sys::settingsScreen(p.slave, {});
    EXPECT_FALSE(p.slave.screens.settingsOpen);
    EXPECT_EQ(p.slave.flow.gameState, GameState::TWO_PLAYER_GAME);
    EXPECT_TRUE(p.slave.flow.paused);
}

// A copy that hosted a match its joiner left can join another: opening the connection menu gives the
// old listener up, and the dial that follows is accepted.
TEST(TwoPlayerPauseMenu, AHostCanJoinAfterItsJoinerLeaves) {
    LinkTransport copy;
    auto          joiner = std::make_unique<LinkTransport>();
    GameContext   game;
    GameContext   other;
    ASSERT_EQ(copy.openInProcess("pause menu hosted", false, false), retropp::net::Status::Ok);
    ASSERT_EQ(joiner->openInProcess("pause menu hosted", true, false), retropp::net::Status::Ok);
    game.flow.gameState = GameState::HOST_WAITING;
    ASSERT_TRUE(waitUntil([&] {
        copy.drain(game);
        joiner->drain(other);
        if (game.connect.joinerKnocking) copy.approve(game);
        return game.link.linked && other.link.linked;
    }));
    joiner.reset();
    ASSERT_TRUE(waitUntil([&] {
        copy.drain(game);
        return !copy.accepted();
    }));

    const auto giveUp = [&copy] { copy.reopen(); };
    sys::ConnectWiring w;
    w.stopHosting = giveUp;
    w.cancelDial  = giveUp;
    sys::openConnectMenu(game);
    sys::connectMenu(game, w);

    LinkTransport host;
    GameContext   hosting;
    ASSERT_EQ(host.openInProcess("pause menu joined", false, false), retropp::net::Status::Ok);
    ASSERT_EQ(copy.openInProcess("pause menu joined", true, false), retropp::net::Status::Ok);
    hosting.flow.gameState = GameState::HOST_WAITING;
    EXPECT_TRUE(waitUntil([&] {
        host.drain(hosting);
        copy.drain(game);
        if (hosting.connect.joinerKnocking) host.approve(hosting);
        return game.link.linked && hosting.link.linked;
    }));
}

namespace {

// Make `game` a room's host and open the Room menu over its paused round with Select.
void openRoomMenuFromPause(GameContext& game) {
    game.room.inRoom  = true;
    game.room.hosting = true;
    game.room.roster  = {standInProfile("host", 100), standInProfile("luigi", 100)};
    press(game, {Action::Select});
    ASSERT_TRUE(sys::handleStartSelect(game));
    release(game);
    ASSERT_EQ(game.flow.gameState, GameState::ROOM_MENU);
}

}  // namespace

// The other copy ending the pause takes the host's Room menu down - and another player's profile opened from it, or
// a question it is asking - so the dispatch finds the round, its screen as it was.
TEST(TwoPlayerPauseMenu, TheUnpauseClosesTheRoomMenuOverTheRound) {
    for (const int over : {0, 1, 2}) {
        SCOPED_TRACE(over == 0 ? "the cards" : over == 1 ? "a profile" : "a question");
        Pair         p         = pausedPair(/*masterPauses=*/true);
        GameContext& host      = p.slave;
        const auto   mapBefore = host.display.map;
        const auto   oamBefore = host.engine.oam;
        openRoomMenuFromPause(host);
        if (over == 1) {
            host.flow.gameState               = GameState::PROFILE;
            host.profileScreen.viewingSeat    = 1;
        } else if (over == 2) {
            host.roomScreen.asking = true;
            host.roomScreen.menu.ask = kirpich::RoomMenuAsk::END;
        }

        sys::twoPlayerPauseBeat(host);
        EXPECT_NE(host.flow.gameState, GameState::TWO_PLAYER_GAME) << "the pause still holds";

        sys::onPauseArrived(host, false);
        sys::twoPlayerPauseBeat(host);
        EXPECT_EQ(host.flow.gameState, GameState::TWO_PLAYER_GAME);
        EXPECT_FALSE(host.flow.paused);
        EXPECT_FALSE(host.roomScreen.asking);
        EXPECT_EQ(host.roomScreen.menu, kirpich::RoomMenuState{});
        EXPECT_FALSE(host.profileScreen.viewingSeat.has_value());
        EXPECT_EQ(host.engine.oam, oamBefore);
        sys::printTwoPlayerPause(host.display.map);
        EXPECT_EQ(host.display.map, mapBefore) << "the round's screen is put back";
    }
}

// The opponent leaving the room, or the link dropping, takes the menu down first: the copy goes on to the
// end-of-match screen, or to the dropped notice, with no menu left to come back to.
TEST(TwoPlayerPauseMenu, LeavingClosesTheRoomMenuOverTheRound) {
    {
        Pair p = pausedPair();
        openRoomMenuFromPause(p.slave);
        p.slave.flow.gameState            = GameState::PROFILE;
        p.slave.profileScreen.viewingSeat = 1;
        sys::opponentLeftRoom(p.slave, {});
        EXPECT_EQ(p.slave.roomScreen.menu, kirpich::RoomMenuState{});
        EXPECT_FALSE(p.slave.profileScreen.viewingSeat.has_value()) << "the profile opened from the menu is closed";
        EXPECT_TRUE(p.slave.flow.gameState == GameState::ROOM_RESULT ||
                    p.slave.flow.gameState == GameState::ROOM_UPDATES);
    }
    {
        Pair p = pausedPair();
        openRoomMenuFromPause(p.slave);
        p.slave.flow.gameState            = GameState::PROFILE;
        p.slave.profileScreen.viewingSeat = 1;
        sys::peerLeft(p.slave);
        EXPECT_EQ(p.slave.roomScreen.menu, kirpich::RoomMenuState{});
        EXPECT_FALSE(p.slave.profileScreen.viewingSeat.has_value());
        EXPECT_EQ(p.slave.flow.gameState, GameState::LINK_DROPPED);
    }
}
