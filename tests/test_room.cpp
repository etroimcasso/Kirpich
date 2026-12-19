// A room's seats, its queue and its matches (src/systems/room/room.h).

#include <gtest/gtest.h>

#include <algorithm>
#include <string>
#include <string_view>
#include <vector>

#include "state/player_profile.h"
#include "systems/room/room.h"

using kirpich::LinkedProfile;
using kirpich::systems::afterSeatLeft;
using kirpich::systems::kHostSeat;
using kirpich::MatchEnd;
using kirpich::systems::MatchStart;
using kirpich::systems::Room;
using kirpich::RoomKind;

namespace {

// A player known by a name, so a test can read who stands where.
LinkedProfile named(std::string_view text) {
    kirpich::Username name{};
    name.fill(' ');
    std::copy(text.begin(), text.end(), name.begin());
    return LinkedProfile{.name = kirpich::usernameFrom(name)};
}

// Who holds each seat, front of the queue first.
std::vector<std::string> queue(const Room& room) {
    std::vector<std::string> names;
    for (const kirpich::systems::Seat& seat : room.seats()) {
        names.emplace_back(kirpich::usernameText(*seat.profile.name));
    }
    return names;
}

// A room hosted by HOST with joiners ANN, BOB and CAT on peers 0, 1 and 2.
Room roomOfFour() {
    Room room{named("host"), 4};
    (void)room.admit(0, named("ann"));
    (void)room.admit(1, named("bob"));
    (void)room.admit(2, named("cat"));
    return room;
}

}  // namespace

// The host's own seat is the first, and a room holds 2 to 16 players, 4 unless the host says otherwise.
TEST(Room, TheHostHoldsTheFirstSeat) {
    const Room room{named("host")};
    ASSERT_EQ(room.seats().size(), 1u);
    EXPECT_EQ(room.seats()[0].peer, kHostSeat);
    EXPECT_EQ(queue(room), (std::vector<std::string>{"host"}));
    EXPECT_EQ(room.maxPlayers(), 4);
    EXPECT_EQ(room.kind(), RoomKind::ENDLESS);
    EXPECT_FALSE(room.standing());
    EXPECT_FALSE(room.match());
}

TEST(Room, TheMaximumIsHeldTo2Through16) {
    EXPECT_EQ(kirpich::systems::kRoomPlayersLow, 2);
    EXPECT_EQ(kirpich::systems::kRoomPlayersHigh, 16);
    EXPECT_EQ(kirpich::systems::kRoomPlayersDefault, 4);
    EXPECT_EQ((Room{{}, 1}.maxPlayers()), 2);
    EXPECT_EQ((Room{{}, 99}.maxPlayers()), 16);
    EXPECT_EQ((Room{{}, 9}.maxPlayers()), 9);
}

// Players are seated at the back, in the order they arrive, until the room is full.
TEST(Room, PlayersAreSeatedInArrivalOrderUpToTheMaximum) {
    Room room{named("host"), 3};
    EXPECT_EQ(room.admit(5, named("ann")), 1);
    EXPECT_FALSE(room.full());
    EXPECT_EQ(room.admit(2, named("bob")), 2);
    EXPECT_TRUE(room.full());
    EXPECT_FALSE(room.admit(7, named("cat")));
    EXPECT_EQ(queue(room), (std::vector<std::string>{"host", "ann", "bob"}));
    EXPECT_EQ(room.seatOf(2), 2);
    EXPECT_EQ(room.seatOf(kHostSeat), 0);
    EXPECT_FALSE(room.seatOf(7));
}

TEST(Room, APeerIsSeatedOnce) {
    Room room{named("host")};
    EXPECT_EQ(room.admit(0, named("ann")), 1);
    EXPECT_FALSE(room.admit(0, named("ann")));
    EXPECT_EQ(room.seats().size(), 2u);
}

// A match needs two seated players and none being played.
TEST(Room, AMatchStartsWithTwoPlayers) {
    Room room{named("host")};
    EXPECT_FALSE(room.canStart());
    EXPECT_FALSE(room.startMatch());
    (void)room.admit(0, named("ann"));
    EXPECT_TRUE(room.canStart());
    ASSERT_TRUE(room.startMatch());
    EXPECT_FALSE(room.canStart());
    EXPECT_FALSE(room.startMatch());
}

// The first match is the host against the first joiner, the host the master.
TEST(Room, TheFirstMatchIsTheHostAgainstTheFirstJoiner) {
    Room room = roomOfFour();
    EXPECT_EQ(room.nextChallenger(), 1);
    EXPECT_EQ(room.startMatch(), (MatchStart{.masterSeat = 0, .slaveSeat = 1}));
    EXPECT_EQ(room.match(), (MatchStart{.masterSeat = 0, .slaveSeat = 1}));
    EXPECT_EQ(room.nextChallenger(), 2);
}

// The winner stays first and stands; the loser goes to the back; the next challenger is the first waiting.
TEST(Room, TheWinnerStaysAndTheLoserGoesToTheBack) {
    Room room = roomOfFour();
    (void)room.startMatch();
    EXPECT_EQ(room.matchEnded(1), (MatchEnd{.winner = 0, .loser = 3, .next = 1}));
    EXPECT_EQ(queue(room), (std::vector<std::string>{"ann", "bob", "cat", "host"}));
    EXPECT_EQ(room.standing(), 0);
    EXPECT_FALSE(room.match());
    EXPECT_EQ(room.lastMatch(), (MatchEnd{.winner = 0, .loser = 3, .next = 1}));
}

TEST(Room, AMasterWhoWinsStaysFirst) {
    Room room = roomOfFour();
    (void)room.startMatch();
    EXPECT_EQ(room.matchEnded(0), (MatchEnd{.winner = 0, .loser = 3, .next = 1}));
    EXPECT_EQ(queue(room), (std::vector<std::string>{"host", "bob", "cat", "ann"}));
}

TEST(Room, OnlyAPlayerOfTheMatchCanWinIt) {
    Room room = roomOfFour();
    EXPECT_FALSE(room.matchEnded(0));
    (void)room.startMatch();
    EXPECT_FALSE(room.matchEnded(2));
    EXPECT_TRUE(room.match());
}

// Three matches over four seats: the standing winner meets each challenger in turn.
TEST(Room, ThreeMatchesInARow) {
    Room room = roomOfFour();
    (void)room.startMatch();
    (void)room.matchEnded(0);  // host beats ann
    EXPECT_EQ(queue(room), (std::vector<std::string>{"host", "bob", "cat", "ann"}));
    EXPECT_EQ(room.startMatch(), (MatchStart{.masterSeat = 0, .slaveSeat = 1}));
    (void)room.matchEnded(1);  // bob beats host
    EXPECT_EQ(queue(room), (std::vector<std::string>{"bob", "cat", "ann", "host"}));
    (void)room.startMatch();
    EXPECT_EQ(room.matchEnded(0), (MatchEnd{.winner = 0, .loser = 3, .next = 1}));  // bob beats cat
    EXPECT_EQ(queue(room), (std::vector<std::string>{"bob", "ann", "host", "cat"}));
}

// With two players the loser is the next challenger again.
TEST(Room, TwoPlayersMeetAgain) {
    Room room{named("host")};
    (void)room.admit(0, named("ann"));
    (void)room.startMatch();
    EXPECT_EQ(room.matchEnded(1), (MatchEnd{.winner = 0, .loser = 1, .next = 1}));
}

// A player waiting who leaves between matches gives up their seat; the last match's seats follow.
TEST(Room, APlayerWaitingLeavesBetweenMatches) {
    Room room = roomOfFour();
    (void)room.startMatch();
    (void)room.matchEnded(0);  // host, bob, cat, ann
    const auto departure = room.depart(1);  // bob
    ASSERT_TRUE(departure);
    EXPECT_EQ(departure->seat, 1);
    EXPECT_FALSE(departure->ended);
    EXPECT_EQ(queue(room), (std::vector<std::string>{"host", "cat", "ann"}));
    EXPECT_EQ(room.standing(), 0);
    EXPECT_EQ(room.lastMatch(), (MatchEnd{.winner = 0, .loser = 2, .next = 1}));
}

// The standing winner who leaves leaves nobody standing.
TEST(Room, TheStandingWinnerLeaves) {
    Room room = roomOfFour();
    (void)room.startMatch();
    (void)room.matchEnded(1);  // ann, bob, cat, host
    (void)room.depart(0);      // ann
    EXPECT_FALSE(room.standing());
    EXPECT_EQ(queue(room), (std::vector<std::string>{"bob", "cat", "host"}));
    EXPECT_EQ(room.lastMatch(), (MatchEnd{.winner = -1, .loser = 2, .next = 1}));
}

// A player who leaves a match ends it: the other wins and stands, and nobody moves to the back.
TEST(Room, APlayerWhoLeavesAMatchLosesIt) {
    Room room = roomOfFour();
    (void)room.startMatch();
    (void)room.matchEnded(1);  // ann, bob, cat, host
    (void)room.startMatch();   // ann against bob
    const auto departure = room.depart(0);  // ann
    ASSERT_TRUE(departure);
    EXPECT_EQ(departure->seat, 0);
    EXPECT_EQ(departure->ended, (MatchEnd{.winner = 0, .loser = -1, .next = 1}));
    EXPECT_EQ(queue(room), (std::vector<std::string>{"bob", "cat", "host"}));
    EXPECT_EQ(room.standing(), 0);
    EXPECT_FALSE(room.match());
    EXPECT_TRUE(room.canStart());
}

TEST(Room, TheSlaveWhoLeavesAMatchLosesIt) {
    Room room = roomOfFour();
    (void)room.startMatch();  // host against ann
    const auto departure = room.depart(0);
    ASSERT_TRUE(departure);
    EXPECT_EQ(departure->ended, (MatchEnd{.winner = 0, .loser = -1, .next = 1}));
    EXPECT_EQ(queue(room), (std::vector<std::string>{"host", "bob", "cat"}));
    EXPECT_EQ(room.standing(), 0);
}

// A player waiting who leaves during a match leaves the match alone.
TEST(Room, APlayerWaitingLeavesDuringAMatch) {
    Room room = roomOfFour();
    (void)room.startMatch();
    const auto departure = room.depart(1);  // bob, seat 2
    ASSERT_TRUE(departure);
    EXPECT_EQ(departure->seat, 2);
    EXPECT_FALSE(departure->ended);
    EXPECT_EQ(room.match(), (MatchStart{.masterSeat = 0, .slaveSeat = 1}));
    EXPECT_EQ(room.nextChallenger(), 2);
}

// The host's seat never leaves this way, and a peer with no seat leaves nothing.
TEST(Room, OnlyASeatedJoinerDeparts) {
    Room room = roomOfFour();
    EXPECT_FALSE(room.depart(kHostSeat));
    EXPECT_FALSE(room.depart(9));
    EXPECT_EQ(room.seats().size(), 4u);
    EXPECT_TRUE(room.takeDepartures().empty());
}

// Departures are held in the order they left and handed over once.
TEST(Room, DeparturesAreTakenOnce) {
    Room room = roomOfFour();
    (void)room.depart(2);
    (void)room.depart(0);
    const std::vector<LinkedProfile> gone = room.takeDepartures();
    ASSERT_EQ(gone.size(), 2u);
    EXPECT_EQ(gone[0], named("cat"));
    EXPECT_EQ(gone[1], named("ann"));
    EXPECT_TRUE(room.takeDepartures().empty());
}

// A seat that frees makes room for the next arrival.
TEST(Room, ALeavingPlayerFreesASeat) {
    Room room = roomOfFour();
    EXPECT_TRUE(room.full());
    (void)room.depart(1);
    EXPECT_FALSE(room.full());
    EXPECT_EQ(room.admit(8, named("dan")), 3);
}

// Every member reads a seat leaving the same way the host's room does.
TEST(Room, AfterASeatLeavesTheLastMatchsSeatsFollow) {
    const MatchEnd end{.winner = 0, .loser = 3, .next = 1};
    EXPECT_EQ(afterSeatLeft(end, 2, 3), (MatchEnd{.winner = 0, .loser = 2, .next = 1}));
    EXPECT_EQ(afterSeatLeft(end, 3, 3), (MatchEnd{.winner = 0, .loser = -1, .next = 1}));
    EXPECT_EQ(afterSeatLeft(end, 0, 3), (MatchEnd{.winner = -1, .loser = 2, .next = 1}));
    EXPECT_EQ(afterSeatLeft(MatchEnd{.winner = 0, .loser = 1, .next = 1}, 1, 1),
              (MatchEnd{.winner = 0, .loser = -1, .next = std::nullopt}));
}

// The host's screens read the room it holds: its own seat, the queue, the standing winner, the last match.
TEST(Room, TheHostsScreensReadTheRoom) {
    Room room = roomOfFour();
    (void)room.startMatch();
    (void)room.matchEnded(1);  // ann, bob, cat, host
    const kirpich::RoomState state = kirpich::systems::roomStateOf(room);
    EXPECT_TRUE(state.inRoom);
    EXPECT_TRUE(state.hosting);
    EXPECT_EQ(state.ownSeat, 3);
    EXPECT_EQ(state.maxPlayers, 4);
    EXPECT_EQ(state.kind, RoomKind::ENDLESS);
    EXPECT_EQ(state.standing, 0);
    ASSERT_EQ(state.roster.size(), 4u);
    EXPECT_EQ(state.roster[0].name, named("ann").name);
    EXPECT_EQ(state.roster[3].name, named("host").name);
    EXPECT_EQ(state.lastMatch, (MatchEnd{.winner = 0, .loser = 3, .next = 1}));
    EXPECT_FALSE(state.matchStart);
    EXPECT_TRUE(state.departures.empty());
    EXPECT_TRUE(state.canStart) << "no match is being played and four are seated";
    (void)room.startMatch();
    EXPECT_FALSE(kirpich::systems::roomStateOf(room).canStart) << "while a match is played";
}

// Each match ends in its two players' records as their own copies count it: the winner's as won and the
// loser's as lost, and one left by the other player as abandoned, neither won nor lost.
TEST(Room, AMatchCountsInItsPlayersRecords) {
    Room room = roomOfFour();
    (void)room.startMatch();
    (void)room.matchEnded(1);  // ann beats the host: ann, bob, cat, host
    const auto figures = [&room](std::size_t seat) { return room.seats()[seat].profile.figures; };
    EXPECT_EQ(figures(0).matches, 1u);
    EXPECT_EQ(figures(0).matchesWon, 1u);
    EXPECT_EQ(figures(0).matchesLost, 0u);
    EXPECT_EQ(figures(3).matches, 1u);
    EXPECT_EQ(figures(3).matchesLost, 1u);
    EXPECT_EQ(figures(3).matchesWon, 0u);
    EXPECT_EQ(figures(1).matches, 0u) << "a player waiting played nothing";

    (void)room.startMatch();  // ann against bob
    (void)room.depart(1);     // bob leaves mid-match
    EXPECT_EQ(figures(0).matches, 2u);
    EXPECT_EQ(figures(0).matchesWon, 1u) << "an abandoned match is no win";
    EXPECT_EQ(figures(0).matchesLost, 0u);
    EXPECT_EQ(kirpich::systems::roomStateOf(room).roster[0].figures.matches, 2u) << "the screens read it";
}

// matchPlaying says a match is being played, on the host's own copy.
TEST(Room, TheHostsScreensKnowWhileAMatchIsPlayed) {
    Room room = roomOfFour();
    EXPECT_FALSE(kirpich::systems::roomStateOf(room).matchPlaying);
    (void)room.startMatch();
    EXPECT_TRUE(kirpich::systems::roomStateOf(room).matchPlaying);
    (void)room.matchEnded(0);
    EXPECT_FALSE(kirpich::systems::roomStateOf(room).matchPlaying);
}
