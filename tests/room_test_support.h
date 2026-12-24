#pragma once

// Rooms over the engine's real link, for the tests that run a host and its joiners as copies in one process.
//
// A room's host opens one in-process pair per joiner as the dialed end, the way a listening port takes one peer
// per copy that dials it, and serves a Room over them. The link moves bytes on a thread of its own, so each wait
// is bounded by a deadline, the way the engine's own link checks wait.

#include <gtest/gtest.h>

#include <chrono>
#include <cstddef>
#include <functional>
#include <initializer_list>
#include <string>
#include <string_view>
#include <thread>

#include <kirpich/game_state.h>
#include <kirpich/serial_role.h>

#include "state/player_profile.h"
#include "state/room_state.h"
#include "systems/game_context.h"
#include "systems/link_transport.h"
#include "systems/room/room.h"
#include "two_player_test_support.h"  // standInProfile

namespace room_test {

using kirpich::GameState;
using kirpich::LinkedProfile;
using kirpich::RoomKind;
using kirpich::systems::GameContext;
using kirpich::systems::LinkTransport;
using kirpich::systems::Room;

inline constexpr auto kRoomDeadline = std::chrono::seconds(5);

// A copy on its title screen, offering the SLAVE code as the title does.
inline GameContext atTitle() {
    GameContext game;
    game.flow.gameState = GameState::TITLE_SCREEN;
    game.link.staged    = static_cast<std::uint8_t>(kirpich::SerialRole::SLAVE);
    return game;
}

// Every copy of a room: its transport and its game.
struct RoomCopy {
    LinkedProfile profile;
    LinkTransport transport;
    GameContext   game;

    explicit RoomCopy(std::string_view name)
        : profile(two_player_test::standInProfile(name, 100)),
          transport({}, [this] { return profile; }),
          game(atTitle()) {}
};

// Drain and send every copy in turn until `done` holds or the deadline passes.
inline bool drainAllUntil(std::initializer_list<RoomCopy*> copies, const std::function<bool()>& done) {
    const auto end = std::chrono::steady_clock::now() + kRoomDeadline;
    while (std::chrono::steady_clock::now() < end) {
        for (RoomCopy* copy : copies) {
            copy->transport.drain(copy->game);
            copy->transport.send(copy->game);
        }
        if (done()) return true;
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    return false;
}

// Drain every copy a while with nothing expected, so what is not going to happen has had the time to.
inline void settle(std::initializer_list<RoomCopy*> copies) {
    for (int i = 0; i < 30; ++i) {
        for (RoomCopy* copy : copies) {
            copy->transport.drain(copy->game);
            copy->transport.send(copy->game);
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
}

inline std::string nameOf(const LinkedProfile& profile) {
    return profile.name ? std::string{kirpich::usernameText(*profile.name)} : std::string{};
}

// A host on its lobby serving `room`, with a pair open for each joiner name.
struct RoomOf {
    RoomCopy host{"host"};
    Room     room;

    RoomOf(std::string_view tag, int pairs, int maxPlayers, RoomKind kind = RoomKind::ENDLESS,
           int games = kirpich::systems::kGamesDefault)
        : room(two_player_test::standInProfile("host", 100), maxPlayers, kind, games) {
        host.game.flow.gameState = GameState::ROOM_LOBBY;
        for (int i = 0; i < pairs; ++i) {
            EXPECT_EQ(host.transport.openInProcess(pairName(tag, i), false, false), retropp::net::Status::Ok);
        }
        host.transport.serveRoom(room);
        host.transport.holdOpen(true);
    }

    static std::string pairName(std::string_view tag, int i) {
        return std::string{tag} + " " + std::to_string(i);
    }

    // `joiner` dials pair `i`, the host's player accepts it, its player confirms, and it is seated.
    bool seat(std::string_view tag, int i, RoomCopy& joiner) {
        if (joiner.transport.openInProcess(pairName(tag, i), true, false) != retropp::net::Status::Ok) return false;
        if (!drainAllUntil({&host, &joiner}, [&] { return host.game.connect.joinerKnocking; })) return false;
        host.transport.approve(host.game);
        if (!drainAllUntil({&host, &joiner}, [&] { return joiner.transport.accepted(); })) return false;
        joiner.transport.confirm();
        const std::size_t before = room.seats().size();
        return drainAllUntil({&host, &joiner}, [&] {
            return room.seats().size() == before + 1 && joiner.game.room.inRoom &&
                   joiner.game.room.roster.size() == before + 1;
        });
    }
};

// A room whose second match is between two joiners: the host loses the first to ann. `pairs` past the two leave
// pairs open for joiners seated later.
struct RelayedRoom {
    RoomOf   r;
    RoomCopy ann{"ann"};
    RoomCopy bob{"bob"};

    explicit RelayedRoom(std::string_view tag, int pairs = 2) : r(tag, pairs, 4) {
        EXPECT_TRUE(r.seat(tag, 0, ann));
        EXPECT_TRUE(r.seat(tag, 1, bob));
        EXPECT_TRUE(r.host.transport.startRoomMatch(r.host.game));
        r.host.transport.reportResult(r.host.game, false);  // ann, bob, host
        EXPECT_TRUE(r.host.transport.startRoomMatch(r.host.game));
        // Ann still holds her start of the first match, against the host - nothing here plays the room's screens,
        // which take a start up - and it names an opponent too, so hers is waited on by what only this match's
        // has: she clocks it. Bob's first start named nobody, so an opponent is his.
        EXPECT_TRUE(drainAllUntil({&r.host, &ann, &bob}, [&] {
            return ann.game.room.matchStart && ann.game.room.matchStart->clocks &&
                   bob.game.room.matchStart && bob.game.room.matchStart->opponentSeat;
        }));
        ann.game.flow.gameState = GameState::ROOM_LOBBY;
        bob.game.flow.gameState = GameState::ROOM_LOBBY;
    }
};

}  // namespace room_test
