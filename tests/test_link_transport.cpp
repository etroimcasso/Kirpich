// The link transport over the engine's real link, on its in-process pair: the handshake's two bytes
// crossing, the bulk transfer's two messages, the round's rules, a field crossing whole and the pause
// crossing from either end, a LEFT read as the peer leaving, a peer that goes away read as gone, a hang-up
// parting both copies, and the pairing - the host's verdict, the joiner held until the host accepts or
// denies it, an open host and a host that wants a password, the two players' profiles crossing before the
// host answers and going with their player, the host's rules reaching the joiner, the
// joiner's own yes reaching the host, and reopening.
//
// The link moves bytes on a thread of its own, so each wait is bounded by a deadline, the way the
// engine's own link checks wait.

#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <thread>

#include <kirpich/game_state.h>
#include <kirpich/piece.h>
#include <kirpich/serial_code.h>
#include <kirpich/serial_role.h>
#include <kirpich/serial_state.h>

#include "state/link_state.h"
#include "systems/game_context.h"
#include "systems/link_transport.h"
#include "systems/opponent_field.h"
#include "systems/serial_link.h"
#include "systems/text_field.h"
#include "render/screens/room/room_screens.h"
#include "systems/game_state_dispatcher.h"
#include "systems/gameplay.h"
#include "systems/line_clear.h"
#include "systems/link_notice.h"
#include "systems/two_player_round.h"
#include "systems/two_player_setup.h"
#include "systems/two_player_victory.h"
#include "retropp/input.h"
#include "room_test_support.h"
#include "two_player_test_support.h"  // standInProfile

namespace {

using kirpich::BulkStep;
using kirpich::GameState;
using kirpich::Piece;
using kirpich::SerialRole;
using kirpich::systems::GameContext;
using kirpich::systems::LinkTransport;
namespace sys = kirpich::systems;

constexpr auto kDeadline = std::chrono::seconds(5);

// Drain `transport` into `game` until `done` holds or the deadline passes. Answers whether it held.
bool drainUntil(LinkTransport& transport, GameContext& game, const std::function<bool()>& done) {
    const auto end = std::chrono::steady_clock::now() + kDeadline;
    while (std::chrono::steady_clock::now() < end) {
        transport.drain(game);
        if (done()) return true;
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    return false;
}

GameContext atTitle() {
    GameContext game;
    game.flow.gameState = GameState::TITLE_SCREEN;
    game.link.staged    = static_cast<std::uint8_t>(SerialRole::SLAVE);
    return game;
}

}  // namespace

// The title screen's handshake over the real link: a CLOCK out, a SHIFT back, two roles elected.
TEST(LinkTransport, TwoTransportsExchangeAClockAndItsShift) {
    LinkTransport dialer;
    LinkTransport dialed;
    ASSERT_EQ(dialer.openInProcess("link transport handshake", true), retropp::net::Status::Ok);
    ASSERT_EQ(dialed.openInProcess("link transport handshake", false), retropp::net::Status::Ok);
    EXPECT_TRUE(dialer.dialed());
    EXPECT_FALSE(dialed.dialed());

    GameContext a = atTitle();
    GameContext b = atTitle();
    ASSERT_TRUE(drainUntil(dialer, a, [&a] { return a.link.linked; }));

    sys::startHandshake(a);
    dialer.send(a);
    EXPECT_TRUE(a.link.outgoing.empty());

    ASSERT_TRUE(drainUntil(dialed, b, [&b] { return b.multiplayer.transferCompleted != 0; }));
    EXPECT_EQ(b.multiplayer.role, SerialRole::SLAVE);
    dialed.send(b);

    ASSERT_TRUE(drainUntil(dialer, a, [&a] { return a.multiplayer.transferCompleted != 0; }));
    EXPECT_EQ(a.multiplayer.role, SerialRole::MASTER);
    EXPECT_EQ(a.link.handshakeWait, 0);
}

// The garbage block and the piece list cross as one message each and arrive equal; a transport that
// goes away is read as gone by the other.
TEST(LinkTransport, TheBoardAndTheListCrossWhole) {
    auto master = std::make_unique<LinkTransport>();
    LinkTransport slave;
    ASSERT_EQ(master->openInProcess("link transport bulk", true), retropp::net::Status::Ok);
    ASSERT_EQ(slave.openInProcess("link transport bulk", false), retropp::net::Status::Ok);

    GameContext from;
    GameContext to;
    from.multiplayer.role = SerialRole::MASTER;
    to.multiplayer.role   = SerialRole::SLAVE;
    to.multiplayer.luigiStartHeight = 5;  // the block lands where it was sent from
    for (std::size_t row = 8; row < 18; ++row) {
        for (std::size_t col = 0; col < 10; ++col) {
            from.field.fieldCell(row, col) = static_cast<std::uint8_t>(row * 10 + col);
        }
    }
    for (std::size_t i = 0; i < from.engine.pieceList.size(); ++i) {
        from.engine.pieceList[i] = Piece{static_cast<std::uint8_t>((i % 7) * 4)};
    }

    to.link.bulk        = BulkStep::BOARD;
    from.link.sendBoard = true;
    master->send(from);
    EXPECT_FALSE(from.link.sendBoard);
    ASSERT_TRUE(drainUntil(slave, to, [&to] { return to.link.bulk == BulkStep::SYNC_LIST; }));
    for (std::size_t row = 8; row < 18; ++row) {
        for (std::size_t col = 0; col < 10; ++col) {
            EXPECT_EQ(to.field.fieldCell(row, col), from.field.fieldCell(row, col));
        }
    }

    to.link.bulk       = BulkStep::LIST;
    from.link.sendList = true;
    master->send(from);
    ASSERT_TRUE(drainUntil(slave, to, [&to] { return to.link.bulk == BulkStep::SYNC_DONE; }));
    EXPECT_EQ(to.engine.pieceList, from.engine.pieceList);

    EXPECT_TRUE(to.link.linked);
    master->drain(from);
    EXPECT_TRUE(from.link.linked);

    master.reset();
    EXPECT_TRUE(drainUntil(slave, to, [&to] { return !to.link.linked; }));
}

// The round's rules and a LEFT each cross as one message: the slave takes the master's heart rule and the
// game's rules, and the LEFT reaches the other side as the peer leaving, over a connection that stays up.
TEST(LinkTransport, TheRulesAndTheLeavingCross) {
    LinkTransport master;
    LinkTransport slave;
    ASSERT_EQ(master.openInProcess("link transport rules", true), retropp::net::Status::Ok);
    ASSERT_EQ(slave.openInProcess("link transport rules", false), retropp::net::Status::Ok);

    GameContext from;
    GameContext to;
    from.multiplayer.role = SerialRole::MASTER;
    to.multiplayer.role   = SerialRole::SLAVE;
    to.flow.gameState     = GameState::INIT_2P_GAME_2;
    ASSERT_TRUE(drainUntil(master, from, [&from] { return from.link.linked; }));

    from.flow.twoPlayerHeart       = 1;
    from.flow.twoPlayerRules.ghost = true;
    from.flow.twoPlayerRules.wins  = 9;
    from.link.sendRules            = true;
    master.send(from);
    EXPECT_FALSE(from.link.sendRules);
    ASSERT_TRUE(drainUntil(slave, to, [&to] { return to.flow.twoPlayerHeart == 1; }));
    EXPECT_TRUE(to.flow.twoPlayerRules.ghost);
    EXPECT_EQ(to.flow.twoPlayerRules.wins, 9) << "the rules frame carries the wins";

    // The next round's rules replace these, each on its own.
    from.flow.twoPlayerRules.ghost = false;
    from.link.sendRules            = true;
    master.send(from);
    ASSERT_TRUE(drainUntil(slave, to, [&to] { return !to.flow.twoPlayerRules.ghost; }));
    EXPECT_EQ(to.flow.twoPlayerHeart, 1);

    master.announceLeaving();
    ASSERT_TRUE(drainUntil(slave, to, [&to] { return to.flow.gameState == GameState::LINK_DROPPED; }));
    EXPECT_EQ(to.stats.linkDrops, 1u);
    EXPECT_TRUE(to.link.linked) << "a LEFT leaves the connection open";
}

// A field crosses whole on every tick its sender's round is on screen, with nothing queued, and the other
// copy keeps it. Once the receiver's round is over, its next drain forgets it.
TEST(LinkTransport, TheFieldCrossesWhole) {
    LinkTransport here;
    LinkTransport there;
    ASSERT_EQ(here.openInProcess("link transport field", true), retropp::net::Status::Ok);
    ASSERT_EQ(there.openInProcess("link transport field", false), retropp::net::Status::Ok);

    GameContext from;
    GameContext to;
    from.flow.gameState = GameState::TWO_PLAYER_GAME;
    to.flow.gameState   = GameState::TWO_PLAYER_GAME;
    for (std::size_t row = 0; row < 18; ++row) {
        for (std::size_t col = 0; col < 10; ++col) {
            from.display.map[row][2 + col] = static_cast<std::uint8_t>(row * 10 + col);
        }
    }
    for (std::uint8_t part = 0; part < 4; ++part) {
        from.engine.oam[4 + part] = {.y     = static_cast<std::uint8_t>(40 + part),
                                     .x     = static_cast<std::uint8_t>(60 + part),
                                     .tile  = static_cast<std::uint8_t>(0x80 + part),
                                     .xflip = part == 2};
    }
    ASSERT_TRUE(drainUntil(here, from, [&from] { return from.link.linked; }));

    const kirpich::FieldFrame sent = sys::fieldFrame(from);
    here.send(from);
    ASSERT_TRUE(drainUntil(there, to, [&] { return to.link.opponent == sent; }));
    EXPECT_EQ(to.link.opponent.cells[179], 179);
    EXPECT_TRUE(to.link.opponent.pieceXflip[2]);

    to.flow.gameState = GameState::TWO_PLAYER_VICTORY;
    there.drain(to);
    EXPECT_EQ(to.link.opponent, kirpich::FieldFrame{});
}

// Whether this copy holds the round paused crosses each time it changes, from either end, and only then.
TEST(LinkTransport, ThePauseCrossesBothWays) {
    LinkTransport master;
    LinkTransport slave;
    ASSERT_EQ(master.openInProcess("link transport pause", true), retropp::net::Status::Ok);
    ASSERT_EQ(slave.openInProcess("link transport pause", false), retropp::net::Status::Ok);
    GameContext a;
    GameContext b;
    ASSERT_TRUE(drainUntil(master, a, [&a] { return a.link.linked; }));
    ASSERT_TRUE(drainUntil(slave, b, [&b] { return b.link.linked; }));

    const auto crosses = [](LinkTransport& from, GameContext& sender, LinkTransport& to,
                            GameContext& receiver, bool held) {
        sender.link.pausedHere = held;
        sender.link.sendPause  = true;
        from.send(sender);
        EXPECT_FALSE(sender.link.sendPause);
        return drainUntil(to, receiver, [&] { return receiver.link.pausedThere == held; });
    };
    for (const bool held : {true, false}) {
        EXPECT_TRUE(crosses(slave, b, master, a, held)) << "from the slave, held " << held;
        EXPECT_TRUE(crosses(master, a, slave, b, held)) << "from the master, held " << held;
    }
}

// A peer that goes away is read as having left, once.
TEST(LinkTransport, AClosedPeerIsReadAsLeavingOnce) {
    auto          master = std::make_unique<LinkTransport>();
    LinkTransport slave;
    ASSERT_EQ(master->openInProcess("link transport closed", true), retropp::net::Status::Ok);
    ASSERT_EQ(slave.openInProcess("link transport closed", false), retropp::net::Status::Ok);

    GameContext to;
    to.multiplayer.role = SerialRole::SLAVE;
    to.flow.gameState   = GameState::TWO_PLAYER_GAME;
    ASSERT_TRUE(drainUntil(slave, to, [&to] { return to.link.linked; }));

    master.reset();
    ASSERT_TRUE(drainUntil(slave, to, [&to] { return to.flow.gameState == GameState::LINK_DROPPED; }));
    for (int i = 0; i < 5; ++i) slave.drain(to);
    EXPECT_EQ(to.stats.linkDrops, 1u);
}

// A reset hangs up: the copy that resets reads unlinked at once and accepts nobody, and the other copy sees
// the connection fall, leaves its round for the notice, and reads unlinked too. Neither is linked after, so
// two-player Start on either leads to the connection menu.
TEST(LinkTransport, HangingUpPartsBothCopies) {
    LinkTransport master;
    LinkTransport slave;
    ASSERT_EQ(master.openInProcess("link transport hang up", true), retropp::net::Status::Ok);
    ASSERT_EQ(slave.openInProcess("link transport hang up", false), retropp::net::Status::Ok);

    GameContext from;
    GameContext to;
    from.multiplayer.role = SerialRole::MASTER;
    to.multiplayer.role   = SerialRole::SLAVE;
    from.flow.gameState   = GameState::TWO_PLAYER_GAME;
    to.flow.gameState     = GameState::TWO_PLAYER_GAME;
    ASSERT_TRUE(drainUntil(master, from, [&from] { return from.link.linked; }));
    ASSERT_TRUE(drainUntil(slave, to, [&to] { return to.link.linked; }));

    master.hangUp(from);
    EXPECT_FALSE(from.link.linked) << "unlinked at once, before any drain";
    EXPECT_FALSE(master.accepted());

    ASSERT_TRUE(drainUntil(slave, to, [&to] { return to.flow.gameState == GameState::LINK_DROPPED; }));
    EXPECT_FALSE(to.link.linked) << "the connection fell, not a LEFT over an open one";
    EXPECT_FALSE(slave.accepted());
    EXPECT_EQ(to.stats.linkDrops, 1u);

    for (int i = 0; i < 5; ++i) master.drain(from);
    EXPECT_FALSE(from.link.linked) << "the copy that hung up stays unlinked";
}

// ── The pairing ─────────────────────────────────────────────────────────────────────────────────

namespace {

using kirpich::ConnectStatus;
using sys::HelloFrame;
using sys::pairingRefusal;

HelloFrame hello(std::string_view password, std::uint8_t version = sys::kLinkWireVersion) {
    HelloFrame frame;
    frame.password.fill(' ');
    std::copy_n(password.begin(), password.size(), frame.password.begin());
    frame.version = version;
    return frame;
}

// A host copy whose password field holds `password`, and whether it wants one.
GameContext hostCopy(bool keyed, std::string_view password) {
    GameContext game = atTitle();
    game.flow.gameState    = GameState::HOST_WAITING;
    game.connect.hostKeyed = keyed;
    sys::openTextField(game.connect.password, kirpich::kPasswordLimit);
    sys::typeIntoTextField(game.connect.password, password);
    return game;
}

// Drain the two ends in turn until `done` holds or the deadline passes.
bool drainBothUntil(LinkTransport& host, GameContext& h, LinkTransport& joiner, GameContext& j,
                    const std::function<bool()>& done) {
    const auto end = std::chrono::steady_clock::now() + kDeadline;
    while (std::chrono::steady_clock::now() < end) {
        host.drain(h);
        joiner.drain(j);
        if (done()) return true;
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    return false;
}

}  // namespace

// Drain the two ends until the host holds a joiner, and accept it. Answers whether both linked.
bool approveAndLink(LinkTransport& host, GameContext& h, LinkTransport& joiner, GameContext& j) {
    if (!drainBothUntil(host, h, joiner, j, [&] { return h.connect.joinerKnocking; })) return false;
    host.approve(h);
    h.connect.joinerKnocking = false;  // as the approval screen does
    return drainBothUntil(host, h, joiner, j, [&] { return h.link.linked && j.link.linked; });
}

// The host's verdict: the version first, then whether the host is busy, then - only for a
// host that wants one - the password, compared in lowercase with the padding ignored.
TEST(LinkTransport, ThePairingVerdictReadsTheVersionThenBusyThenThePassword) {
    EXPECT_EQ(pairingRefusal(hello("WRONG", 14), true, "secret", false), sys::kRefusedVersion);
    EXPECT_EQ(pairingRefusal(hello("secret", 12), true, "secret", true), sys::kRefusedVersion) << "the last version";
    EXPECT_EQ(pairingRefusal(hello("wrong"), true, "secret", true), sys::kRefusedBusy);
    EXPECT_EQ(pairingRefusal(hello("anything"), false, "", true), sys::kRefusedBusy);

    EXPECT_FALSE(pairingRefusal(hello("anything"), false, "", false).has_value()) << "open accepts";
    EXPECT_FALSE(pairingRefusal(hello(""), false, "secret", false).has_value()) << "open ignores it";

    EXPECT_EQ(pairingRefusal(hello("secrex"), true, "secret", false), sys::kRefusedPassword);
    EXPECT_EQ(pairingRefusal(hello(""), true, "secret", false), sys::kRefusedPassword);
    EXPECT_FALSE(pairingRefusal(hello("SeCrEt"), true, "secret", false).has_value());
    EXPECT_FALSE(pairingRefusal(hello("secret"), true, "secret   ", false).has_value());
}

// An open host holds the joiner that dials it, with nothing accepted on either side, until
// its player answers; a yes sends the WELCOME, and both read linked.
TEST(LinkTransport, AnOpenHostHoldsTheJoinerUntilItIsAccepted) {
    LinkTransport host;
    LinkTransport joiner;
    GameContext   h = hostCopy(false, "");
    GameContext   j = atTitle();
    ASSERT_EQ(host.openInProcess("pairing open", false, false), retropp::net::Status::Ok);
    ASSERT_EQ(joiner.openInProcess("pairing open", true, false, "whatever"), retropp::net::Status::Ok);
    EXPECT_FALSE(host.accepted());
    EXPECT_FALSE(joiner.accepted());

    ASSERT_TRUE(drainBothUntil(host, h, joiner, j, [&] { return h.connect.joinerKnocking; }));
    EXPECT_TRUE(kirpich::addressText(h.connect.joinerName).empty()) << "an in-process end has no address";
    for (int i = 0; i < 20; ++i) {
        host.drain(h);
        joiner.drain(j);
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    EXPECT_FALSE(host.accepted());
    EXPECT_FALSE(joiner.accepted());
    EXPECT_FALSE(h.link.linked);
    EXPECT_FALSE(j.link.linked);

    ASSERT_TRUE(approveAndLink(host, h, joiner, j));
    EXPECT_TRUE(host.accepted());
    EXPECT_TRUE(joiner.accepted());
    EXPECT_TRUE(joiner.dialed());
    EXPECT_FALSE(host.dialed());
}

// The WELCOME carries the host's rules, on and off, over whatever the joiner held from an earlier game.
// The host's own are not the joiner's to change.
TEST(LinkTransport, TheWelcomeCarriesTheHostsRules) {
    for (const bool ghost : {true, false}) {
        const std::string_view pair = ghost ? "pairing rules on" : "pairing rules off";
        LinkTransport          host;
        LinkTransport          joiner;
        GameContext            h = hostCopy(false, "");
        GameContext            j = atTitle();
        const std::uint8_t     wins = ghost ? 7 : 255;
        h.flow.twoPlayerRules.ghost = ghost;
        h.flow.twoPlayerRules.wins  = wins;
        j.flow.twoPlayerRules.ghost = !ghost;
        ASSERT_EQ(host.openInProcess(pair, false, false), retropp::net::Status::Ok);
        ASSERT_EQ(joiner.openInProcess(pair, true, false), retropp::net::Status::Ok);

        ASSERT_TRUE(approveAndLink(host, h, joiner, j));
        EXPECT_EQ(j.flow.twoPlayerRules.ghost, ghost);
        EXPECT_EQ(h.flow.twoPlayerRules.ghost, ghost);
        EXPECT_EQ(j.flow.twoPlayerRules.wins, wins) << "the welcome carries the wins";
    }
}

// The two messages that carry the rules are three bytes of fields each, behind the engine's header - the wins the
// third - and the joiner's yes is one. A profile is 148: eight of name, a flag, 96 of icon, ten of the All-Time
// figures, sixteen of the one-player ones, sixteen of the two-player ones, and the flag saying whether the
// one-player ones are shown.
TEST(LinkTransport, ThePairingsMessagesAreTheirFields) {
    EXPECT_EQ(decltype(retropp::net::wire(&sys::RulesFrame::heart, &sys::RulesFrame::ghost,
                                          &sys::RulesFrame::wins))::kSize,
              3u);
    EXPECT_EQ(decltype(retropp::net::wire(&sys::WelcomeFrame::version, &sys::WelcomeFrame::ghost,
                                          &sys::WelcomeFrame::wins))::kSize,
              3u);
    EXPECT_EQ(decltype(retropp::net::wire(&sys::ConfirmFrame::accepted))::kSize, 1u);
    EXPECT_EQ(decltype(retropp::net::wire(&sys::ProfileFrame::name, &sys::ProfileFrame::iconEdited,
                                          &sys::ProfileFrame::icon, &sys::ProfileFrame::score,
                                          &sys::ProfileFrame::achievements, &sys::ProfileFrame::playSeconds,
                                          &sys::ProfileFrame::onePlayerRounds, &sys::ProfileFrame::onePlayerScore,
                                          &sys::ProfileFrame::onePlayerLines, &sys::ProfileFrame::onePlayerTetrises,
                                          &sys::ProfileFrame::matches, &sys::ProfileFrame::matchesWon,
                                          &sys::ProfileFrame::matchesLost, &sys::ProfileFrame::twoPlayerRounds,
                                          &sys::ProfileFrame::singlePlayerShown))::kSize,
              148u);
    EXPECT_EQ(sys::kLinkWireVersion, 13);
}

// Each copy has the other's whole profile while the host's player is still deciding: the joiner's is there
// when the joiner is shown to ask, and the host's reaches the waiting joiner with nothing accepted.
TEST(LinkTransport, TheProfilesCrossBeforeTheHostAnswers) {
    kirpich::LinkedProfile hosts   = two_player_test::standInProfile("mario", 4'294'967'295);
    kirpich::LinkedProfile joiners = two_player_test::standInProfile("luigi-64", 1'000);
    joiners.figures.achievements   = 36;
    joiners.figures.playSeconds    = 3'600'000;
    hosts.iconEdited               = false;

    LinkTransport host{{}, [&hosts] { return hosts; }};
    LinkTransport joiner{{}, [&joiners] { return joiners; }};
    GameContext   h = hostCopy(false, "");
    GameContext   j = atTitle();
    ASSERT_EQ(host.openInProcess("pairing profiles", false, false), retropp::net::Status::Ok);
    ASSERT_EQ(joiner.openInProcess("pairing profiles", true, false), retropp::net::Status::Ok);

    ASSERT_TRUE(drainUntil(host, h, [&] { return h.connect.joinerKnocking; }));
    EXPECT_EQ(h.link.opponentProfile, joiners);
    EXPECT_TRUE(h.link.opponentIconPending);

    ASSERT_TRUE(drainUntil(joiner, j, [&] { return j.link.opponentProfile.has_value(); }));
    EXPECT_EQ(j.link.opponentProfile, hosts);
    EXPECT_FALSE(j.link.opponentIconPending) << "no icon was drawn, so there is none to upload";
    EXPECT_FALSE(host.accepted());
    EXPECT_FALSE(joiner.accepted());

    ASSERT_TRUE(approveAndLink(host, h, joiner, j));
    EXPECT_EQ(h.link.opponentProfile, joiners) << "kept for as long as the two are linked";
    EXPECT_EQ(j.link.opponentProfile, hosts);
}

// A joiner whose profile the host reads before the HELLO ahead of it, as a host can when the link receives the two
// between its reads: a far end that speaks the protocol by hand sends the PROFILE alone, the host drains it, and
// then the HELLO. The host keeps the profile and is shown the joiner with it.
namespace {

// `far` speaking the protocol, opened as the dialing end of `pair`.
void openHandLink(retropp::net::Link& far, std::string_view pair) {
    far.messages(sys::linkMessages());
    ASSERT_EQ(far.open(retropp::net::InProcess{.pair = std::string{pair}}).status, retropp::net::Status::Ok);
}

sys::HelloFrame openHello() {
    sys::HelloFrame hello;
    hello.password.fill(' ');
    return hello;
}

// Drain `transport` for `span`, with nothing expected.
void drainFor(LinkTransport& transport, GameContext& game, std::chrono::milliseconds span) {
    const auto end = std::chrono::steady_clock::now() + span;
    while (std::chrono::steady_clock::now() < end) {
        transport.drain(game);
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
}

}  // namespace

TEST(LinkTransport, AProfileReadBeforeItsHelloStillReachesTheHost) {
    const kirpich::LinkedProfile joiners = two_player_test::standInProfile("luigi", 1'000);
    LinkTransport                host;
    GameContext                  h = hostCopy(false, "");
    ASSERT_EQ(host.openInProcess("profile ahead of hello", false, false), retropp::net::Status::Ok);
    retropp::net::Link far;
    openHandLink(far, "profile ahead of hello");

    ASSERT_EQ(far.peer(0).send(sys::LinkMessage::PROFILE, sys::profileFrame(joiners)), retropp::net::Status::Ok);
    drainFor(host, h, std::chrono::milliseconds(100));
    EXPECT_FALSE(h.connect.joinerKnocking) << "no HELLO yet";

    ASSERT_EQ(far.peer(0).send(sys::LinkMessage::HELLO, openHello()), retropp::net::Status::Ok);
    ASSERT_TRUE(drainUntil(host, h, [&] { return h.connect.joinerKnocking; }));
    EXPECT_EQ(h.link.opponentProfile, joiners);
}

TEST(LinkTransport, AProfileReadBeforeItsHelloStillReachesTheRoomsHost) {
    using namespace room_test;
    RoomOf r{"room profile ahead", 1, 4};
    const kirpich::LinkedProfile joiners = two_player_test::standInProfile("ann", 100);
    retropp::net::Link           far;
    openHandLink(far, RoomOf::pairName("room profile ahead", 0));

    ASSERT_EQ(far.peer(0).send(sys::LinkMessage::PROFILE, sys::profileFrame(joiners)), retropp::net::Status::Ok);
    drainFor(r.host.transport, r.host.game, std::chrono::milliseconds(100));
    EXPECT_FALSE(r.host.game.connect.joinerKnocking) << "no HELLO yet";

    ASSERT_EQ(far.peer(0).send(sys::LinkMessage::HELLO, openHello()), retropp::net::Status::Ok);
    ASSERT_TRUE(drainAllUntil({&r.host}, [&] { return r.host.game.connect.joinerKnocking; }));
    EXPECT_EQ(r.host.game.link.opponentProfile, joiners);
}

// A copy with no profile wired sends an empty one, which reads as a player with no username.
TEST(LinkTransport, ACopyWithNoProfileSendsAnEmptyOne) {
    LinkTransport host;
    LinkTransport joiner;
    GameContext   h = hostCopy(false, "");
    GameContext   j = atTitle();
    ASSERT_EQ(host.openInProcess("pairing empty", false, false), retropp::net::Status::Ok);
    ASSERT_EQ(joiner.openInProcess("pairing empty", true, false), retropp::net::Status::Ok);
    ASSERT_TRUE(drainUntil(host, h, [&] { return h.connect.joinerKnocking; }));
    EXPECT_EQ(h.link.opponentProfile, kirpich::LinkedProfile{});
    EXPECT_FALSE(h.link.opponentIconPending);
}

// The frame holds what the game can draw, whatever was put in it: a name of foreign bytes is none, and a
// count past its field is the most the field holds.
TEST(LinkTransport, AProfilesFrameReadsBackAsAProfile) {
    kirpich::LinkedProfile profile = two_player_test::standInProfile("a.b-9", 12);
    EXPECT_EQ(sys::linkedProfileOf(sys::profileFrame(profile)), profile);
    EXPECT_EQ(sys::profileFrame({}).name, (std::array<char, 8>{' ', ' ', ' ', ' ', ' ', ' ', ' ', ' '}));

    profile.figures.achievements = 70'000;
    EXPECT_EQ(sys::profileFrame(profile).achievements, 65'535);

    sys::ProfileFrame foreign;
    foreign.name.fill('\x7F');
    EXPECT_FALSE(sys::linkedProfileOf(foreign).name.has_value());
}

// Every figure the Profile screen's pages show crosses, and so does whether the one-player ones are shown.
TEST(LinkTransport, EveryFigureCrossesInTheProfile) {
    kirpich::LinkedProfile profile = two_player_test::standInProfile("eight888", 1);
    profile.figures = {.score             = 1,
                       .achievements      = 2,
                       .playSeconds       = 3,
                       .onePlayerRounds   = 4,
                       .onePlayerScore    = 4'294'967'295,
                       .onePlayerLines    = 6,
                       .onePlayerTetrises = 7,
                       .matches           = 8,
                       .matchesWon        = 9,
                       .matchesLost       = 10,
                       .twoPlayerRounds   = 11};
    const sys::ProfileFrame frame = sys::profileFrame(profile);
    EXPECT_EQ(frame.onePlayerScore, 4'294'967'295u);
    EXPECT_EQ(frame.matchesLost, 10u);
    EXPECT_TRUE(frame.singlePlayerShown);
    EXPECT_EQ(sys::linkedProfileOf(frame), profile);

    profile.singlePlayerShown = false;
    EXPECT_FALSE(sys::profileFrame(profile).singlePlayerShown);
    EXPECT_EQ(sys::linkedProfileOf(sys::profileFrame(profile)), profile);
}

// A player who hides their one-player figures reaches the other copy with them as zeros and the page gone.
TEST(LinkTransport, HiddenOnePlayerFiguresCrossAsHidden) {
    kirpich::PlayerProfile mine{};
    mine.name = kirpich::usernameFrom(kirpich::Username{'h', 'i', 'd', 'e', ' ', ' ', ' ', ' '});
    const kirpich::ProfileFigures figures{.score = 5, .onePlayerRounds = 3, .onePlayerScore = 900, .matchesWon = 2};
    const kirpich::LinkedProfile  sent = kirpich::linkedProfile(mine, figures, false);

    LinkTransport host{{}, [] { return kirpich::LinkedProfile{}; }};
    LinkTransport joiner{{}, [&sent] { return sent; }};
    GameContext   h = hostCopy(false, "");
    GameContext   j = atTitle();
    ASSERT_EQ(host.openInProcess("pairing hidden", false, false), retropp::net::Status::Ok);
    ASSERT_EQ(joiner.openInProcess("pairing hidden", true, false), retropp::net::Status::Ok);
    ASSERT_TRUE(drainUntil(host, h, [&] { return h.connect.joinerKnocking; }));
    ASSERT_TRUE(h.link.opponentProfile.has_value());
    EXPECT_FALSE(h.link.opponentProfile->singlePlayerShown);
    EXPECT_EQ(h.link.opponentProfile->figures.onePlayerRounds, 0u);
    EXPECT_EQ(h.link.opponentProfile->figures.onePlayerScore, 0u);
    EXPECT_EQ(h.link.opponentProfile->figures.score, 5u) << "the rest cross as they are";
    EXPECT_EQ(h.link.opponentProfile->figures.matchesWon, 2u);
}

// Whichever way the other player goes - denied, gone while held, or hung up on - their profile goes by the
// next drain, on both copies.
TEST(LinkTransport, AProfileGoesWithItsPlayer) {
    const auto other = [] { return two_player_test::standInProfile("guest", 5); };
    for (const std::string_view way : {"denied", "left", "reopened", "dropped"}) {
        const std::string pair = "pairing gone " + std::string{way};
        LinkTransport     host{{}, other};
        LinkTransport     joiner{{}, other};
        GameContext       h = hostCopy(false, "");
        GameContext       j = atTitle();
        ASSERT_EQ(host.openInProcess(pair, false, false), retropp::net::Status::Ok);
        ASSERT_EQ(joiner.openInProcess(pair, true, false), retropp::net::Status::Ok);
        ASSERT_TRUE(drainBothUntil(host, h, joiner, j, [&] {
            return h.connect.joinerKnocking && j.link.opponentProfile.has_value();
        })) << way;

        if (way == "denied") {
            host.decline();
        } else if (way == "left") {
            joiner.reopen();
        } else if (way == "reopened") {
            host.reopen();
        } else {
            ASSERT_TRUE(approveAndLink(host, h, joiner, j));
            joiner.reopen();
        }
        EXPECT_TRUE(drainBothUntil(host, h, joiner, j, [&] {
            return !h.link.opponentProfile.has_value() && !j.link.opponentProfile.has_value();
        })) << way;
        EXPECT_FALSE(h.link.opponentIconPending) << way;
        EXPECT_FALSE(j.link.opponentIconPending) << way;
    }
}

// A host that wants a password refuses a joiner that presents the wrong one: the REFUSED reaches the
// joiner, whose screen reads the wrong password and whose link is given up.
TEST(LinkTransport, AKeyedHostRefusesAWrongPassword) {
    LinkTransport host;
    LinkTransport joiner;
    GameContext   h = hostCopy(true, "secret");
    GameContext   j = atTitle();
    j.connect.status = ConnectStatus::DIALING;
    ASSERT_EQ(host.openInProcess("pairing wrong", false, false), retropp::net::Status::Ok);
    ASSERT_EQ(joiner.openInProcess("pairing wrong", true, false, "guess"), retropp::net::Status::Ok);

    ASSERT_TRUE(drainBothUntil(host, h, joiner, j,
                               [&] { return j.connect.status == ConnectStatus::REFUSED_PASSWORD; }));
    EXPECT_FALSE(j.link.linked);
    EXPECT_FALSE(joiner.accepted());
    EXPECT_FALSE(joiner.dialed()) << "the refused joiner's link is given up";
    EXPECT_FALSE(h.link.linked);
    EXPECT_FALSE(host.accepted());
}

// The same host accepts the joiner that presents its password.
TEST(LinkTransport, AKeyedHostAcceptsTheRightPassword) {
    LinkTransport host;
    LinkTransport joiner;
    GameContext   h = hostCopy(true, "secret");
    GameContext   j = atTitle();
    ASSERT_EQ(host.openInProcess("pairing right", false, false), retropp::net::Status::Ok);
    ASSERT_EQ(joiner.openInProcess("pairing right", true, false, "SECRET"), retropp::net::Status::Ok);

    ASSERT_TRUE(approveAndLink(host, h, joiner, j));
    EXPECT_TRUE(host.accepted());
}

// A host that denies the joiner it holds sends it away reading declined, and is free for
// the next.
TEST(LinkTransport, ADeniedJoinerReadsDeclined) {
    LinkTransport host;
    LinkTransport joiner;
    GameContext   h = hostCopy(false, "");
    GameContext   j = atTitle();
    j.connect.status = ConnectStatus::DIALING;
    ASSERT_EQ(host.openInProcess("pairing denied", false, false), retropp::net::Status::Ok);
    ASSERT_EQ(joiner.openInProcess("pairing denied", true, false), retropp::net::Status::Ok);
    ASSERT_TRUE(drainBothUntil(host, h, joiner, j, [&] { return h.connect.joinerKnocking; }));

    host.decline();
    h.connect.joinerKnocking = false;  // as the approval screen does
    ASSERT_TRUE(drainBothUntil(host, h, joiner, j,
                               [&] { return j.connect.status == ConnectStatus::DECLINED; }));
    EXPECT_FALSE(joiner.dialed()) << "the denied joiner's link is given up";
    EXPECT_FALSE(host.accepted());
    EXPECT_FALSE(h.connect.joinerKnocking);
    host.approve(h);
    EXPECT_FALSE(host.accepted()) << "no joiner is held";
}

// A joiner that goes while the host decides is held no more, and cannot be accepted.
TEST(LinkTransport, AHeldJoinerThatGoesIsLetGo) {
    LinkTransport host;
    auto          joiner = std::make_unique<LinkTransport>();
    GameContext   h      = hostCopy(false, "");
    GameContext   j      = atTitle();
    ASSERT_EQ(host.openInProcess("pairing left", false, false), retropp::net::Status::Ok);
    ASSERT_EQ(joiner->openInProcess("pairing left", true, false), retropp::net::Status::Ok);
    ASSERT_TRUE(drainBothUntil(host, h, *joiner, j, [&] { return h.connect.joinerKnocking; }));

    joiner.reset();
    ASSERT_TRUE(drainUntil(host, h, [&] { return !h.connect.joinerKnocking; }));
    host.approve(h);
    EXPECT_FALSE(host.accepted());
}

// The joiner's yes reaches the host that accepted it.
TEST(LinkTransport, TheJoinersYesReachesTheHost) {
    LinkTransport host;
    LinkTransport joiner;
    GameContext   h = hostCopy(false, "");
    GameContext   j = atTitle();
    ASSERT_EQ(host.openInProcess("pairing yes", false, false), retropp::net::Status::Ok);
    ASSERT_EQ(joiner.openInProcess("pairing yes", true, false), retropp::net::Status::Ok);
    joiner.confirm();  // no host has accepted this copy: nothing goes out
    ASSERT_TRUE(approveAndLink(host, h, joiner, j));
    for (int i = 0; i < 20; ++i) {
        host.drain(h);
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    EXPECT_FALSE(h.connect.joinerConfirmed);

    joiner.confirm();
    EXPECT_TRUE(drainUntil(host, h, [&] { return h.connect.joinerConfirmed; }));
}

// A joiner that hangs up before it has said yes has left no game: the host takes the next joiner and the
// statistics count nothing. One that goes after its yes is a dropped link.
TEST(LinkTransport, OnlyAnAgreedGameIsADroppedLink) {
    for (const bool agreed : {false, true}) {
        const std::string_view pair = agreed ? "pairing agreed" : "pairing not agreed";
        LinkTransport          host;
        LinkTransport          joiner;
        GameContext            h = hostCopy(false, "");
        GameContext            j = atTitle();
        ASSERT_EQ(host.openInProcess(pair, false, false), retropp::net::Status::Ok);
        ASSERT_EQ(joiner.openInProcess(pair, true, false), retropp::net::Status::Ok);
        ASSERT_TRUE(approveAndLink(host, h, joiner, j));
        if (agreed) {
            joiner.confirm();
            ASSERT_TRUE(drainUntil(host, h, [&] { return h.connect.joinerConfirmed; }));
        }
        joiner.reopen();
        ASSERT_TRUE(drainUntil(host, h, [&] { return !host.accepted(); }));
        EXPECT_FALSE(h.link.linked);
        EXPECT_EQ(h.stats.linkDrops, agreed ? 1u : 0u);
    }
}

// A host that is on no screen to show the joiner on answers that it is busy, though its listener is still
// open.
TEST(LinkTransport, AHostAwayFromItsWaitingScreenIsBusy) {
    LinkTransport host;
    LinkTransport joiner;
    GameContext   h = hostCopy(false, "");
    GameContext   j = atTitle();
    h.flow.gameState = GameState::TITLE_SCREEN;
    j.connect.status = ConnectStatus::DIALING;
    ASSERT_EQ(host.openInProcess("pairing away", false, false), retropp::net::Status::Ok);
    ASSERT_EQ(joiner.openInProcess("pairing away", true, false), retropp::net::Status::Ok);
    ASSERT_TRUE(drainBothUntil(host, h, joiner, j,
                               [&] { return j.connect.status == ConnectStatus::REFUSED_BUSY; }));
    EXPECT_FALSE(h.connect.joinerKnocking);
}

// Until a joiner is accepted the protocol's messages do not cross: a CLOCK queued on the unaccepted
// joiner is dropped rather than sent.
TEST(LinkTransport, NothingButThePairingCrossesBeforeAcceptance) {
    LinkTransport host;
    LinkTransport joiner;
    GameContext   h = hostCopy(true, "secret");
    GameContext   j = atTitle();
    ASSERT_EQ(host.openInProcess("pairing quiet", false, false), retropp::net::Status::Ok);
    ASSERT_EQ(joiner.openInProcess("pairing quiet", true, false, "guess"), retropp::net::Status::Ok);

    sys::clockOut(j, static_cast<std::uint8_t>(SerialRole::MASTER));
    joiner.send(j);
    EXPECT_TRUE(j.link.outgoing.empty());
    for (int i = 0; i < 20; ++i) {
        host.drain(h);
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    EXPECT_EQ(h.multiplayer.transferCompleted, 0);
    EXPECT_TRUE(h.link.outgoing.empty());
}

// Reopening leaves a transport with nothing accepted and the drop detection disarmed: the next drain
// reads no peer leaving.
TEST(LinkTransport, ReopeningGivesEverythingUp) {
    LinkTransport master;
    LinkTransport slave;
    ASSERT_EQ(master.openInProcess("pairing reopen", true), retropp::net::Status::Ok);
    ASSERT_EQ(slave.openInProcess("pairing reopen", false), retropp::net::Status::Ok);
    GameContext from = atTitle();
    ASSERT_TRUE(drainUntil(master, from, [&from] { return from.link.linked; }));
    EXPECT_TRUE(master.accepted());

    master.reopen();
    EXPECT_FALSE(master.accepted());
    EXPECT_FALSE(master.dialed());
    EXPECT_EQ(master.listeningPort(), 0);
    master.drain(from);
    EXPECT_FALSE(from.link.linked);
    EXPECT_EQ(from.stats.linkDrops, 0u) << "a reopened link reads no peer leaving";
}

// ── A room ──────────────────────────────────────────────────────────────────────────────────────────
//
// The room's copies run over the harness in room_test_support.h.

namespace {

using kirpich::LinkedProfile;
using kirpich::RoomKind;
using kirpich::systems::Room;
using room_test::drainAllUntil;
using room_test::nameOf;
using room_test::RelayedRoom;
using room_test::RoomCopy;
using room_test::RoomOf;
using room_test::settle;

}  // namespace

// Joiners are seated in the order they arrive, each told the whole room and its own seat; the ones already
// seated are told of each arrival; the host's screens read the room it holds.
TEST(LinkTransport, ARoomSeatsItsJoinersInArrivalOrder) {
    RoomOf   r{"room seats", 2, 4};
    RoomCopy ann{"ann"};
    RoomCopy bob{"bob"};
    ASSERT_TRUE(r.seat("room seats", 0, ann));
    EXPECT_EQ(ann.game.room.ownSeat, 1);
    EXPECT_EQ(ann.game.room.maxPlayers, 4);
    EXPECT_EQ(ann.game.room.kind, RoomKind::ENDLESS);
    EXPECT_FALSE(ann.game.room.standing);
    EXPECT_EQ(nameOf(ann.game.room.roster[0]), "host");
    EXPECT_EQ(ann.game.room.roster[1], ann.profile);

    ASSERT_TRUE(r.seat("room seats", 1, bob));
    EXPECT_EQ(bob.game.room.ownSeat, 2);
    ASSERT_TRUE(drainAllUntil({&r.host, &ann, &bob}, [&] { return ann.game.room.roster.size() == 3; }));
    EXPECT_EQ(ann.game.room.roster[2], bob.profile);
    EXPECT_EQ(ann.game.room.iconsPending, (std::vector<int>{0, 1, 2})) << "every seat with an icon of its own";

    EXPECT_TRUE(r.host.game.room.inRoom);
    EXPECT_TRUE(r.host.game.room.hosting);
    EXPECT_EQ(r.host.game.room.ownSeat, 0);
    ASSERT_EQ(r.host.game.room.roster.size(), 3u);
    EXPECT_EQ(r.host.game.room.roster[2], bob.profile);
}

// The welcome tells a joiner the room it has been let into before it confirms.
TEST(LinkTransport, TheWelcomeCarriesTheRoom) {
    RoomOf   r{"room welcome", 1, 6};
    RoomCopy ann{"ann"};
    ASSERT_EQ(ann.transport.openInProcess(RoomOf::pairName("room welcome", 0), true, false), retropp::net::Status::Ok);
    ASSERT_TRUE(drainAllUntil({&r.host, &ann}, [&] { return r.host.game.connect.joinerKnocking; }));
    r.host.transport.approve(r.host.game);
    EXPECT_FALSE(r.host.game.connect.joinerKnocking);
    ASSERT_TRUE(drainAllUntil({&r.host, &ann}, [&] { return ann.transport.accepted(); }));
    EXPECT_EQ(ann.game.room.kind, RoomKind::ENDLESS);
    EXPECT_EQ(ann.game.room.maxPlayers, 6);
    EXPECT_EQ(ann.game.room.welcomeCount, 1);
    EXPECT_FALSE(ann.game.room.inRoom) << "seated only once it confirms";
}

// A joiner arriving while the host is in a match waits: the host's player is asked only between matches.
TEST(LinkTransport, ARoomsArrivalWaitsUntilTheHostCanAsk) {
    RoomOf   r{"room waits", 1, 4};
    RoomCopy ann{"ann"};
    r.host.transport.holdOpen(false);
    ASSERT_EQ(ann.transport.openInProcess(RoomOf::pairName("room waits", 0), true, false), retropp::net::Status::Ok);
    settle({&r.host, &ann});
    EXPECT_FALSE(r.host.game.connect.joinerKnocking);
    r.host.transport.holdOpen(true);
    ASSERT_TRUE(drainAllUntil({&r.host, &ann}, [&] { return r.host.game.connect.joinerKnocking; }));
    EXPECT_EQ(r.host.game.link.opponentProfile, ann.profile);
}

// A room with every seat taken, held or welcomed refuses the next joiner as full.
TEST(LinkTransport, AFullRoomRefuses) {
    RoomOf   r{"room full", 2, 2};
    RoomCopy ann{"ann"};
    RoomCopy bob{"bob"};
    ASSERT_TRUE(r.seat("room full", 0, ann));
    ASSERT_EQ(bob.transport.openInProcess(RoomOf::pairName("room full", 1), true, false), retropp::net::Status::Ok);
    ASSERT_TRUE(drainAllUntil({&r.host, &ann, &bob},
                              [&] { return bob.game.connect.status == kirpich::ConnectStatus::ROOM_FULL; }));
    EXPECT_EQ(r.room.seats().size(), 2u);
}

TEST(LinkTransport, TheRoomIsFullBeforeThePasswordIsChecked) {
    EXPECT_EQ(sys::kRefusedFull, 5);
    EXPECT_EQ(pairingRefusal(hello("wrong"), true, "secret", false, true), sys::kRefusedFull);
    EXPECT_EQ(pairingRefusal(hello("wrong"), true, "secret", true, true), sys::kRefusedBusy);
    EXPECT_EQ(pairingRefusal(hello("wrong", 8), true, "secret", false, true), sys::kRefusedVersion);
}

// The first match is the host against the first joiner: the host plays it as a Host Game is played, and the
// joiner is told it plays seat 0 and does not clock.
TEST(LinkTransport, TheHostPlaysTheFirstMatch) {
    RoomOf   r{"room first", 2, 4};
    RoomCopy ann{"ann"};
    RoomCopy bob{"bob"};
    ASSERT_TRUE(r.seat("room first", 0, ann));
    ASSERT_TRUE(r.seat("room first", 1, bob));

    ASSERT_TRUE(r.host.transport.startRoomMatch(r.host.game));
    EXPECT_FALSE(r.host.transport.startRoomMatch(r.host.game)) << "one match at a time";
    EXPECT_EQ(r.host.game.room.matchStart, (kirpich::RoomMatchStart{.opponentSeat = 1, .clocks = true}));
    EXPECT_EQ(r.host.game.link.opponentProfile, ann.profile);
    ASSERT_TRUE(drainAllUntil({&r.host, &ann, &bob}, [&] {
        return ann.game.room.matchStart && bob.game.room.matchStart && r.host.game.link.linked;
    }));
    EXPECT_EQ(ann.game.room.matchStart, (kirpich::RoomMatchStart{.opponentSeat = 0, .clocks = false}));
    EXPECT_EQ(bob.game.room.matchStart, (kirpich::RoomMatchStart{})) << "bob waits";

    // The host's handshake reaches ann alone.
    ann.game.flow.gameState = GameState::ROOM_LOBBY;
    sys::startHandshake(r.host.game);
    ASSERT_TRUE(drainAllUntil({&r.host, &ann, &bob}, [&] { return ann.game.multiplayer.transferCompleted != 0; }));
    EXPECT_EQ(ann.game.multiplayer.role, SerialRole::SLAVE);
    EXPECT_EQ(bob.game.multiplayer.transferCompleted, 0);
}

// The first report ends the match: the winner stands first, the loser goes to the back, and every member is
// sent the queue as it now stands and the end.
TEST(LinkTransport, AMatchsEndReachesEveryMember) {
    RoomOf   r{"room end", 2, 4};
    RoomCopy ann{"ann"};
    RoomCopy bob{"bob"};
    ASSERT_TRUE(r.seat("room end", 0, ann));
    ASSERT_TRUE(r.seat("room end", 1, bob));
    ASSERT_TRUE(r.host.transport.startRoomMatch(r.host.game));
    ASSERT_TRUE(drainAllUntil({&r.host, &ann, &bob}, [&] { return ann.game.room.matchStart.has_value(); }));

    ann.transport.reportResult(ann.game, true);
    ASSERT_TRUE(drainAllUntil({&r.host, &ann, &bob}, [&] { return bob.game.room.lastMatch.has_value(); }));
    EXPECT_EQ(r.room.standing(), 0);
    EXPECT_EQ(r.room.seats()[0].peer, r.room.seats()[0].peer);
    EXPECT_EQ(nameOf(r.room.seats()[0].profile), "ann");
    EXPECT_EQ(nameOf(r.room.seats()[2].profile), "host");
    EXPECT_FALSE(r.host.game.link.linked) << "the host plays nobody between matches";

    const kirpich::MatchEnd expected{.winner = 0, .loser = 2, .next = 1};
    EXPECT_EQ(bob.game.room.lastMatch, expected);
    ASSERT_TRUE(drainAllUntil({&r.host, &ann, &bob}, [&] { return ann.game.room.lastMatch.has_value(); }));
    EXPECT_EQ(ann.game.room.lastMatch, expected);
    EXPECT_EQ(ann.game.room.ownSeat, 0);
    EXPECT_EQ(bob.game.room.ownSeat, 1);
    EXPECT_EQ(bob.game.room.standing, 0);
    EXPECT_EQ(nameOf(bob.game.room.roster[2]), "host");
    EXPECT_EQ(r.host.game.room.lastMatch, expected);
    EXPECT_EQ(r.host.game.room.ownSeat, 2);
    // The queue every member is sent counts the match in its two players' records.
    for (const RoomCopy* c : {&ann, &bob, &r.host}) {
        EXPECT_EQ(c->game.room.roster[0].figures.matches, 1u) << "ann's record, on every copy";
        EXPECT_EQ(c->game.room.roster[0].figures.matchesWon, 1u);
        EXPECT_EQ(c->game.room.roster[2].figures.matchesLost, 1u) << "the host's";
    }

    r.host.transport.reportResult(r.host.game, true);
    settle({&r.host, &ann, &bob});
    EXPECT_EQ(r.room.standing(), 0) << "a report with no match changes nothing";
    EXPECT_EQ(nameOf(r.room.seats()[0].profile), "ann");
}

// The host, playing, ends the match by its own report.
TEST(LinkTransport, ThePlayingHostsReportEndsTheMatch) {
    RoomOf   r{"room host report", 1, 4};
    RoomCopy ann{"ann"};
    ASSERT_TRUE(r.seat("room host report", 0, ann));
    ASSERT_TRUE(r.host.transport.startRoomMatch(r.host.game));
    r.host.transport.reportResult(r.host.game, false);
    EXPECT_EQ(nameOf(r.room.seats()[0].profile), "ann");
    ASSERT_TRUE(drainAllUntil({&r.host, &ann}, [&] { return ann.game.room.lastMatch.has_value(); }));
    EXPECT_EQ(ann.game.room.lastMatch, (kirpich::MatchEnd{.winner = 0, .loser = 1, .next = 1}));
}

namespace {

// A copy waiting at the last barrier of a match as its slave, for the master's code.
void waitAtTheLastBarrier(GameContext& game) {
    game.multiplayer.role          = SerialRole::SLAVE;
    game.multiplayer.protocolState = kirpich::SerialState::ACKNOWLEDGE;
    game.link.serialEnabled        = true;
}

// The master crosses the last barrier - its code goes out on that frame - and reports on the next; both have
// reached the host before the host reads either.
void crossTheLastBarrierAndReport(RoomCopy& master, bool won) {
    sys::clockOut(master.game, kirpich::kBarrierRematchMaster);
    master.transport.send(master.game);
    master.transport.reportResult(master.game, won);
    std::this_thread::sleep_for(std::chrono::milliseconds(20));
}

}  // namespace

// The host, playing a match as the slave, still reads the master's last barrier code when the master's report
// arrives with it and ends the match, and plays nobody after it.
TEST(LinkTransport, TheHostReadsTheMastersLastCodeThoughTheReportEndsTheMatch) {
    RoomOf   r{"room last code", 1, 4};
    RoomCopy ann{"ann"};
    ASSERT_TRUE(r.seat("room last code", 0, ann));
    ASSERT_TRUE(r.host.transport.startRoomMatch(r.host.game));
    r.host.transport.reportResult(r.host.game, false);  // ann stands first, and clocks the next match
    ann.transport.reportResult(ann.game, true);          // her report of it, used up, so her next one counts
    settle({&r.host, &ann});
    ASSERT_TRUE(r.host.transport.startRoomMatch(r.host.game));
    ASSERT_TRUE(drainAllUntil({&r.host, &ann}, [&] {
        return ann.game.room.matchStart && ann.game.room.matchStart->clocks && r.host.game.link.linked;
    }));

    waitAtTheLastBarrier(r.host.game);
    crossTheLastBarrierAndReport(ann, false);
    ASSERT_TRUE(drainAllUntil({&r.host, &ann}, [&] {
        return r.host.game.multiplayer.rx == kirpich::kBarrierRematchMaster;
    })) << "the code the host's copy waits on";
    EXPECT_TRUE(r.host.game.room.lastMatch.has_value()) << "the report ended the match";
    EXPECT_FALSE(r.host.game.link.linked) << "the host plays nobody between matches";
}

// A match between two joiners crosses through the host: ann, first in the queue, clocks; her CLOCK reaches bob
// and his SHIFT reaches her, and the host's own protocol reads none of it.
TEST(LinkTransport, TwoJoinersMatchCrossesThroughTheHost) {
    RelayedRoom room{"room relay"};
    RoomCopy&   ann = room.ann;
    RoomCopy&   bob = room.bob;
    RoomOf&     r   = room.r;
    EXPECT_EQ(ann.game.room.matchStart, (kirpich::RoomMatchStart{.opponentSeat = 1, .clocks = true}));
    EXPECT_EQ(bob.game.room.matchStart, (kirpich::RoomMatchStart{.opponentSeat = 0, .clocks = false}));
    EXPECT_EQ(r.host.game.room.matchStart, (kirpich::RoomMatchStart{}));

    sys::startHandshake(ann.game);
    ASSERT_TRUE(drainAllUntil({&r.host, &ann, &bob}, [&] { return bob.game.multiplayer.transferCompleted != 0; }));
    EXPECT_EQ(bob.game.multiplayer.role, SerialRole::SLAVE);
    ASSERT_TRUE(drainAllUntil({&r.host, &ann, &bob}, [&] { return ann.game.multiplayer.transferCompleted != 0; }));
    EXPECT_EQ(ann.game.multiplayer.role, SerialRole::MASTER);
    EXPECT_EQ(r.host.game.multiplayer.transferCompleted, 0);
}

// The relay passes the master's last barrier code on before the master's report, arriving with it, ends the match.
TEST(LinkTransport, TheRelayPassesTheMastersLastCodeBeforeItsReport) {
    RelayedRoom room{"room relay last code"};
    RoomCopy&   ann = room.ann;
    RoomCopy&   bob = room.bob;
    RoomOf&     r   = room.r;
    ann.transport.reportResult(ann.game, true);  // her report of the first match, late, used up
    settle({&r.host, &ann, &bob});

    waitAtTheLastBarrier(bob.game);
    crossTheLastBarrierAndReport(ann, true);
    ASSERT_TRUE(drainAllUntil({&r.host, &ann, &bob}, [&] {
        return bob.game.multiplayer.rx == kirpich::kBarrierRematchMaster;
    })) << "the code bob's copy waits on";
    ASSERT_TRUE(drainAllUntil({&r.host, &ann, &bob}, [&] { return bob.game.room.lastMatch.has_value(); }));
    EXPECT_EQ(nameOf(r.room.seats()[0].profile), "ann") << "the report ended the match";
}

// The round's own messages cross too: the master's rules reach the slave.
TEST(LinkTransport, TheRelayCarriesTheRoundsRules) {
    RelayedRoom room{"room relay order"};
    RoomCopy&   ann = room.ann;
    RoomCopy&   bob = room.bob;
    ann.game.flow.twoPlayerHeart        = 1;
    ann.game.flow.twoPlayerRules.wins   = 7;
    ann.game.link.sendRules             = true;
    bob.game.multiplayer.role           = SerialRole::SLAVE;
    ann.transport.send(ann.game);
    ASSERT_TRUE(drainAllUntil({&room.r.host, &ann, &bob}, [&] { return bob.game.flow.twoPlayerRules.wins == 7; }));
    EXPECT_EQ(bob.game.flow.twoPlayerHeart, 1);
}

// The two messages beside the protocol cross too, each way: a player's field reaches the other while both
// rounds are on screen, and so does whether a player holds the round paused. The host's own copy reads
// neither.
TEST(LinkTransport, TheRelayCarriesTheFieldAndThePause) {
    RelayedRoom room{"room relay field"};
    RoomCopy&   ann = room.ann;
    RoomCopy&   bob = room.bob;
    RoomOf&     r   = room.r;
    ann.game.flow.gameState   = GameState::TWO_PLAYER_GAME;
    bob.game.flow.gameState   = GameState::TWO_PLAYER_GAME;
    r.host.game.flow.gameState = GameState::ROOM_LOBBY;
    ann.game.display.displayedMap()[0][2] = 0x5A;

    const kirpich::FieldFrame sent = sys::fieldFrame(ann.game);
    ann.transport.send(ann.game);
    ASSERT_TRUE(drainAllUntil({&r.host, &ann, &bob}, [&] { return bob.game.link.opponent == sent; }));
    EXPECT_EQ(bob.game.link.opponent.cells[0], 0x5A);
    EXPECT_EQ(r.host.game.link.opponent, kirpich::FieldFrame{}) << "the host relays the field and keeps none";

    bob.game.link.pausedHere = true;
    bob.game.link.sendPause  = true;
    bob.transport.send(bob.game);
    ASSERT_TRUE(drainAllUntil({&r.host, &ann, &bob}, [&] { return ann.game.link.pausedThere; }));
    EXPECT_FALSE(r.host.game.link.pausedThere) << "the host relays the pause and reads none";
}

// A player who leaves a match between joiners hands it to the other, who is told; every member is told who
// left and that the match is over, the other the winner.
TEST(LinkTransport, APlayerLeavingARelayedMatchHandsItToTheOther) {
    RelayedRoom room{"room relay leave"};
    RoomCopy&   ann = room.ann;
    RoomCopy&   bob = room.bob;
    RoomOf&     r   = room.r;
    bob.game.flow.gameState = GameState::TWO_PLAYER_GAME;
    bob.game.multiplayer.role = SerialRole::SLAVE;

    ann.transport.announceLeaving();
    ASSERT_TRUE(drainAllUntil({&r.host, &bob}, [&] { return bob.game.flow.gameState == GameState::ROOM_RESULT; }));
    EXPECT_TRUE(bob.game.roomScreen.won) << "the player left behind wins";
    ASSERT_TRUE(drainAllUntil({&r.host, &bob}, [&] { return bob.game.room.lastMatch.has_value(); }));
    EXPECT_EQ(bob.game.room.lastMatch, (kirpich::MatchEnd{.winner = 0, .loser = -1, .next = 1}));
    ASSERT_EQ(bob.game.room.departures.size(), 1u);
    EXPECT_EQ(nameOf(bob.game.room.departures[0]), "ann");
    EXPECT_EQ(bob.game.room.ownSeat, 0);
    ASSERT_EQ(bob.game.room.roster.size(), 2u);
    EXPECT_EQ(bob.game.room.roster[0].figures.matches, 1u) << "the match counts in bob's record, abandoned";
    EXPECT_EQ(bob.game.room.roster[0].figures.matchesWon, 0u);
    EXPECT_EQ(nameOf(bob.game.room.roster[1]), "host");
    EXPECT_EQ(r.room.seats().size(), 2u);
    ASSERT_EQ(r.host.game.room.departures.size(), 1u);
}

// A player waiting who goes between matches leaves the room: the others drop the seat at once, and its name
// is told with the next match's end.
TEST(LinkTransport, APlayerLeavingBetweenMatchesIsToldAtTheNextEnd) {
    RoomOf   r{"room leave between", 2, 4};
    RoomCopy ann{"ann"};
    auto     bob = std::make_unique<RoomCopy>("bob");
    ASSERT_TRUE(r.seat("room leave between", 0, ann));
    ASSERT_TRUE(r.seat("room leave between", 1, *bob));
    ASSERT_TRUE(drainAllUntil({&r.host, &ann, bob.get()}, [&] { return ann.game.room.roster.size() == 3; }));

    bob.reset();
    ASSERT_TRUE(drainAllUntil({&r.host, &ann}, [&] { return ann.game.room.roster.size() == 2; }));
    EXPECT_EQ(r.room.seats().size(), 2u);
    EXPECT_TRUE(ann.game.room.departures.empty());

    ASSERT_TRUE(r.host.transport.startRoomMatch(r.host.game));
    r.host.transport.reportResult(r.host.game, true);
    ASSERT_TRUE(drainAllUntil({&r.host, &ann}, [&] { return !ann.game.room.departures.empty(); }));
    EXPECT_EQ(nameOf(ann.game.room.departures[0]), "bob");
    ASSERT_EQ(r.host.game.room.departures.size(), 1u);
}

// The host's own opponent leaving hands the host the match, on the host's own copy.
TEST(LinkTransport, TheHostsOpponentLeavingHandsTheHostTheMatch) {
    RoomOf r{"room host opponent", 1, 4};
    auto   ann = std::make_unique<RoomCopy>("ann");
    ASSERT_TRUE(r.seat("room host opponent", 0, *ann));
    ASSERT_TRUE(r.host.transport.startRoomMatch(r.host.game));
    r.host.game.flow.gameState    = GameState::TWO_PLAYER_GAME;
    r.host.game.multiplayer.role  = SerialRole::MASTER;
    ann.reset();
    ASSERT_TRUE(drainAllUntil({&r.host}, [&] { return r.host.game.flow.gameState == GameState::ROOM_RESULT; }));
    EXPECT_EQ(r.host.game.room.lastMatch, (kirpich::MatchEnd{.winner = 0, .loser = -1, .next = std::nullopt}));
    EXPECT_FALSE(r.host.transport.accepted());
}

// A room's host going takes every member to the dropped-link notice, wherever it is.
TEST(LinkTransport, TheHostGoingDropsEveryMember) {
    auto     r = std::make_unique<RoomOf>("room host goes", 1, 4);
    RoomCopy ann{"ann"};
    ASSERT_TRUE(r->seat("room host goes", 0, ann));
    ann.game.flow.gameState = GameState::ROOM_LOBBY;
    r.reset();
    ASSERT_TRUE(drainAllUntil({&ann}, [&] { return ann.game.flow.gameState == GameState::LINK_DROPPED; }));
    EXPECT_FALSE(ann.game.room.inRoom);
}

// A seat, its player and where they stand cross whole; the room's messages are their fields: a ROOM eight bytes
// behind the engine's header and a SEAT 152.
TEST(LinkTransport, TheRoomsMessagesAreTheirFields) {
    const LinkedProfile            profile  = two_player_test::standInProfile("cat", 42);
    const kirpich::RoomSeatStanding standing{.seriesWins = 7, .seriesLosses = 250, .eliminated = true};
    const sys::SeatFrame frame  = sys::seatFrame(3, profile, standing);
    EXPECT_EQ(frame.seat, 3);
    EXPECT_EQ(sys::linkedProfileOf(frame), profile);
    EXPECT_EQ(sys::standingOf(frame), standing);
    EXPECT_EQ(sys::standingOf(sys::seatFrame(1, profile)), kirpich::RoomSeatStanding{}) << "none unless given";
    EXPECT_EQ(decltype(retropp::net::wire(
                  &sys::SeatFrame::seat, &sys::SeatFrame::name, &sys::SeatFrame::iconEdited, &sys::SeatFrame::icon,
                  &sys::SeatFrame::score, &sys::SeatFrame::achievements, &sys::SeatFrame::playSeconds,
                  &sys::SeatFrame::onePlayerRounds, &sys::SeatFrame::onePlayerScore, &sys::SeatFrame::onePlayerLines,
                  &sys::SeatFrame::onePlayerTetrises, &sys::SeatFrame::matches, &sys::SeatFrame::matchesWon,
                  &sys::SeatFrame::matchesLost, &sys::SeatFrame::twoPlayerRounds, &sys::SeatFrame::singlePlayerShown,
                  &sys::SeatFrame::seriesWins, &sys::SeatFrame::seriesLosses, &sys::SeatFrame::eliminated))::kSize,
              152u);
    EXPECT_EQ(decltype(retropp::net::wire(&sys::WelcomeFrame::version, &sys::WelcomeFrame::ghost,
                                          &sys::WelcomeFrame::wins, &sys::WelcomeFrame::kind,
                                          &sys::WelcomeFrame::count, &sys::WelcomeFrame::maxPlayers))::kSize,
              6u);
    EXPECT_EQ(decltype(retropp::net::wire(&sys::RoomFrame::ownSeat, &sys::RoomFrame::maxPlayers,
                                          &sys::RoomFrame::kind, &sys::RoomFrame::standing, &sys::RoomFrame::games,
                                          &sys::RoomFrame::gamesPlayed, &sys::RoomFrame::phase,
                                          &sys::RoomFrame::winner))::kSize,
              8u);
    EXPECT_EQ(decltype(retropp::net::wire(&sys::MatchEndFrame::winner, &sys::MatchEndFrame::loser,
                                          &sys::MatchEndFrame::next))::kSize,
              3u);
    EXPECT_EQ(sys::kNoSeat, 0xFF);
    EXPECT_EQ(sys::linkMessages().rows().size(), 23u);
}

// A player waiting who leaves while the host plays a match is told to the host with that match's end, whichever of
// the two reports it.
TEST(LinkTransport, AWaitingPlayerWhoLeavesIsToldToTheHostWithTheMatchsEnd) {
    for (const bool hostReports : {true, false}) {
        const std::string tag = hostReports ? "room host told a" : "room host told b";
        RoomOf            r{tag, 2, 4};
        RoomCopy          ann{"ann"};
        RoomCopy          bob{"bob"};
        ASSERT_TRUE(r.seat(tag, 0, ann));
        ASSERT_TRUE(r.seat(tag, 1, bob));
        ASSERT_TRUE(r.host.transport.startRoomMatch(r.host.game));  // the host against ann; bob waits
        ASSERT_TRUE(drainAllUntil({&r.host, &ann, &bob}, [&] { return ann.game.room.matchStart.has_value(); }));

        bob.transport.announceLeaving();
        ASSERT_TRUE(drainAllUntil({&r.host, &ann}, [&] { return r.room.seats().size() == 2; }));
        EXPECT_TRUE(r.host.game.room.departures.empty()) << "told with the match's end, not before";

        if (hostReports) {
            r.host.transport.reportResult(r.host.game, true);
        } else {
            ann.transport.reportResult(ann.game, false);
        }
        ASSERT_TRUE(drainAllUntil({&r.host, &ann}, [&] { return r.host.game.room.lastMatch.has_value(); }));
        ASSERT_EQ(r.host.game.room.departures.size(), 1u) << (hostReports ? "the host reported" : "ann reported");
        EXPECT_EQ(nameOf(r.host.game.room.departures[0]), "bob");
        ASSERT_TRUE(drainAllUntil({&r.host, &ann}, [&] { return ann.game.room.lastMatch.has_value(); }));
        ASSERT_EQ(ann.game.room.departures.size(), 1u);
    }
}

// A room's host and one guest over the transport, each running the game's handlers as the program does: two
// matches end to end, either player winning the first, the host starting each as soon as it can and the master
// pressing through the music screen as soon as it is there. The second match starts before the loser's report
// of the first can arrive, which must not end it.
TEST(LinkTransport, TwoMatchesInARoomRunEndToEnd) {
    for (const bool hostWinsFirst : {true, false}) {
        const std::string tag = hostWinsFirst ? "room end to end a" : "room end to end b";
        RoomOf            r{tag, 1, 4};
        RoomCopy          ann{"ann"};
        ASSERT_TRUE(r.seat(tag, 0, ann));
        for (RoomCopy* c : {&r.host, &ann}) {
            c->game.multiplayer.isMultiplayer = true;
            c->game.flow.twoPlayerRules.wins  = 1;
            c->game.flow.gameState            = GameState::ROOM_LOBBY;
        }
        r.host.game.room.hosting = true;

        const auto draw = two_player_test::standInDraw();
        struct Wired {
            sys::GameStateDispatcher dispatcher;
            retropp::ActionSet       held;
        };
        Wired host, guest;
        const auto install = [&](Wired& w, RoomCopy& c) {
            const sys::TwoPlayerWiring wiring{.draw = draw, .garbageFold = two_player_test::standInFold()};
            sys::installTwoPlayerSetupHandlers(w.dispatcher, wiring);
            sys::installTwoPlayerRoundHandler(w.dispatcher, wiring);
            sys::installTwoPlayerVictoryHandlers(w.dispatcher, nullptr);
            sys::installGameplayHandlers(w.dispatcher, sys::GameplayWiring{.draw = draw});
            sys::installLinkNotice(w.dispatcher);
            sys::installRoomScreens(
                w.dispatcher,
                sys::RoomWiring{.startMatch = [&c] { return c.transport.startRoomMatch(c.game); },
                                .report     = [&c](bool won) { c.transport.reportResult(c.game, won); }},
                {});
        };
        install(host, r.host);
        install(guest, ann);

        const auto tick = [&] {
            for (auto [w, c] : {std::pair{&host, &r.host}, std::pair{&guest, &ann}}) {
                c->transport.holdOpen(c == &r.host);
                c->transport.drain(c->game);
                w->dispatcher.tick(c->game, w->held);
                sys::linkBeat(c->game);
                sys::animateLineClear(c->game, draw);
                sys::playingFieldWipeTick(c->game, draw);
                c->transport.send(c->game);
            }
            std::this_thread::sleep_for(std::chrono::microseconds(200));
        };
        const auto runUntil = [&](const std::function<bool()>& done, int limit = 6000) {
            for (int i = 0; i < limit; ++i) {
                if (done()) return true;
                tick();
            }
            return done();
        };
        const auto press = [&](Wired& w, kirpich::Action a) {
            w.held.set(retropp::actionId(a), true);
            tick();
            w.held = retropp::ActionSet{};
            tick();
        };
        const auto state = [](const RoomCopy& c) { return int(c.game.flow.gameState); };

        for (int match = 0; match < 2; ++match) {
            // The host starts the match from where it is: the lobby, or the end-of-match screen.
            press(host, kirpich::Action::Start);
            const bool music = runUntil([&] {
                return r.host.game.flow.gameState == GameState::SELECT_2P_MUSIC &&
                       ann.game.flow.gameState == GameState::SELECT_2P_MUSIC;
            }, 3000);
            ASSERT_TRUE(music) << "first " << hostWinsFirst << " match " << match << " host " << state(r.host)
                               << " guest " << state(ann) << " room match " << r.room.match().has_value();
            Wired& masterSide = r.host.game.multiplayer.role == SerialRole::MASTER ? host : guest;
            press(masterSide, kirpich::Action::Start);
            const bool height = runUntil([&] {
                return r.host.game.flow.gameState == GameState::SELECT_2P_HEIGHT &&
                       ann.game.flow.gameState == GameState::SELECT_2P_HEIGHT;
            }, 3000);
            ASSERT_TRUE(height) << "first " << hostWinsFirst << " match " << match << " host " << state(r.host)
                                << " guest " << state(ann) << " host role " << int(r.host.game.multiplayer.role)
                                << " guest role " << int(ann.game.multiplayer.role);
            press(masterSide, kirpich::Action::Start);
            ASSERT_TRUE(runUntil([&] {
                return r.host.game.flow.gameState == GameState::TWO_PLAYER_GAME &&
                       ann.game.flow.gameState == GameState::TWO_PLAYER_GAME;
            }, 3000)) << "round " << state(r.host) << " " << state(ann);
            RoomCopy& winner = (match == 0) == hostWinsFirst ? r.host : ann;
            winner.game.multiplayer.linesGoalReached = true;
            ASSERT_TRUE(runUntil([&] {
                return r.host.game.flow.gameState == GameState::ROOM_RESULT &&
                       ann.game.flow.gameState == GameState::ROOM_RESULT && r.host.game.room.canStart;
            })) << "first " << hostWinsFirst << " match " << match << " result host " << state(r.host) << " guest "
                << state(ann) << " host role " << int(r.host.game.multiplayer.role) << " host rx "
                << int(r.host.game.multiplayer.rx) << " guest rx " << int(ann.game.multiplayer.rx) << " host phase "
                << int(r.host.game.multiplayer.protocolState) << " guest phase "
                << int(ann.game.multiplayer.protocolState);
        }
    }
}

// The host loses the first match of a room of three, and starts the next from its end-of-match screen: the two
// joiners play it through the host, and the host goes to watch it once its round reaches it.
TEST(LinkTransport, AHostThatLostWatchesTheNextMatch) {
    const std::string tag = "room host lost";
    RoomOf            r{tag, 2, 4};
    RoomCopy          ann{"ann"};
    RoomCopy          bob{"bob"};
    ASSERT_TRUE(r.seat(tag, 0, ann));
    ASSERT_TRUE(r.seat(tag, 1, bob));
    for (RoomCopy* c : {&r.host, &ann, &bob}) {
        c->game.multiplayer.isMultiplayer = true;
        c->game.flow.twoPlayerRules.wins  = 1;
        c->game.flow.gameState            = GameState::ROOM_LOBBY;
    }
    r.host.game.room.hosting = true;

    const auto draw = two_player_test::standInDraw();
    struct Wired {
        sys::GameStateDispatcher dispatcher;
        retropp::ActionSet       held;
    };
    Wired host, annW, bobW;
    const auto install = [&](Wired& w, RoomCopy& c) {
        const sys::TwoPlayerWiring wiring{.draw = draw, .garbageFold = two_player_test::standInFold()};
        sys::installTwoPlayerSetupHandlers(w.dispatcher, wiring);
        sys::installTwoPlayerRoundHandler(w.dispatcher, wiring);
        sys::installTwoPlayerVictoryHandlers(w.dispatcher, nullptr);
        sys::installGameplayHandlers(w.dispatcher, sys::GameplayWiring{.draw = draw});
        sys::installLinkNotice(w.dispatcher);
        sys::installRoomScreens(
            w.dispatcher,
            sys::RoomWiring{.startMatch = [&c] { return c.transport.startRoomMatch(c.game); },
                            .report     = [&c](bool won) { c.transport.reportResult(c.game, won); }},
            {});
    };
    install(host, r.host);
    install(annW, ann);
    install(bobW, bob);

    const auto tick = [&] {
        for (auto [w, c] : {std::pair{&host, &r.host}, std::pair{&annW, &ann}, std::pair{&bobW, &bob}}) {
            c->transport.holdOpen(c == &r.host);
            c->transport.drain(c->game);
            w->dispatcher.tick(c->game, w->held);
            sys::linkBeat(c->game);
            sys::animateLineClear(c->game, draw);
            sys::playingFieldWipeTick(c->game, draw);
            c->transport.send(c->game);
        }
        std::this_thread::sleep_for(std::chrono::microseconds(200));
    };
    const auto runUntil = [&](const std::function<bool()>& done, int limit = 6000) {
        for (int i = 0; i < limit; ++i) {
            if (done()) return true;
            tick();
        }
        return done();
    };
    const auto press = [&](Wired& w, kirpich::Action a) {
        w.held.set(retropp::actionId(a), true);
        tick();
        w.held = retropp::ActionSet{};
        tick();
    };
    const auto state = [](const RoomCopy& c) { return int(c.game.flow.gameState); };
    const auto playMatch = [&](RoomCopy& a, Wired& aW, RoomCopy& b, Wired& bW, RoomCopy& winner) {
        const bool music = runUntil([&] {
            return a.game.flow.gameState == GameState::SELECT_2P_MUSIC &&
                   b.game.flow.gameState == GameState::SELECT_2P_MUSIC;
        }, 3000);
        EXPECT_TRUE(music) << state(a) << " " << state(b);
        Wired& masterSide = a.game.multiplayer.role == SerialRole::MASTER ? aW : bW;
        press(masterSide, kirpich::Action::Start);
        EXPECT_TRUE(runUntil([&] {
            return a.game.flow.gameState == GameState::SELECT_2P_HEIGHT &&
                   b.game.flow.gameState == GameState::SELECT_2P_HEIGHT;
        }, 3000)) << state(a) << " " << state(b);
        press(masterSide, kirpich::Action::Start);
        EXPECT_TRUE(runUntil([&] {
            return a.game.flow.gameState == GameState::TWO_PLAYER_GAME &&
                   b.game.flow.gameState == GameState::TWO_PLAYER_GAME;
        }, 3000)) << "round " << state(a) << " " << state(b);
        winner.game.multiplayer.linesGoalReached = true;
    };

    // The first match: the host against ann, and ann wins.
    press(host, kirpich::Action::Start);
    playMatch(r.host, host, ann, annW, ann);
    ASSERT_TRUE(runUntil([&] {
        return r.host.game.flow.gameState == GameState::ROOM_RESULT &&
               ann.game.flow.gameState == GameState::ROOM_RESULT && r.host.game.room.canStart;
    })) << "result host " << state(r.host) << " ann " << state(ann) << " bob " << state(bob);
    EXPECT_TRUE(r.host.game.roomScreen.played);
    EXPECT_FALSE(r.host.game.roomScreen.won);

    // The host starts the next, ann against bob, from its end-of-match screen.
    press(host, kirpich::Action::Start);
    playMatch(ann, annW, bob, bobW, bob);
    EXPECT_TRUE(runUntil([&] { return r.host.game.flow.gameState == GameState::SPECTATING; }, 3000))
        << "host " << state(r.host) << " watching " << r.host.game.room.watching << " round "
        << r.host.game.room.watched.screen.roundOnScreen;
}

// A match a player leaves is reported by nobody, so the player left in it owes nothing: its report of the next
// match ends that match.
TEST(LinkTransport, AfterAnAbandonedMatchTheNextReportCounts) {
    RoomOf   r{"room abandoned report", 2, 4};
    RoomCopy ann{"ann"};
    RoomCopy bob{"bob"};
    ASSERT_TRUE(r.seat("room abandoned report", 0, ann));
    ASSERT_TRUE(r.seat("room abandoned report", 1, bob));
    ASSERT_TRUE(r.host.transport.startRoomMatch(r.host.game));  // the host against ann
    ASSERT_TRUE(drainAllUntil({&r.host, &ann, &bob}, [&] { return ann.game.room.matchStart.has_value(); }));
    ann.transport.announceLeaving();
    ASSERT_TRUE(drainAllUntil({&r.host, &bob}, [&] { return !r.room.match().has_value(); }));

    ASSERT_TRUE(r.host.transport.startRoomMatch(r.host.game));  // the host against bob
    ASSERT_TRUE(r.room.match().has_value());
    r.host.transport.reportResult(r.host.game, true);
    EXPECT_FALSE(r.room.match().has_value()) << "the host's report ends the match it played";
}

// A Series run to its end over three copies: every member is sent each seat's series score, the tie-breaker and the
// room's end with its winner, as the host's room holds them. Play again sends every member the queue in arrival
// order, the scores cleared and the room playing.
TEST(LinkTransport, ASeriesRunsToItsEndOnEveryCopy) {
    using kirpich::RoomPhase;
    RoomOf   r{"room series", 2, 4, RoomKind::SERIES, 2};
    RoomCopy ann{"ann"};
    RoomCopy bob{"bob"};
    ASSERT_TRUE(r.seat("room series", 0, ann));
    ASSERT_TRUE(r.seat("room series", 1, bob));
    EXPECT_EQ(ann.game.room.kind, RoomKind::SERIES);
    EXPECT_EQ(ann.game.room.games, 2);
    EXPECT_EQ(ann.game.room.phase, RoomPhase::PLAYING);
    const auto score = [](const RoomCopy& c, std::size_t seat) {
        const kirpich::RoomSeatStanding s = c.game.room.standings.at(seat);
        return std::to_string(s.seriesWins) + "-" + std::to_string(s.seriesLosses);
    };
    // A ROOM empties a member's roster and the SEATs behind it fill it again, and a drain can read the ROOM
    // before they arrive: every wait below holds until the whole roster has.
    const auto seated = [](const RoomCopy& c) {
        return c.game.room.roster.size() == 3 && c.game.room.standings.size() == 3;
    };

    ASSERT_TRUE(r.host.transport.startRoomMatch(r.host.game));  // the host against ann
    r.host.transport.reportResult(r.host.game, true);           // host, bob, ann
    ASSERT_TRUE(drainAllUntil({&r.host, &ann, &bob}, [&] { return ann.game.room.gamesPlayed == 1 && seated(ann); }));
    EXPECT_EQ(score(ann, 0), "1-0");
    EXPECT_EQ(score(ann, 2), "0-1");

    ASSERT_TRUE(r.host.transport.startRoomMatch(r.host.game));  // the host against bob
    r.host.transport.reportResult(r.host.game, false);          // bob wins: tied with the host
    ASSERT_TRUE(drainAllUntil({&r.host, &ann, &bob},
                              [&] { return bob.game.room.phase == RoomPhase::TIE_BREAK && seated(bob); }));
    EXPECT_EQ(nameOf(bob.game.room.roster[0]), "bob") << "the tied two at the front";
    EXPECT_EQ(nameOf(bob.game.room.roster[1]), "host");
    EXPECT_EQ(score(bob, 0), "1-0");
    EXPECT_EQ(score(bob, 1), "1-1");
    EXPECT_EQ(bob.game.room.gamesPlayed, 2);
    EXPECT_EQ(r.host.game.room.phase, RoomPhase::TIE_BREAK);
    ASSERT_TRUE(drainAllUntil({&r.host, &ann, &bob}, [&] { return ann.game.room.lastMatch.has_value(); }));
    EXPECT_FALSE(ann.game.room.lastMatch->next) << "nobody is the next challenger at the tie-breaker";

    ASSERT_TRUE(r.host.transport.startRoomMatch(r.host.game));  // the tie-breaker: bob against the host
    r.host.transport.reportResult(r.host.game, true);           // the host wins it
    ASSERT_TRUE(drainAllUntil({&r.host, &ann, &bob}, [&] { return ann.game.room.phase == RoomPhase::OVER && seated(ann); }));
    ASSERT_TRUE(ann.game.room.winner);
    EXPECT_EQ(nameOf(ann.game.room.roster[static_cast<std::size_t>(*ann.game.room.winner)]), "host");
    EXPECT_EQ(r.host.game.room.winner, ann.game.room.winner);
    EXPECT_EQ(ann.game.room.gamesPlayed, 2) << "the tie-breaker is not one of the games";
    EXPECT_FALSE(r.host.game.room.canStart);

    r.host.transport.restartRoom(r.host.game);
    ASSERT_TRUE(drainAllUntil({&r.host, &ann, &bob}, [&] {
        return ann.game.room.phase == RoomPhase::PLAYING && bob.game.room.phase == RoomPhase::PLAYING && seated(ann) &&
               seated(bob) && ann.game.room.standings == std::vector<kirpich::RoomSeatStanding>(3) &&
               bob.game.room.standings == std::vector<kirpich::RoomSeatStanding>(3);
    }));
    for (const RoomCopy* c : {&ann, &bob, &r.host}) {
        ASSERT_EQ(c->game.room.roster.size(), 3u);
        EXPECT_EQ(nameOf(c->game.room.roster[0]), "host") << "arrival order";
        EXPECT_EQ(nameOf(c->game.room.roster[1]), "ann");
        EXPECT_EQ(nameOf(c->game.room.roster[2]), "bob");
        EXPECT_EQ(c->game.room.standings, std::vector<kirpich::RoomSeatStanding>(3)) << "the scores cleared";
        EXPECT_EQ(c->game.room.gamesPlayed, 0);
        EXPECT_FALSE(c->game.room.winner);
    }
    EXPECT_EQ(ann.game.room.ownSeat, 1);
    EXPECT_TRUE(r.host.game.room.canStart);
}

// A player who leaves while they wait can end a Knockout: every member is sent the room's end.
TEST(LinkTransport, AKnockoutsEndByALeavingPlayerReachesEveryMember) {
    using kirpich::RoomPhase;
    RoomOf   r{"room knockout", 2, 4, RoomKind::KNOCKOUT};
    RoomCopy ann{"ann"};
    auto     bob = std::make_unique<RoomCopy>("bob");
    ASSERT_TRUE(r.seat("room knockout", 0, ann));
    ASSERT_TRUE(r.seat("room knockout", 1, *bob));
    ASSERT_TRUE(r.host.transport.startRoomMatch(r.host.game));  // the host against ann
    r.host.transport.reportResult(r.host.game, true);           // ann is out: host, bob, ann
    // The match's end can arrive before the SEATs that fill the standings again behind the ROOM: the wait holds until
    // all three have.
    ASSERT_TRUE(drainAllUntil({&r.host, &ann, bob.get()}, [&] {
        return ann.game.room.lastMatch.has_value() && ann.game.room.standings.size() == 3;
    }));
    EXPECT_TRUE(ann.game.room.standings.at(2).eliminated);
    EXPECT_EQ(ann.game.room.phase, RoomPhase::PLAYING);

    bob.reset();
    // A ROOM empties a member's roster and the SEATs behind it fill it again, and a drain can read the ROOM before
    // they arrive: the wait holds until the whole roster of two has.
    ASSERT_TRUE(drainAllUntil({&r.host, &ann}, [&] {
        return ann.game.room.phase == RoomPhase::OVER && ann.game.room.roster.size() == 2 &&
               ann.game.room.standings.size() == 2;
    }));
    EXPECT_EQ(ann.game.room.winner, 0);
    EXPECT_EQ(ann.game.room.roster.size(), 2u);
    EXPECT_FALSE(ann.game.room.lastMatch->next);
}

// ── Removing a player, and ending an Endless room ─────────────────────────────────────────────────

// The host removes a player waiting between matches: they read the removal and go to their notice with the link
// given up, every member is told they have left, their name is told once with the next match's end, and the host
// hangs up on them afterward without reading a second departure.
TEST(LinkTransport, ARemovedPlayerIsToldAndLeavesTheRoomOnce) {
    RoomOf   r{"room remove", 2, 4};
    RoomCopy ann{"ann"};
    RoomCopy bob{"bob"};
    ASSERT_TRUE(r.seat("room remove", 0, ann));
    ASSERT_TRUE(r.seat("room remove", 1, bob));
    ASSERT_TRUE(drainAllUntil({&r.host, &ann, &bob}, [&] { return ann.game.room.roster.size() == 3; }));

    r.host.transport.removeFromRoom(r.host.game, 0);   // the host's own seat
    r.host.transport.removeFromRoom(r.host.game, 9);   // a seat nobody holds
    r.host.transport.removeFromRoom(r.host.game, -1);
    EXPECT_EQ(r.room.seats().size(), 3u) << "neither removes anyone";

    r.host.transport.removeFromRoom(r.host.game, 1);
    EXPECT_EQ(r.room.seats().size(), 2u) << "ann leaves at once";
    EXPECT_EQ(r.host.game.room.roster.size(), 2u);
    ASSERT_TRUE(drainAllUntil({&r.host, &ann, &bob}, [&] {
        return ann.game.flow.gameState == GameState::REMOVED_BY_HOST && bob.game.room.roster.size() == 2;
    }));
    EXPECT_FALSE(ann.transport.accepted()) << "the removed copy hangs up";
    EXPECT_FALSE(ann.game.link.linked);
    EXPECT_EQ(ann.game.room, kirpich::RoomState{});
    EXPECT_EQ(nameOf(bob.game.room.roster[1]), "bob");

    // The host's hang-up comes kRefusedDrains later, and is read as nothing.
    for (int i = 0; i < sys::kRefusedDrains + 10; ++i) {
        settle({&r.host, &ann, &bob});
    }
    EXPECT_EQ(ann.game.flow.gameState, GameState::REMOVED_BY_HOST);
    EXPECT_EQ(ann.game.stats.linkDrops, 0u);
    EXPECT_EQ(r.room.seats().size(), 2u);

    ASSERT_TRUE(r.host.transport.startRoomMatch(r.host.game));
    r.host.transport.reportResult(r.host.game, true);
    ASSERT_TRUE(drainAllUntil({&r.host, &bob}, [&] { return bob.game.room.lastMatch.has_value(); }));
    ASSERT_EQ(bob.game.room.departures.size(), 1u) << "ann's leaving is told once";
    EXPECT_EQ(nameOf(bob.game.room.departures[0]), "ann");
    EXPECT_EQ(r.host.game.room.departures.size(), 1u);
}

// The host removes the player it is playing: the host wins the match as when a player leaves it, and the removed
// copy abandons its round for the notice.
TEST(LinkTransport, RemovingTheHostsOpponentHandsTheHostTheMatch) {
    RoomOf   r{"room remove opponent", 1, 4};
    RoomCopy ann{"ann"};
    ASSERT_TRUE(r.seat("room remove opponent", 0, ann));
    ASSERT_TRUE(r.host.transport.startRoomMatch(r.host.game));
    ASSERT_TRUE(drainAllUntil({&r.host, &ann}, [&] { return ann.game.room.matchStart.has_value(); }));
    r.host.game.flow.gameState = GameState::TWO_PLAYER_GAME;
    ann.game.flow.gameState    = GameState::TWO_PLAYER_GAME;
    ann.game.multiplayer.role  = SerialRole::SLAVE;

    r.host.transport.removeFromRoom(r.host.game, 1);
    EXPECT_FALSE(r.room.match());
    EXPECT_EQ(r.host.game.flow.gameState, GameState::ROOM_RESULT);
    EXPECT_TRUE(r.host.game.roomScreen.won);
    ASSERT_TRUE(drainAllUntil({&r.host, &ann}, [&] { return ann.game.flow.gameState == GameState::REMOVED_BY_HOST; }));
    EXPECT_EQ(ann.game.multiplayer, kirpich::MultiplayerState{});
}

// The host removes one of two joiners playing a relayed match: the other wins it.
TEST(LinkTransport, RemovingARelayedPlayerHandsTheOtherTheMatch) {
    RelayedRoom room{"room remove relayed"};
    RoomOf&     r   = room.r;
    RoomCopy&   ann = room.ann;
    RoomCopy&   bob = room.bob;
    ann.game.flow.gameState   = GameState::TWO_PLAYER_GAME;
    ann.game.multiplayer.role = SerialRole::MASTER;
    bob.game.flow.gameState   = GameState::TWO_PLAYER_GAME;

    r.host.transport.removeFromRoom(r.host.game, 1);  // bob
    ASSERT_TRUE(drainAllUntil({&r.host, &ann, &bob}, [&] {
        return ann.game.flow.gameState == GameState::ROOM_RESULT &&
               bob.game.flow.gameState == GameState::REMOVED_BY_HOST;
    }));
    EXPECT_TRUE(ann.game.roomScreen.won) << "the player left in the match wins it";
    EXPECT_FALSE(r.room.match());
}

// The host ends an Endless room once a match has been won and none is played: every copy reads the room over
// with the standing winner its winner. Before the first match, or during one, nothing happens.
TEST(LinkTransport, EndingAnEndlessRoomReachesEveryMember) {
    using kirpich::RoomPhase;
    RoomOf   r{"room end game", 2, 4};
    RoomCopy ann{"ann"};
    RoomCopy bob{"bob"};
    ASSERT_TRUE(r.seat("room end game", 0, ann));
    ASSERT_TRUE(r.seat("room end game", 1, bob));

    r.host.transport.endRoom(r.host.game);
    EXPECT_EQ(r.room.phase(), RoomPhase::PLAYING) << "nobody stands yet";

    ASSERT_TRUE(r.host.transport.startRoomMatch(r.host.game));
    r.host.transport.endRoom(r.host.game);
    EXPECT_EQ(r.room.phase(), RoomPhase::PLAYING) << "not while a match is played";

    r.host.transport.reportResult(r.host.game, false);  // ann stands: ann, bob, host
    r.host.transport.endRoom(r.host.game);
    EXPECT_EQ(r.room.phase(), RoomPhase::OVER);
    EXPECT_EQ(r.host.game.room.phase, RoomPhase::OVER);
    EXPECT_EQ(r.host.game.room.winner, 0);
    // A ROOM empties a member's roster and the SEATs behind it fill it again: the wait holds until each whole
    // roster of three has arrived.
    ASSERT_TRUE(drainAllUntil({&r.host, &ann, &bob}, [&] {
        return ann.game.room.phase == RoomPhase::OVER && bob.game.room.phase == RoomPhase::OVER &&
               ann.game.room.roster.size() == 3 && bob.game.room.roster.size() == 3;
    }));
    for (const RoomCopy* c : {&ann, &bob}) {
        EXPECT_EQ(c->game.room.winner, 0);
        EXPECT_EQ(nameOf(c->game.room.roster[0]), "ann");
    }
    EXPECT_FALSE(r.host.transport.startRoomMatch(r.host.game)) << "no match until the host plays again";
}

// The host marks the match it plays an Endless room's last: nobody is told - the joiners' rooms read no mark and
// go on playing - and when the match ends every copy reads the room over with the match's winner its winner.
TEST(LinkTransport, AMatchMarkedTheLastEndsTheRoomOnEveryCopy) {
    using kirpich::RoomPhase;
    RoomOf   r{"room last game", 2, 4};
    RoomCopy ann{"ann"};
    RoomCopy bob{"bob"};
    ASSERT_TRUE(r.seat("room last game", 0, ann));
    ASSERT_TRUE(r.seat("room last game", 1, bob));

    r.host.transport.markLastGame(r.host.game, true);
    EXPECT_FALSE(r.room.lastGame()) << "no match is being played";

    ASSERT_TRUE(r.host.transport.startRoomMatch(r.host.game));
    r.host.transport.markLastGame(r.host.game, true);
    EXPECT_TRUE(r.room.lastGame());
    EXPECT_TRUE(r.host.game.room.lastGame);
    settle({&r.host, &ann, &bob});
    for (const RoomCopy* c : {&ann, &bob}) {
        EXPECT_FALSE(c->game.room.lastGame);
        EXPECT_EQ(c->game.room.phase, RoomPhase::PLAYING);
    }

    r.host.transport.reportResult(r.host.game, false);  // ann beats the host: ann, bob, host
    EXPECT_EQ(r.room.phase(), RoomPhase::OVER);
    EXPECT_EQ(r.host.game.room.phase, RoomPhase::OVER);
    EXPECT_EQ(r.host.game.room.winner, 0);
    EXPECT_FALSE(r.host.game.room.lastGame);
    // A ROOM empties a member's roster and the SEATs behind it fill it again: the wait holds until each whole
    // roster of three has arrived.
    ASSERT_TRUE(drainAllUntil({&r.host, &ann, &bob}, [&] {
        return ann.game.room.phase == RoomPhase::OVER && bob.game.room.phase == RoomPhase::OVER &&
               ann.game.room.roster.size() == 3 && bob.game.room.roster.size() == 3;
    }));
    for (const RoomCopy* c : {&ann, &bob}) {
        EXPECT_EQ(c->game.room.winner, 0);
        EXPECT_EQ(nameOf(c->game.room.roster[0]), "ann");
    }
    EXPECT_FALSE(r.host.transport.startRoomMatch(r.host.game)) << "no match until the host plays again";
}

// The host closing its room tells every member first: each copy hangs up as it reads why and shows the notice
// reading GAME ENDED BY HOST, with no dropped link counted - the room forgotten, the host's hang-up read as
// nothing.
TEST(LinkTransport, AClosedRoomTellsEveryMember) {
    RoomOf   r{"room closed", 2, 4};
    RoomCopy ann{"ann"};
    RoomCopy bob{"bob"};
    ASSERT_TRUE(r.seat("room closed", 0, ann));
    ASSERT_TRUE(r.seat("room closed", 1, bob));
    ASSERT_TRUE(drainAllUntil({&r.host, &ann, &bob}, [&] { return bob.game.room.roster.size() == 3; }));

    r.host.transport.stopHosting();
    ASSERT_TRUE(drainAllUntil({&ann, &bob}, [&] {
        return ann.game.flow.gameState == GameState::LINK_DROPPED &&
               bob.game.flow.gameState == GameState::LINK_DROPPED;
    }));
    for (int i = 0; i < 10; ++i) settle({&ann, &bob});
    for (const RoomCopy* c : {&ann, &bob}) {
        EXPECT_TRUE(c->game.link.roomClosedByHost);
        EXPECT_FALSE(c->game.link.linked);
        EXPECT_FALSE(c->transport.accepted());
        EXPECT_EQ(c->game.room, kirpich::RoomState{});
        EXPECT_EQ(c->game.stats.linkDrops, 0u);
    }
}
