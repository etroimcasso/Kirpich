// A room's seats, its queue and its matches (src/systems/room/room.h).

#include <gtest/gtest.h>

#include <algorithm>
#include <array>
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
using kirpich::RoomPhase;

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
Room roomOfFour(RoomKind kind = RoomKind::ENDLESS, int games = kirpich::systems::kGamesDefault) {
    Room room{named("host"), 4, kind, games};
    (void)room.admit(0, named("ann"));
    (void)room.admit(1, named("bob"));
    (void)room.admit(2, named("cat"));
    return room;
}

// A room hosted by HOST with joiners ANN and BOB on peers 0 and 1.
Room roomOfThree(RoomKind kind, int games = kirpich::systems::kGamesDefault) {
    Room room{named("host"), 4, kind, games};
    (void)room.admit(0, named("ann"));
    (void)room.admit(1, named("bob"));
    return room;
}

// Each seat's series wins and losses, front of the queue first, as "wins-losses".
std::vector<std::string> scores(const Room& room) {
    std::vector<std::string> text;
    for (const kirpich::systems::Seat& seat : room.seats()) {
        text.push_back(std::to_string(seat.standing.seriesWins) + "-" + std::to_string(seat.standing.seriesLosses));
    }
    return text;
}

// Who is out of a Knockout's play, front of the queue first.
std::vector<bool> outOfPlay(const Room& room) {
    std::vector<bool> out;
    for (const kirpich::systems::Seat& seat : room.seats()) {
        out.push_back(seat.standing.eliminated);
    }
    return out;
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

// The modes' bytes are the wire's; the Mode row steps Series, Knockout, Endless, opening at Series.
TEST(Room, TheModesAndTheirOrder) {
    EXPECT_EQ(static_cast<int>(RoomKind::ENDLESS), 1);
    EXPECT_EQ(static_cast<int>(RoomKind::KNOCKOUT), 2);
    EXPECT_EQ(static_cast<int>(RoomKind::SERIES), 3);
    EXPECT_EQ(kirpich::kRoomModeOrder,
              (std::array<RoomKind, 3>{RoomKind::SERIES, RoomKind::KNOCKOUT, RoomKind::ENDLESS}));
}

// A Series plays 2 to 99 games, 2 unless the host says otherwise.
TEST(Room, TheGamesAreHeldTo2Through99) {
    EXPECT_EQ(kirpich::systems::kGamesLow, 2);
    EXPECT_EQ(kirpich::systems::kGamesHigh, 99);
    EXPECT_EQ(kirpich::systems::kGamesDefault, 2);
    EXPECT_EQ((Room{{}, 4, RoomKind::SERIES}.games()), 2);
    EXPECT_EQ((Room{{}, 4, RoomKind::SERIES, 1}.games()), 2);
    EXPECT_EQ((Room{{}, 4, RoomKind::SERIES, 200}.games()), 99);
    EXPECT_EQ((Room{{}, 4, RoomKind::SERIES, 7}.games()), 7);
    const Room room{named("host"), 4, RoomKind::SERIES, 5};
    EXPECT_EQ(room.kind(), RoomKind::SERIES);
    EXPECT_EQ(room.phase(), RoomPhase::PLAYING);
    EXPECT_EQ(room.gamesPlayed(), 0);
    EXPECT_FALSE(room.winner());
}

// Each game of a Series counts in its players' series score; once the games are played, the player alone at
// the most series wins wins the room - by the wins in that room, never by the better lifetime record.
TEST(Room, ASeriesIsWonByTheMostWinsInTheRoom) {
    Room room{named("host"), 4, RoomKind::SERIES, 3};
    (void)room.admit(0, named("ann"));
    LinkedProfile cat = named("cat");
    cat.figures.matchesWon = 50;  // the best lifetime record in the room
    (void)room.admit(2, cat);
    (void)room.admit(1, named("bob"));  // host, ann, cat, bob

    (void)room.startMatch();
    (void)room.matchEnded(1);  // ann beats the host: ann, cat, bob, host
    EXPECT_EQ(scores(room), (std::vector<std::string>{"1-0", "0-0", "0-0", "0-1"}));
    EXPECT_EQ(room.gamesPlayed(), 1);
    (void)room.startMatch();
    (void)room.matchEnded(1);  // cat beats ann: cat, bob, host, ann
    EXPECT_EQ(scores(room), (std::vector<std::string>{"1-0", "0-0", "0-1", "1-1"}));
    EXPECT_EQ(room.phase(), RoomPhase::PLAYING);
    (void)room.startMatch();
    const auto end = room.matchEnded(1);  // bob beats cat: bob, host, ann, cat, then the tied to the front
    EXPECT_EQ(room.gamesPlayed(), 3);
    EXPECT_EQ(room.phase(), RoomPhase::TIE_BREAK) << "bob, ann and cat have one win each";
    EXPECT_EQ(queue(room), (std::vector<std::string>{"bob", "ann", "cat", "host"}));
    EXPECT_EQ(scores(room), (std::vector<std::string>{"1-0", "1-1", "1-1", "0-1"}));

    Room clear{named("host"), 4, RoomKind::SERIES, 3};
    (void)clear.admit(0, named("ann"));
    (void)clear.admit(2, cat);  // host, ann, cat
    (void)clear.startMatch();
    (void)clear.matchEnded(1);  // ann beats the host: ann, cat, host
    (void)clear.startMatch();
    (void)clear.matchEnded(0);  // ann beats cat: ann, host, cat
    EXPECT_EQ(clear.phase(), RoomPhase::PLAYING);
    (void)clear.startMatch();
    const auto last = clear.matchEnded(1);  // the host beats ann: host, cat, ann
    EXPECT_EQ(scores(clear), (std::vector<std::string>{"1-1", "0-1", "2-1"}));
    EXPECT_EQ(clear.phase(), RoomPhase::OVER);
    EXPECT_EQ(clear.winner(), 2) << "ann, with two wins in the room, over cat's fifty in a lifetime";
    EXPECT_EQ(clear.seats()[1].profile.figures.matchesWon, 50u);
    ASSERT_TRUE(last);
    EXPECT_FALSE(last->next) << "nobody is the next challenger once the room is over";
    EXPECT_FALSE(clear.canStart());
    EXPECT_FALSE(clear.startMatch());
    ASSERT_TRUE(end);
    EXPECT_FALSE(end->next) << "nor at the tie-breaker";
}

// A Series tied for the most wins goes to the tie-breaker: the tied players move to the front in queue order,
// the tie-breaker is not one of the games, and its winner wins the room.
TEST(Room, ATiedSeriesGoesToTheTieBreaker) {
    Room room = roomOfThree(RoomKind::SERIES, 2);
    (void)room.startMatch();
    (void)room.matchEnded(0);  // the host beats ann: host, bob, ann
    (void)room.startMatch();
    const auto end = room.matchEnded(1);  // bob beats the host: bob, ann, host
    EXPECT_EQ(room.phase(), RoomPhase::TIE_BREAK);
    EXPECT_EQ(queue(room), (std::vector<std::string>{"bob", "host", "ann"})) << "the tied two at the front";
    EXPECT_EQ(room.tiedSeats(), (std::vector<int>{0, 1}));
    EXPECT_EQ(end, (MatchEnd{.winner = 0, .loser = 1, .next = std::nullopt})) << "the end follows its players";
    EXPECT_EQ(room.lastMatch(), end);
    EXPECT_EQ(room.standing(), 0);
    EXPECT_FALSE(room.winner());

    EXPECT_TRUE(room.canStart());
    EXPECT_EQ(room.startMatch(), (MatchStart{.masterSeat = 0, .slaveSeat = 1}));
    (void)room.matchEnded(1);  // the host wins the tie-breaker: host, ann, bob
    EXPECT_EQ(room.gamesPlayed(), 2) << "a tie-breaker is not one of the games";
    EXPECT_EQ(scores(room), (std::vector<std::string>{"2-1", "0-1", "1-1"}));
    EXPECT_EQ(room.phase(), RoomPhase::OVER);
    EXPECT_EQ(room.winner(), 0);
    EXPECT_TRUE(room.tiedSeats().empty());
}

// With three tied, the first two play, and the winner meets the next tied player until one is left.
TEST(Room, AThreeWayTieTakesTwoTieBreakers) {
    Room room = roomOfThree(RoomKind::SERIES, 3);
    (void)room.startMatch();
    (void)room.matchEnded(0);  // the host beats ann: host, bob, ann
    (void)room.startMatch();
    (void)room.matchEnded(1);  // bob beats the host: bob, ann, host
    (void)room.startMatch();
    (void)room.matchEnded(1);  // ann beats bob: ann, host, bob
    EXPECT_EQ(room.phase(), RoomPhase::TIE_BREAK);
    EXPECT_EQ(queue(room), (std::vector<std::string>{"ann", "host", "bob"}));
    EXPECT_EQ(room.tiedSeats(), (std::vector<int>{0, 1, 2}));

    (void)room.startMatch();
    (void)room.matchEnded(1);  // the host beats ann, who is out of the tie: host, bob, ann
    EXPECT_EQ(room.phase(), RoomPhase::TIE_BREAK);
    EXPECT_EQ(queue(room), (std::vector<std::string>{"host", "bob", "ann"}));
    EXPECT_EQ(room.tiedSeats(), (std::vector<int>{0, 1}));

    (void)room.startMatch();
    (void)room.matchEnded(1);  // bob beats the host
    EXPECT_EQ(room.phase(), RoomPhase::OVER);
    EXPECT_EQ(queue(room)[*room.winner()], "bob");
    EXPECT_EQ(room.gamesPlayed(), 3);
}

// A tied player who leaves is out of the tie; the last one left in it wins.
TEST(Room, ATiedPlayerWhoLeavesLeavesTheTie) {
    Room room = roomOfThree(RoomKind::SERIES, 2);
    (void)room.startMatch();
    (void)room.matchEnded(0);  // the host beats ann: host, bob, ann
    (void)room.startMatch();
    (void)room.matchEnded(1);  // bob beats the host: tied bob and host at the front, ann
    ASSERT_EQ(room.phase(), RoomPhase::TIE_BREAK);
    (void)room.depart(1);  // bob
    EXPECT_EQ(room.phase(), RoomPhase::OVER);
    EXPECT_EQ(queue(room)[*room.winner()], "host");
}

// A Series match a player leaves is a game played and the other player's series win.
TEST(Room, ASeriesMatchLeftMidWayIsTheOtherPlayersWin) {
    Room room = roomOfThree(RoomKind::SERIES, 3);
    (void)room.startMatch();  // the host against ann
    const auto departure = room.depart(0);
    ASSERT_TRUE(departure);
    EXPECT_TRUE(departure->ended);
    EXPECT_EQ(room.gamesPlayed(), 1);
    EXPECT_EQ(scores(room), (std::vector<std::string>{"1-0", "0-0"}));
    EXPECT_EQ(room.phase(), RoomPhase::PLAYING);
}

// The last game left mid-way still ends the series.
TEST(Room, ASeriesEndsOnAGameLeftMidWay) {
    Room room = roomOfThree(RoomKind::SERIES, 2);
    (void)room.startMatch();
    (void)room.matchEnded(0);  // the host beats ann: host, bob, ann
    (void)room.startMatch();   // the host against bob
    const auto departure = room.depart(1);
    ASSERT_TRUE(departure && departure->ended);
    EXPECT_EQ(room.phase(), RoomPhase::OVER);
    EXPECT_EQ(room.winner(), 0);
    EXPECT_FALSE(departure->ended->next);
}

// A Knockout's loser is out of play: still seated, never paired again, until one player is left standing.
TEST(Room, AKnockoutRunsToTheLastOneStanding) {
    Room room = roomOfFour(RoomKind::KNOCKOUT);
    (void)room.startMatch();
    (void)room.matchEnded(1);  // ann beats the host: ann, bob, cat, host
    EXPECT_EQ(outOfPlay(room), (std::vector<bool>{false, false, false, true}));
    EXPECT_EQ(room.nextChallenger(), 1);
    (void)room.startMatch();
    (void)room.matchEnded(1);  // bob beats ann: bob, cat, host, ann
    EXPECT_EQ(queue(room), (std::vector<std::string>{"bob", "cat", "host", "ann"}));
    EXPECT_EQ(outOfPlay(room), (std::vector<bool>{false, false, true, true}));
    EXPECT_EQ(room.phase(), RoomPhase::PLAYING);
    EXPECT_TRUE(room.canStart());
    (void)room.startMatch();
    EXPECT_FALSE(room.nextChallenger()) << "nobody waiting is still in play";
    const auto end = room.matchEnded(0);  // bob beats cat: bob, host, ann, cat
    EXPECT_EQ(room.phase(), RoomPhase::OVER);
    EXPECT_EQ(room.winner(), 0);
    EXPECT_EQ(room.seats().size(), 4u) << "the eliminated stay seated";
    EXPECT_EQ(room.gamesPlayed(), 3);
    EXPECT_FALSE(room.canStart());
    ASSERT_TRUE(end);
    EXPECT_FALSE(end->next);
    EXPECT_EQ(scores(room), (std::vector<std::string>{"0-0", "0-0", "0-0", "0-0"})) << "no series score";
}

// The field is set when a Knockout's first match starts: a player who arrives after waits out of play.
TEST(Room, AKnockoutsLateArrivalWaitsOutOfPlay) {
    Room room{named("host"), 4, RoomKind::KNOCKOUT};
    (void)room.admit(0, named("ann"));
    (void)room.admit(1, named("bob"));
    EXPECT_EQ(outOfPlay(room), (std::vector<bool>{false, false, false})) << "before the first match";
    (void)room.startMatch();
    (void)room.admit(2, named("cat"));
    EXPECT_EQ(outOfPlay(room), (std::vector<bool>{false, false, false, true})) << "during it";
    (void)room.matchEnded(0);  // the host beats ann: host, bob, cat, ann
    EXPECT_EQ(queue(room), (std::vector<std::string>{"host", "bob", "cat", "ann"}));
    EXPECT_EQ(room.nextChallenger(), 1);
    (void)room.startMatch();
    (void)room.matchEnded(0);  // the host beats bob
    EXPECT_EQ(room.phase(), RoomPhase::OVER) << "cat arrived too late to play";
}

// A Knockout ends once a match has been played and the rest are gone, but not before any match.
TEST(Room, AKnockoutEndsWhenTheOthersLeave) {
    Room early{named("host"), 4, RoomKind::KNOCKOUT};
    (void)early.admit(0, named("ann"));
    (void)early.depart(0);
    EXPECT_EQ(early.phase(), RoomPhase::PLAYING) << "nobody has played";

    Room room = roomOfThree(RoomKind::KNOCKOUT);
    (void)room.startMatch();
    (void)room.matchEnded(0);  // the host beats ann: host, bob, ann
    (void)room.depart(1);      // bob leaves while waiting
    EXPECT_EQ(room.phase(), RoomPhase::OVER);
    EXPECT_EQ(room.winner(), 0);
    EXPECT_FALSE(room.lastMatch()->next);
}

// A Knockout match a player leaves is a match played; the other player stays in play.
TEST(Room, AKnockoutMatchLeftMidWayEndsItForTheOther) {
    Room room = roomOfThree(RoomKind::KNOCKOUT);
    (void)room.startMatch();
    (void)room.depart(0);  // ann leaves her first match: host, bob
    EXPECT_EQ(room.gamesPlayed(), 1);
    EXPECT_EQ(outOfPlay(room), (std::vector<bool>{false, false}));
    EXPECT_EQ(room.phase(), RoomPhase::PLAYING);
    EXPECT_TRUE(room.canStart());
}

// Play again: every seat back in arrival order, the scores cleared and nobody out, the room playing; the
// departures not yet told are kept.
TEST(Room, PlayAgainPutsTheQueueBackInArrivalOrder) {
    Room room = roomOfFour(RoomKind::KNOCKOUT);
    (void)room.startMatch();
    (void)room.matchEnded(1);  // ann beats the host
    (void)room.startMatch();
    (void)room.matchEnded(1);  // bob beats ann
    (void)room.startMatch();
    (void)room.matchEnded(0);  // bob beats cat: over
    EXPECT_FALSE(room.admit(7, named("dan"))) << "the room is full";
    (void)room.depart(0);               // ann leaves
    ASSERT_EQ(room.phase(), RoomPhase::OVER);
    (void)room.admit(3, named("eve"));  // after the field was set

    room.restart();
    EXPECT_EQ(queue(room), (std::vector<std::string>{"host", "bob", "cat", "eve"}));
    EXPECT_EQ(outOfPlay(room), (std::vector<bool>{false, false, false, false}));
    EXPECT_EQ(room.phase(), RoomPhase::PLAYING);
    EXPECT_EQ(room.gamesPlayed(), 0);
    EXPECT_FALSE(room.winner());
    EXPECT_FALSE(room.standing());
    EXPECT_FALSE(room.lastMatch());
    EXPECT_FALSE(room.match());
    EXPECT_TRUE(room.canStart());
    EXPECT_EQ(room.takeDepartures().size(), 1u) << "ann's leaving is still to be told";

    Room series = roomOfThree(RoomKind::SERIES, 2);
    (void)series.startMatch();
    (void)series.matchEnded(1);
    (void)series.startMatch();
    (void)series.matchEnded(0);
    ASSERT_EQ(series.phase(), RoomPhase::OVER);
    series.restart();
    EXPECT_EQ(queue(series), (std::vector<std::string>{"host", "ann", "bob"}));
    EXPECT_EQ(scores(series), (std::vector<std::string>{"0-0", "0-0", "0-0"}));
    EXPECT_EQ(series.seats()[1].profile.figures.matchesWon, 2u) << "the lifetime record is not the series'";
}

// An Endless room never ends and keeps no score.
TEST(Room, AnEndlessRoomKeepsNoScore) {
    Room room = roomOfFour();
    for (int match = 0; match < 6; ++match) {
        ASSERT_TRUE(room.startMatch());
        ASSERT_TRUE(room.matchEnded(match % 2));
    }
    EXPECT_EQ(room.phase(), RoomPhase::PLAYING);
    EXPECT_EQ(room.gamesPlayed(), 0);
    EXPECT_EQ(scores(room), (std::vector<std::string>{"0-0", "0-0", "0-0", "0-0"}));
    EXPECT_EQ(outOfPlay(room), (std::vector<bool>{false, false, false, false}));
    EXPECT_TRUE(room.canStart());
    EXPECT_TRUE(room.lastMatch()->next);
}

// The host ends an Endless room where it stands: the standing winner wins it, the last match is kept, and no
// match starts until the host plays again.
TEST(Room, EndingTheRoomMakesTheStandingWinnerItsWinner) {
    Room room = roomOfFour();
    EXPECT_FALSE(room.end()) << "nobody stands before the first match";
    EXPECT_EQ(room.phase(), RoomPhase::PLAYING);

    ASSERT_TRUE(room.startMatch());
    ASSERT_TRUE(room.matchEnded(0));  // the host stands
    ASSERT_TRUE(room.startMatch());
    EXPECT_FALSE(room.end()) << "not while a match is played, with a standing winner seated";
    EXPECT_EQ(room.phase(), RoomPhase::PLAYING);
    ASSERT_TRUE(room.matchEnded(1));  // bob beats the host
    const MatchEnd last = *room.lastMatch();

    EXPECT_TRUE(room.end());
    EXPECT_EQ(room.phase(), RoomPhase::OVER);
    EXPECT_EQ(room.winner(), 0);
    EXPECT_EQ(queue(room)[0], "bob");
    EXPECT_EQ(room.lastMatch(), last) << "the last match is kept";
    EXPECT_FALSE(room.canStart());
    EXPECT_FALSE(room.end()) << "a room that is over ends once";

    room.restart();
    EXPECT_EQ(room.phase(), RoomPhase::PLAYING);
    EXPECT_FALSE(room.winner());
    EXPECT_TRUE(room.canStart());
}

// The host marks the match being played an Endless room's last: only during a match, only in Endless, and only as
// a change. Its end ends the room with its winner, who is first, and names no next challenger.
TEST(Room, AMatchMarkedTheLastEndsTheRoomWithItsWinner) {
    Room room = roomOfFour();
    EXPECT_FALSE(room.markLast(true)) << "no match is being played";
    EXPECT_FALSE(room.lastGame());

    ASSERT_TRUE(room.startMatch());
    EXPECT_TRUE(room.markLast(true));
    EXPECT_TRUE(room.lastGame());
    EXPECT_TRUE(kirpich::systems::roomStateOf(room).lastGame) << "the host's screens read it";
    EXPECT_FALSE(room.markLast(true)) << "already marked";

    ASSERT_TRUE(room.matchEnded(1));  // ann beats the host
    EXPECT_EQ(room.phase(), RoomPhase::OVER);
    EXPECT_EQ(room.winner(), 0);
    EXPECT_EQ(queue(room)[0], "ann");
    ASSERT_TRUE(room.lastMatch());
    EXPECT_FALSE(room.lastMatch()->next) << "no next challenger once the room is over";
    EXPECT_FALSE(room.lastGame()) << "the mark is spent";
    EXPECT_FALSE(room.canStart());

    for (const RoomKind kind : {RoomKind::SERIES, RoomKind::KNOCKOUT}) {
        Room other = roomOfFour(kind, 5);
        ASSERT_TRUE(other.startMatch());
        EXPECT_FALSE(other.markLast(true)) << static_cast<int>(kind);
        EXPECT_FALSE(other.lastGame()) << static_cast<int>(kind);
    }
}

// Taken back before the match ends, the mark ends nothing; play again clears it.
TEST(Room, TheMarkCanBeTakenBack) {
    Room room = roomOfFour();
    ASSERT_TRUE(room.startMatch());
    ASSERT_TRUE(room.markLast(true));
    EXPECT_TRUE(room.markLast(false));
    EXPECT_FALSE(room.lastGame());
    ASSERT_TRUE(room.matchEnded(0));
    EXPECT_EQ(room.phase(), RoomPhase::PLAYING);
    EXPECT_TRUE(room.lastMatch()->next);

    ASSERT_TRUE(room.startMatch());
    ASSERT_TRUE(room.markLast(true));
    room.restart();
    EXPECT_FALSE(room.lastGame());
    EXPECT_EQ(room.phase(), RoomPhase::PLAYING);
}

// A player leaving the marked match ends it, and the room, with the other player the room's winner. A player
// leaving who is not in it leaves the mark as it was.
TEST(Room, LeavingTheMarkedMatchEndsTheRoom) {
    Room room = roomOfFour();
    ASSERT_TRUE(room.startMatch());  // host against ann
    ASSERT_TRUE(room.markLast(true));
    ASSERT_TRUE(room.depart(2));     // cat, waiting
    EXPECT_TRUE(room.lastGame());
    EXPECT_EQ(room.phase(), RoomPhase::PLAYING);

    ASSERT_TRUE(room.depart(0));  // ann, playing
    EXPECT_EQ(room.phase(), RoomPhase::OVER);
    EXPECT_EQ(room.winner(), 0);
    EXPECT_EQ(queue(room)[0], "host");
    EXPECT_FALSE(room.lastGame());
}

// The standing winner gone, there is nobody to win the room, and it does not end.
TEST(Room, EndingTheRoomNeedsTheStandingWinnerSeated) {
    Room room = roomOfFour();
    ASSERT_TRUE(room.startMatch());
    ASSERT_TRUE(room.matchEnded(1));  // ann stands
    ASSERT_TRUE(room.depart(0));       // and leaves
    EXPECT_FALSE(room.standing());
    EXPECT_FALSE(room.end());
    EXPECT_EQ(room.phase(), RoomPhase::PLAYING);
}

// The host's screens read each seat's standing, the games, the phase and the room's winner.
TEST(Room, TheHostsScreensReadTheModesState) {
    Room room = roomOfThree(RoomKind::SERIES, 2);
    (void)room.startMatch();
    (void)room.matchEnded(1);  // ann beats the host: ann, bob, host
    kirpich::RoomState state = kirpich::systems::roomStateOf(room);
    EXPECT_EQ(state.games, 2);
    EXPECT_EQ(state.gamesPlayed, 1);
    EXPECT_EQ(state.phase, RoomPhase::PLAYING);
    EXPECT_FALSE(state.winner);
    ASSERT_EQ(state.standings.size(), 3u);
    EXPECT_EQ(state.standings[0], (kirpich::RoomSeatStanding{.seriesWins = 1}));
    EXPECT_EQ(state.standings[2], (kirpich::RoomSeatStanding{.seriesLosses = 1}));

    (void)room.startMatch();
    (void)room.matchEnded(0);  // ann beats bob: over
    state = kirpich::systems::roomStateOf(room);
    EXPECT_EQ(state.phase, RoomPhase::OVER);
    EXPECT_EQ(state.winner, 0);
    EXPECT_FALSE(state.canStart);
}
