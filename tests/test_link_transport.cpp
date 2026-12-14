// The link transport over the engine's real link, on its in-process pair: the handshake's two bytes
// crossing, the bulk transfer's two messages and the round's rules crossing whole, a reset's
// announcement read as the peer leaving, and a peer that goes away read as gone.
//
// The link moves bytes on a thread of its own, so each wait is bounded by a deadline, the way the
// engine's own link checks wait.

#include <gtest/gtest.h>

#include <chrono>
#include <functional>
#include <memory>
#include <thread>

#include <kirpich/game_state.h>
#include <kirpich/piece.h>
#include <kirpich/serial_role.h>
#include <kirpich/serial_state.h>

#include "state/link_state.h"
#include "systems/game_context.h"
#include "systems/link_transport.h"
#include "systems/serial_link.h"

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

// The round's heart rule and a reset's announcement each cross as one message: the slave takes the
// master's rule, and the announcement reaches the other side as the peer leaving.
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

    from.flow.twoPlayerHeart = 1;
    from.link.sendRules      = true;
    master.send(from);
    EXPECT_FALSE(from.link.sendRules);
    ASSERT_TRUE(drainUntil(slave, to, [&to] { return to.flow.twoPlayerHeart == 1; }));

    master.announceLeaving();
    ASSERT_TRUE(drainUntil(slave, to, [&to] { return to.flow.gameState == GameState::LINK_DROPPED; }));
    EXPECT_EQ(to.stats.linkDrops, 1u);
    EXPECT_TRUE(to.link.linked) << "the link itself stays open through a reset";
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
