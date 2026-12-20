// The link cable - the exchange model, the handshake, the master's send, the barrier, and the sites
// that stage the shift register - against docs/contracts/serial-multiplayer-state.md and the
// tetris.asm lines named there.
//
// Device-free except the last test: two GameContexts stand for two Game Boys, and deliver() hands one
// side's queued bytes to the other as the transport would. The last test runs two LinkTransports over
// the engine's in-process pair, because what it checks is the transport's own ordering.

#include <gtest/gtest.h>

#include <chrono>
#include <cstdint>
#include <initializer_list>
#include <thread>

#include <kirpich/action.h>
#include <kirpich/game_state.h>
#include <kirpich/serial_code.h>
#include <kirpich/serial_role.h>
#include <kirpich/serial_state.h>

#include "retropp/input.h"
#include "state/link_state.h"
#include "systems/boot.h"
#include "systems/demo.h"
#include "systems/game_context.h"
#include "systems/link_transport.h"
#include "systems/menu_screens.h"
#include "systems/serial_link.h"
#include "systems/title_screens.h"
#include "systems/two_player_setup.h"

namespace {

using kirpich::Action;
using kirpich::ActiveDemo;
using kirpich::GameState;
using kirpich::LinkByte;
using kirpich::LinkByteKind;
using kirpich::LinkState;
using kirpich::SerialRole;
using kirpich::SerialState;
using kirpich::systems::GameContext;
namespace sys = kirpich::systems;

constexpr auto kMaster = static_cast<std::uint8_t>(SerialRole::MASTER);
constexpr auto kSlave  = static_cast<std::uint8_t>(SerialRole::SLAVE);

void press(GameContext& game, std::initializer_list<Action> actions) {
    retropp::ActionSet set;
    for (const Action a : actions) set.set(retropp::actionId(a), true);
    game.joypad.pressed = set;
    game.joypad.held    = set;
}

// Hand `from`'s queued bytes to `to`, as the transport carries them.
void deliver(GameContext& from, GameContext& to, bool toDialed = false) {
    const auto frames  = from.link.outgoing;
    from.link.outgoing = {};
    for (const LinkByte& frame : frames) {
        if (frame.kind == LinkByteKind::CLOCK) {
            sys::onClockArrived(to, frame.byte, toDialed);
        } else {
            sys::onShiftArrived(to, frame.byte);
        }
    }
}

// One tick's worth of the cable: a's bytes to b, then b's answers back.
void exchange(GameContext& a, GameContext& b) {
    deliver(a, b);
    deliver(b, a);
}

std::size_t outgoingCount(const GameContext& game) { return game.link.outgoing.size(); }

GameContext atTitle() {
    GameContext game;
    game.flow.gameState = GameState::TITLE_SCREEN;
    game.flow.timer1    = 5;  // keep the attract countdown out of the way
    game.link.linked    = true;
    game.link.staged    = kSlave;
    return game;
}

}  // namespace

// The wire codes, against the contract's table and the barrier call sites (tetris.asm:746, :937,
// :980, :1101, :1421, :1533, :1615-1616, :1835, :1966-1967, :2644-2645, :2673).
TEST(SerialLink, TheCodesAreTheContracts) {
    EXPECT_EQ(kirpich::kSerialDemoExit, 0x33);
    EXPECT_EQ(kirpich::kSerialMusicAck, 0x39);
    EXPECT_EQ(kirpich::kSerialMusicChosen, 0x50);
    EXPECT_EQ(kirpich::kSerialStartGame, 0x60);
    EXPECT_EQ(kirpich::kSerialBulkDone, 0x30);
    EXPECT_EQ(kirpich::kSerialBulkDoneAck, 0x56);
    EXPECT_EQ(kirpich::kSerialBarrierRetry, 0x02);
    EXPECT_EQ(kirpich::kSerialConsumed, 0xFF);
    EXPECT_EQ(kirpich::kAttackFlag, 0x80);
    EXPECT_EQ(kirpich::kBarrierRoundStartSlave, 0x44);
    EXPECT_EQ(kirpich::kBarrierRoundStartMaster, 0x20);
    EXPECT_EQ(kirpich::kBarrierRoundEndSlave, 0x34);
    EXPECT_EQ(kirpich::kBarrierRoundEndMaster, 0x43);
    EXPECT_EQ(kirpich::kBarrierRematchSlave, 0x27);
    EXPECT_EQ(kirpich::kBarrierRematchMaster, 0x79);
}

// SerialState_03 (tetris.asm:119-131): the reply is the register as it stood, and only then does the
// slave's interrupt load it from the transmit byte.
TEST(SerialLink, ASlaveAnswersWithWhatItStagedBeforeTheInterruptLoadsTheNext) {
    GameContext slave;
    slave.multiplayer.role          = SerialRole::SLAVE;
    slave.multiplayer.protocolState = SerialState::ACKNOWLEDGE;
    slave.link.staged               = 7;
    slave.multiplayer.tx            = 9;

    sys::onClockArrived(slave, 3);

    ASSERT_EQ(outgoingCount(slave), 1u);
    EXPECT_EQ(slave.link.outgoing[0], (LinkByte{LinkByteKind::SHIFT, 7}));
    EXPECT_EQ(slave.multiplayer.rx, 3);
    EXPECT_EQ(slave.link.staged, 9);
    EXPECT_EQ(slave.multiplayer.transferCompleted, 1);
}

// SerialState_02 (tetris.asm:105-117): the slave stages its transmit byte and marks it consumed.
TEST(SerialLink, TheExchangePhaseConsumesTheTransmitByte) {
    GameContext slave;
    slave.multiplayer.role          = SerialRole::SLAVE;
    slave.multiplayer.protocolState = SerialState::EXCHANGE;
    slave.link.staged               = 1;
    slave.multiplayer.tx            = 0x12;

    sys::onClockArrived(slave, 0x05);

    EXPECT_EQ(slave.link.outgoing[0], (LinkByte{LinkByteKind::SHIFT, 1}));
    EXPECT_EQ(slave.multiplayer.rx, 0x05);
    EXPECT_EQ(slave.link.staged, 0x12);
    EXPECT_EQ(slave.multiplayer.tx, kirpich::kSerialConsumed);
}

// SerialState_01-03 on the master (tetris.asm:100-131): each phase latches the byte and stops.
TEST(SerialLink, TheMasterOnlyLatches) {
    for (const SerialState phase :
         {SerialState::RECEIVE, SerialState::EXCHANGE, SerialState::ACKNOWLEDGE}) {
        GameContext master;
        master.multiplayer.role          = SerialRole::MASTER;
        master.multiplayer.protocolState = phase;
        master.link.staged               = 0x21;
        master.multiplayer.tx            = 0x22;

        sys::onShiftArrived(master, 0x42);

        EXPECT_EQ(master.multiplayer.rx, 0x42);
        EXPECT_EQ(master.multiplayer.transferCompleted, 1);
        EXPECT_EQ(master.link.staged, 0x21);
        EXPECT_EQ(master.multiplayer.tx, 0x22);
        EXPECT_EQ(outgoingCount(master), 0u);
    }
}

// With the serial interrupt off, the register still shifts and nothing reads it (tetris.asm:3115-3120).
TEST(SerialLink, ADisabledInterruptStillAnswersAndLatchesNothing) {
    GameContext game;
    game.link.serialEnabled         = false;
    game.link.staged                = 0x55;
    game.multiplayer.protocolState  = SerialState::ACKNOWLEDGE;
    game.multiplayer.rx             = 0x10;

    sys::onClockArrived(game, 0x29);

    ASSERT_EQ(outgoingCount(game), 1u);
    EXPECT_EQ(game.link.outgoing[0], (LinkByte{LinkByteKind::SHIFT, 0x55}));
    EXPECT_EQ(game.multiplayer.rx, 0x10);
    EXPECT_EQ(game.multiplayer.transferCompleted, 0);
}

// Handshake (tetris.asm:71-98) and the title's Start (:678-682): the dialed copy answers SLAVE and
// becomes the slave; the dialer reads SLAVE and becomes the master.
TEST(SerialLink, TheTitleScreenElectsRoles) {
    GameContext dialer = atTitle();
    GameContext dialed = atTitle();

    sys::startHandshake(dialer);
    ASSERT_EQ(outgoingCount(dialer), 1u);
    EXPECT_EQ(dialer.link.outgoing[0], (LinkByte{LinkByteKind::CLOCK, kMaster}));
    EXPECT_EQ(dialer.link.handshakeWait, sys::kHandshakeWaitTicks);

    exchange(dialer, dialed);

    EXPECT_EQ(dialed.multiplayer.role, SerialRole::SLAVE);
    EXPECT_EQ(dialer.multiplayer.role, SerialRole::MASTER);
    EXPECT_EQ(dialed.multiplayer.transferCompleted, 1);
    EXPECT_EQ(dialer.multiplayer.transferCompleted, 1);
    EXPECT_EQ(dialer.link.handshakeWait, 0);
}

// A room's next match is clocked from its lobby, its result screen, its Room Updates page, its tie-breaker screen,
// its choice screen or its Room menu, and each elects a role as the title screen does.
TEST(SerialLink, TheRoomsScreensElectRoles) {
    for (const GameState screen : {GameState::ROOM_LOBBY, GameState::ROOM_RESULT, GameState::ROOM_UPDATES,
                                   GameState::ROOM_TIE_BREAK, GameState::ROOM_CHOICE, GameState::ROOM_MENU}) {
        GameContext dialer = atTitle();
        GameContext dialed = atTitle();
        dialer.flow.gameState = screen;
        dialed.flow.gameState = screen;
        sys::startHandshake(dialer);
        exchange(dialer, dialed);
        EXPECT_EQ(dialed.multiplayer.role, SerialRole::SLAVE);
        EXPECT_EQ(dialer.multiplayer.role, SerialRole::MASTER);
        EXPECT_EQ(dialed.flow.gameState, screen) << "a room's screen is not sent to the title";
    }
}

// Another player's profile, opened from the Room menu, is told its next match as the menu is; the player's own
// profile is not in a room, and a byte there sends the copy to the title.
TEST(SerialLink, AnotherPlayersProfileElectsRoles) {
    GameContext dialer                 = atTitle();
    GameContext viewer                 = atTitle();
    dialer.flow.gameState              = GameState::ROOM_LOBBY;
    viewer.flow.gameState              = GameState::PROFILE;
    viewer.profileScreen.viewingSeat   = 0;
    sys::startHandshake(dialer);
    exchange(dialer, viewer);
    EXPECT_EQ(viewer.multiplayer.role, SerialRole::SLAVE);
    EXPECT_EQ(viewer.flow.gameState, GameState::PROFILE);

    GameContext own       = atTitle();
    own.flow.gameState    = GameState::PROFILE;
    sys::onClockArrived(own, kMaster);
    EXPECT_EQ(own.flow.gameState, GameState::INIT_TITLE_SCREEN);
}

// A copy watching a room's match is told its next match there, and so is one with the settings screen - or any
// screen it opens - over the match it watches: each elects a role and stays where it is.
TEST(SerialLink, AWatcherElectsRolesUnderItsSettingsToo) {
    for (const GameState showing : {GameState::SPECTATING, GameState::SETTINGS, GameState::PALETTE_EDITOR}) {
        GameContext dialer          = atTitle();
        GameContext dialed          = atTitle();
        dialer.flow.gameState       = GameState::ROOM_LOBBY;
        dialed.flow.gameState       = showing;
        if (showing != GameState::SPECTATING) {
            dialed.screens.settingsOpen   = true;
            dialed.screens.settingsReturn = GameState::SPECTATING;
        }
        sys::startHandshake(dialer);
        exchange(dialer, dialed);
        EXPECT_EQ(dialed.multiplayer.role, SerialRole::SLAVE) << static_cast<int>(showing);
        EXPECT_EQ(dialer.multiplayer.role, SerialRole::MASTER);
        EXPECT_EQ(dialed.flow.gameState, showing) << "not sent to the title";
    }

    // The settings over anything else still send a copy to the title.
    GameContext dialer            = atTitle();
    GameContext dialed            = atTitle();
    dialer.flow.gameState         = GameState::ROOM_LOBBY;
    dialed.flow.gameState         = GameState::SETTINGS;
    dialed.screens.settingsOpen   = true;
    dialed.screens.settingsReturn = GameState::TWO_PLAYER_GAME;
    sys::startHandshake(dialer);
    exchange(dialer, dialed);
    EXPECT_EQ(dialed.flow.gameState, GameState::INIT_TITLE_SCREEN);
}

// No cable, and a cable with nobody answering: the transfer completes having read nothing a role
// can be elected from (tetris.asm:82-92).
TEST(SerialLink, NobodyThereCompletesTheTransferWithNothingRead) {
    GameContext alone = atTitle();
    alone.link.linked    = false;
    alone.multiplayer.rx = 0x12;
    sys::startHandshake(alone);
    EXPECT_EQ(alone.multiplayer.transferCompleted, 1);
    EXPECT_EQ(alone.multiplayer.rx, 0x12);
    EXPECT_EQ(outgoingCount(alone), 0u);

    GameContext unanswered = atTitle();
    sys::startHandshake(unanswered);
    for (int i = 0; i + 1 < sys::kHandshakeWaitTicks; ++i) {
        sys::linkBeat(unanswered);
    }
    EXPECT_EQ(unanswered.multiplayer.transferCompleted, 0);
    sys::linkBeat(unanswered);
    EXPECT_EQ(unanswered.multiplayer.transferCompleted, 1);
    EXPECT_EQ(static_cast<std::uint8_t>(unanswered.multiplayer.role), 0);
}

// Handshake's other branches (tetris.asm:72-79): away from the title a byte sends the copy there; on
// its way to the title it does nothing.
TEST(SerialLink, AClockOutsideTheTitleSendsTheSideToTheTitle) {
    GameContext playing;
    playing.flow.gameState = GameState::NORMAL_GAMEPLAY;
    sys::onClockArrived(playing, kirpich::kSerialDemoExit);
    EXPECT_EQ(playing.flow.gameState, GameState::INIT_TITLE_SCREEN);

    GameContext leaving;
    leaving.flow.gameState = GameState::INIT_TITLE_SCREEN;
    sys::onClockArrived(leaving, kMaster);
    EXPECT_EQ(leaving.flow.gameState, GameState::INIT_TITLE_SCREEN);
    EXPECT_EQ(static_cast<std::uint8_t>(leaving.multiplayer.role), 0);
}

// Both copies press Start at once: the dialed copy yields, the dialer stands.
TEST(SerialLink, SimultaneousStartYieldsOnTheDialedCopy) {
    GameContext dialer = atTitle();
    GameContext dialed = atTitle();
    sys::startHandshake(dialer);
    sys::startHandshake(dialed);

    const auto fromDialer  = dialer.link.outgoing;
    const auto fromDialed  = dialed.link.outgoing;
    dialer.link.outgoing   = {};
    dialed.link.outgoing   = {};

    sys::onClockArrived(dialed, fromDialer[0].byte, /*thisCopyDialed=*/false);
    ASSERT_EQ(outgoingCount(dialed), 1u);
    EXPECT_EQ(dialed.link.outgoing[0], (LinkByte{LinkByteKind::SHIFT, kSlave}));
    EXPECT_EQ(dialed.multiplayer.role, SerialRole::SLAVE);
    EXPECT_EQ(dialed.multiplayer.transferCompleted, 1);
    EXPECT_EQ(dialed.link.handshakeWait, 0);

    sys::onClockArrived(dialer, fromDialed[0].byte, /*thisCopyDialed=*/true);
    EXPECT_EQ(outgoingCount(dialer), 0u);
    EXPECT_EQ(static_cast<std::uint8_t>(dialer.multiplayer.role), 0);
    EXPECT_EQ(dialer.link.handshakeWait, sys::kHandshakeWaitTicks);

    deliver(dialed, dialer);
    EXPECT_EQ(dialer.multiplayer.role, SerialRole::MASTER);
}

// VBlank (tetris.asm:201-212): only the master sends, once, when asked.
TEST(SerialLink, TheMasterSendsOnceAtTheBeatWhenAsked) {
    GameContext master;
    master.multiplayer.role        = SerialRole::MASTER;
    master.multiplayer.sendPending = 3;
    master.multiplayer.tx          = 0x1D;
    sys::linkBeat(master);
    ASSERT_EQ(outgoingCount(master), 1u);
    EXPECT_EQ(master.link.outgoing[0], (LinkByte{LinkByteKind::CLOCK, 0x1D}));
    EXPECT_EQ(master.multiplayer.sendPending, 0);
    sys::linkBeat(master);
    EXPECT_EQ(outgoingCount(master), 1u);

    GameContext slave;
    slave.multiplayer.role        = SerialRole::SLAVE;
    slave.multiplayer.sendPending = 3;
    sys::linkBeat(slave);
    EXPECT_EQ(outgoingCount(slave), 0u);
    EXPECT_EQ(slave.multiplayer.sendPending, 3);
}

// Call_113F (tetris.asm:2661-2692), stepped through on both sides.
TEST(SerialLink, TheBarrierHoldsEachSideUntilItHearsTheOther) {
    GameContext master;
    GameContext slave;
    master.multiplayer.role          = SerialRole::MASTER;
    slave.multiplayer.role           = SerialRole::SLAVE;
    master.multiplayer.protocolState = SerialState::ACKNOWLEDGE;
    slave.multiplayer.protocolState  = SerialState::ACKNOWLEDGE;
    master.multiplayer.sendPending   = 3;

    bool masterThrough = false;
    bool slaveThrough  = false;
    bool sawRetry      = false;
    bool sawSlaveCode  = false;
    for (int tick = 0; tick < 20 && !(masterThrough && slaveThrough); ++tick) {
        if (!masterThrough) {
            masterThrough = sys::linkBarrier(master, 0x44, 0x20);
            if (masterThrough) {
                EXPECT_EQ(master.multiplayer.rx, 0x44);
                EXPECT_FALSE(slaveThrough) << "the master crosses first, then tells the slave";
            }
            sawRetry = sawRetry || master.multiplayer.tx == kirpich::kSerialBarrierRetry;
        }
        if (!slaveThrough) {
            slaveThrough = sys::linkBarrier(slave, 0x44, 0x20);
            if (slaveThrough) {
                EXPECT_EQ(slave.multiplayer.rx, 0x20);
            }
        }
        if (tick == 0) {
            EXPECT_FALSE(masterThrough);
            EXPECT_FALSE(slaveThrough);
        }
        sys::linkBeat(master);
        sys::linkBeat(slave);
        exchange(master, slave);
        sawSlaveCode = sawSlaveCode || slave.link.staged == 0x44;
    }
    EXPECT_TRUE(masterThrough);
    EXPECT_TRUE(slaveThrough);
    EXPECT_TRUE(sawRetry);
    EXPECT_TRUE(sawSlaveCode);
}

// GameState_08 (tetris.asm:3115-3120) turns the cable off; the boot and the soft reset bring it back.
TEST(SerialLink, TheConfigScreenDisablesTheInterruptAndTheResetEnablesIt) {
    GameContext game;
    game.link.staged = 0x55;
    sys::initConfigScreen(game);
    EXPECT_FALSE(game.link.serialEnabled);
    EXPECT_EQ(game.link.staged, 0);

    game.link.outgoing.push_back({LinkByteKind::CLOCK, 1});
    sys::softReset(game);
    EXPECT_EQ(game.link, LinkState{});

    sys::initConfigScreen(game);
    sys::coldBoot(game);
    EXPECT_EQ(game.link, LinkState{});
    EXPECT_TRUE(game.link.serialEnabled);
}

// The main loop's tail (tetris.asm:406-410): with the two-player flag set - on the title screen, the
// cursor on two players - the frame ends with the serial interrupt on again.
TEST(SerialLink, TheTwoPlayerFlagTurnsTheInterruptBackOn) {
    GameContext game = atTitle();
    sys::initConfigScreen(game);
    game.flow.gameState = GameState::TITLE_SCREEN;

    sys::linkBeat(game);
    EXPECT_FALSE(game.link.serialEnabled) << "one player: the interrupt stays off";

    game.multiplayer.isMultiplayer = true;
    sys::linkBeat(game);
    EXPECT_TRUE(game.link.serialEnabled);

    sys::onClockArrived(game, kMaster);
    EXPECT_EQ(game.multiplayer.role, SerialRole::SLAVE) << "it answers a handshake again";
}

// GameState_07 (tetris.asm:642-646): every title frame offers SLAVE.
TEST(SerialLink, TheTitleFrameStagesTheSlaveCode) {
    GameContext game = atTitle();
    game.link.staged = 0;
    sys::titleScreen(game);
    EXPECT_EQ(game.link.staged, kSlave);
}

// GameState_07 (tetris.asm:647-655, :686-696): the poll launches both copies or resets the cursor.
TEST(SerialLink, TheDeferredPollLaunchesOrResetsTheCursor) {
    GameContext elected = atTitle();
    elected.multiplayer.role              = SerialRole::SLAVE;
    elected.multiplayer.transferCompleted = 1;
    elected.flow.typeALevel               = 4;
    elected.flow.typeBLevel               = 5;
    elected.flow.typeBStartHeight         = 2;
    elected.demo.activeDemo               = ActiveDemo::TYPE_A;
    sys::titleScreen(elected);
    EXPECT_EQ(elected.flow.gameState, GameState::INIT_2P_MUSIC_SELECTION);
    EXPECT_EQ(elected.flow.timer1, 0);
    EXPECT_EQ(elected.flow.typeALevel, 0);
    EXPECT_EQ(elected.flow.typeBLevel, 0);
    EXPECT_EQ(elected.flow.typeBStartHeight, 0);
    EXPECT_EQ(elected.demo.activeDemo, ActiveDemo::NONE);

    GameContext alone = atTitle();
    alone.multiplayer.isMultiplayer     = true;
    alone.multiplayer.transferCompleted = 1;
    press(alone, {Action::Start});  // the poll takes the frame, so this press is not read
    sys::titleScreen(alone);
    EXPECT_EQ(alone.flow.gameState, GameState::TITLE_SCREEN);
    EXPECT_EQ(alone.multiplayer.transferCompleted, 0);
    EXPECT_FALSE(alone.multiplayer.isMultiplayer);
    EXPECT_EQ(outgoingCount(alone), 0u);
}

// CheckForEndOfDemo (tetris.asm:739-752): a demo offers zero, and leaving on Start tells the other copy.
TEST(SerialLink, TheDemoStagesZeroAndAnnouncesItsExit) {
    GameContext watching;
    watching.demo.activeDemo = ActiveDemo::TYPE_A;
    watching.link.staged     = 0x55;
    sys::checkForEndOfDemo(watching);
    EXPECT_EQ(watching.link.staged, 0);
    EXPECT_EQ(outgoingCount(watching), 0u);

    GameContext leaving;
    leaving.demo.activeDemo = ActiveDemo::TYPE_A;
    leaving.link.linked     = true;
    press(leaving, {Action::Start});
    sys::checkForEndOfDemo(leaving);
    ASSERT_EQ(outgoingCount(leaving), 1u);
    EXPECT_EQ(leaving.link.outgoing[0], (LinkByte{LinkByteKind::CLOCK, kirpich::kSerialDemoExit}));
    EXPECT_EQ(leaving.flow.gameState, GameState::INIT_TITLE_SCREEN);
}

// The transport runs the interrupt in the order the bytes crossed, one transfer a drain, even when a reply
// and a clock arrive in the same tick: the reply first, and the clock at the next drain.
TEST(SerialLink, ArrivalsAreAppliedInArrivalOrderOneTransferADrain) {
    sys::LinkTransport sender;
    sys::LinkTransport receiver;
    ASSERT_EQ(sender.openInProcess("serial link arrival order", true), retropp::net::Status::Ok);
    ASSERT_EQ(receiver.openInProcess("serial link arrival order", false), retropp::net::Status::Ok);

    GameContext from;
    GameContext to;
    to.multiplayer.role          = SerialRole::SLAVE;
    to.multiplayer.protocolState = SerialState::RECEIVE;

    from.link.outgoing.push_back({LinkByteKind::SHIFT, 0x11});
    from.link.outgoing.push_back({LinkByteKind::CLOCK, 0x22});
    sender.send(from);

    // Both must be waiting before the first drain, so the transport is what spaces them.
    std::this_thread::sleep_for(std::chrono::milliseconds(200));
    receiver.drain(to);
    EXPECT_EQ(to.multiplayer.rx, 0x11) << "the reply, alone";
    EXPECT_EQ(outgoingCount(to), 0u) << "a reply is not answered";

    to.multiplayer.transferCompleted = 0;
    receiver.drain(to);
    EXPECT_EQ(to.multiplayer.rx, 0x22) << "the clock, a drain later";
    EXPECT_EQ(to.multiplayer.transferCompleted, 1);
    ASSERT_EQ(outgoingCount(to), 1u) << "the clock is answered";
    EXPECT_EQ(to.link.outgoing[0].kind, LinkByteKind::SHIFT);
}

// Two clocks that reach the slave together are read a tick apart, so neither byte is lost under the other.
TEST(SerialLink, TwoClocksThatArriveTogetherAreReadATickApart) {
    sys::LinkTransport sender;
    sys::LinkTransport receiver;
    ASSERT_EQ(sender.openInProcess("serial link two clocks", true), retropp::net::Status::Ok);
    ASSERT_EQ(receiver.openInProcess("serial link two clocks", false), retropp::net::Status::Ok);

    GameContext from;
    GameContext to;
    to.multiplayer.role          = SerialRole::SLAVE;
    to.multiplayer.protocolState = SerialState::RECEIVE;
    to.link.staged               = 0x55;

    from.link.outgoing.push_back({LinkByteKind::CLOCK, 0x31});
    from.link.outgoing.push_back({LinkByteKind::CLOCK, 0x32});
    sender.send(from);
    std::this_thread::sleep_for(std::chrono::milliseconds(200));

    receiver.drain(to);
    EXPECT_EQ(to.multiplayer.rx, 0x31);
    EXPECT_EQ(outgoingCount(to), 1u) << "one answer this drain";
    to.link.outgoing = {};
    to.multiplayer.transferCompleted = 0;

    receiver.drain(to);
    EXPECT_EQ(to.multiplayer.rx, 0x32);
    EXPECT_EQ(to.multiplayer.transferCompleted, 1);
    EXPECT_EQ(outgoingCount(to), 1u);

    to.link.outgoing = {};
    to.multiplayer.transferCompleted = 0;
    receiver.drain(to);
    EXPECT_EQ(to.multiplayer.transferCompleted, 0) << "nothing more waits";
}

// The music screen's confirmation and the master's first byte from the height screen reaching the slave
// together: the slave reads the confirmation and follows the master off the music screen, rather than reading
// only the byte after it and staying behind.
TEST(SerialLink, TheMusicConfirmationIsReadWhenTheNextByteArrivesWithIt) {
    sys::LinkTransport sender;
    sys::LinkTransport receiver;
    ASSERT_EQ(sender.openInProcess("serial link music confirmation", true), retropp::net::Status::Ok);
    ASSERT_EQ(receiver.openInProcess("serial link music confirmation", false), retropp::net::Status::Ok);

    GameContext from;
    GameContext slave;
    slave.multiplayer.role          = SerialRole::SLAVE;
    slave.multiplayer.isMultiplayer = true;
    slave.link.serialEnabled        = true;
    sys::initTwoPlayerMusicSelection(slave);
    ASSERT_EQ(slave.flow.gameState, GameState::SELECT_2P_MUSIC);

    from.link.outgoing.push_back({LinkByteKind::CLOCK, kirpich::kSerialMusicChosen});
    from.link.outgoing.push_back({LinkByteKind::CLOCK, 0x00});
    sender.send(from);
    std::this_thread::sleep_for(std::chrono::milliseconds(200));

    receiver.drain(slave);
    sys::selectTwoPlayerMusic(slave);
    EXPECT_EQ(slave.flow.gameState, GameState::INIT_2P_DIFFICULTY);
}
