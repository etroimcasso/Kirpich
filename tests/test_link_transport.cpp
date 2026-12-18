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
#include <kirpich/serial_role.h>
#include <kirpich/serial_state.h>

#include "state/link_state.h"
#include "systems/game_context.h"
#include "systems/link_transport.h"
#include "systems/opponent_field.h"
#include "systems/serial_link.h"
#include "systems/text_field.h"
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
    EXPECT_EQ(pairingRefusal(hello("WRONG", 9), true, "secret", false), sys::kRefusedVersion);
    EXPECT_EQ(pairingRefusal(hello("secret", 9), true, "secret", true), sys::kRefusedVersion);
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
    EXPECT_EQ(sys::kLinkWireVersion, 8);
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
