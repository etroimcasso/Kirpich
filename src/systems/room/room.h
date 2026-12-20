#pragma once

// A room: the players one copy of the game hosts at once, the queue they wait in, the match two of them are
// playing, and how its mode brings the room to an end.
//
// The seats stand in queue order. The host's own seat is the first one admitted and is first in the queue;
// every player admitted after it takes the next seat at the back. A match is always the first two seats:
// before any match that is the host and the first joiner, and after one it is the player who won it - the
// standing winner, who stays first - and the next challenger behind them. The first of the two plays as the
// master and clocks the handshake.
//
// The room's mode (RoomKind, state/room_state.h) decides what a match's end does to its loser and when the
// room is over:
//   Endless  - the loser goes to the back of the queue. The room ends only when the host ends it (end), or at
//              the end of a match the host has marked the room's last (markLast).
//   Knockout - the loser is eliminated and goes to the back. An eliminated player stays seated, is shown on
//              the roster and watches every later match, but is never paired again. The field is set when
//              the first match starts: a player admitted after that is seated out of play, as an
//              eliminated player is, until the host plays again. The players still in play therefore
//              always stand ahead of those out of it. Once a match has been played and one player is left
//              in play - the rest eliminated or gone - the room is over with that player the winner.
//   Series   - the loser goes to the back, and every match is a game of the series: the winner's series
//              wins and the loser's series losses go up by one (RoomSeatStanding). When the games played
//              reach the room's games, the player alone at the most series wins wins the room. Two or more
//              tied at the most go to the tie-breaker: the tied players move to the front of the queue in
//              queue order, the rest behind them, and the first two play. A tie-breaker match counts in its
//              players' series wins and losses but is not one of the games; its loser is out of the tie,
//              and its winner meets the next tied player, until one is left, who wins the room.
// The series score is the room's own count, from zero, and never the players' lifetime won-lost record,
// which every match also counts (matchEnded). A Series or Knockout that is over starts no match until the
// host plays again (restart), which puts every seat back in the order they arrived and clears the scores.
//
// A seat is named by its index in the queue, and an index changes when a seat ahead of it leaves, when a
// match's loser moves to the back, and when the tie-breaker or play again reorders the queue. The host sends every member the whole queue each
// time it reorders (systems/link_transport.h), and every message that names a seat names it by its index in
// the queue sent last, so a member reads every index against the queue it holds.
//
// A player who leaves is a departure: their name is held until it is told (takeDepartures). A player who
// leaves in the middle of a match ends it, and the other player wins; in a Series that match is a game of
// the series and the other player's series win.
//
// Room is plain logic, with no link and no screen: the host's copy holds one and its transport feeds it
// (systems/link_transport.h), and the room's screens read it through RoomState (state/room_state.h).

#include <optional>
#include <vector>

#include "state/player_profile.h"  // LinkedProfile
#include "state/room_state.h"      // RoomKind, RoomPhase, RoomSeatStanding, MatchEnd, RoomState

namespace kirpich::systems {

using kirpich::MatchEnd;
using kirpich::RoomKind;
using kirpich::RoomPhase;
using kirpich::RoomSeatStanding;

// How many players a room holds, the host included: a host sets it from kRoomPlayersLow to
// kRoomPlayersHigh on Host Room's page, which opens at kRoomPlayersDefault.
inline constexpr int kRoomPlayersLow     = 2;
inline constexpr int kRoomPlayersHigh    = 16;
inline constexpr int kRoomPlayersDefault = 4;

// How many games a Series plays: a host sets it from kGamesLow to kGamesHigh on the Game Rules page, which
// opens at kGamesDefault.
inline constexpr int kGamesLow     = 2;
inline constexpr int kGamesHigh    = 99;
inline constexpr int kGamesDefault = 2;

// The peer a seat names for the host's own player, who is not one of the link's peers.
inline constexpr int kHostSeat = -1;

// One seat: the link's peer the player is on (kHostSeat for the host's own), who they are, where they stand
// in the room's mode, and the order they were admitted in (the host 0, each player after one more), which
// play again puts the queue back in.
struct Seat {
    int              peer = kHostSeat;
    LinkedProfile    profile{};
    RoomSeatStanding standing{};
    int              arrival = 0;

    friend constexpr bool operator==(const Seat&, const Seat&) = default;
};

// A match as it starts: the two seats that play it, the master first.
struct MatchStart {
    int masterSeat = 0;
    int slaveSeat  = 1;

    friend constexpr bool operator==(const MatchStart&, const MatchStart&) = default;
};

// The queue's last match as it reads once the seat at `erased` has left: an index past it moves up by one,
// and an index that was the departed player's no longer names anyone (-1, or no next challenger). With
// `seatCount` the seats left and the match over, the next challenger is the seat behind the first, if
// there is one. The host's Room and every member's copy of the queue apply the same rule.
[[nodiscard]] MatchEnd afterSeatLeft(MatchEnd end, int erased, int seatCount) noexcept;

class Room {
public:
    // A room with only the host's seat, holding `host` and at most `maxPlayers` players, clamped to
    // kRoomPlayersLow-kRoomPlayersHigh, run as `kind`. `games` is a Series' length, clamped to
    // kGamesLow-kGamesHigh; the other modes keep it and do not read it.
    explicit Room(LinkedProfile host = {}, int maxPlayers = kRoomPlayersDefault,
                  RoomKind kind = RoomKind::ENDLESS, int games = kGamesDefault) noexcept;

    // Seat the player on `peer` at the back of the queue, and answer their seat - out of play in a Knockout
    // whose first match has started. A full room seats nobody and answers nothing; so does a peer that
    // already has a seat.
    std::optional<int> admit(int peer, const LinkedProfile& profile);

    // Whether every seat is taken.
    [[nodiscard]] bool full() const noexcept;

    // The seat the player on `peer` holds, if any.
    [[nodiscard]] std::optional<int> seatOf(int peer) const noexcept;

    // Whether a match can start: none is being played, the room is not over, and two players still in play
    // are seated.
    [[nodiscard]] bool canStart() const noexcept;

    // The first seat that is waiting and still in play: behind the first seat, not in the match being
    // played, and not eliminated.
    [[nodiscard]] std::optional<int> nextChallenger() const noexcept;

    // Start the next match - the first seat against the next challenger, the first seat the master - and
    // answer it. Answers nothing, and starts nothing, unless canStart.
    std::optional<MatchStart> startMatch();

    // The match being played ends with the player at `winnerSeat` (one of its two seats) the winner: the
    // winner stands, the loser goes to the back of the queue - eliminated in a Knockout - and the mode's
    // score counts the match (see the top of this file). The room then reads whether its mode has ended it
    // or brought it to the tie-breaker, which reorders the queue. The end is answered in seats of the queue
    // as it now stands, with no next challenger when the room is no longer playing. Each player's figures
    // count the match, the winner's as won and the loser's as lost, as their own copies count it, so the
    // queue shows every record as it stands. Does nothing, and answers nothing, with no match being played
    // or a seat that is not in it.
    std::optional<MatchEnd> matchEnded(int winnerSeat);

    // What a player's leaving did: the seat they held, and the match it ended if they were playing one.
    struct Departure {
        int                     seat = -1;
        std::optional<MatchEnd> ended{};

        friend constexpr bool operator==(const Departure&, const Departure&) = default;
    };

    // The player on `peer` leaves: their seat is erased and their profile held among the departures. A
    // player who leaves a match being played ends it, the other player the winner and standing, with no
    // loser to move; that player's figures count the match as their copy does, abandoned, neither won nor
    // lost. In a Series that match is a game played and the other player's series win; in a Knockout it is
    // a match played. The room then reads whether its mode has ended it. Answers nothing for a peer with no
    // seat; the host's own seat never leaves this way.
    std::optional<Departure> depart(int peer);

    // End the room where it stands, the way the host ends an Endless room: while a standing winner is seated,
    // no match is being played and the room is not over already, the room is over with the standing winner
    // its winner, and the last match is kept. Answers whether it ended; otherwise nothing changes.
    bool end();

    // Mark the match being played the room's last, or take the mark back: in an Endless room while a match is
    // being played, nothing otherwise. Answers whether the mark changed. A marked match's end - or a player
    // leaving it - ends the room with that match's winner the room's winner, as end does between matches.
    bool markLast(bool last) noexcept;

    // Whether the match being played is marked the room's last.
    [[nodiscard]] bool lastGame() const noexcept { return lastGame_; }

    // Play again: every seat back in the order they arrived, every series score cleared and nobody
    // eliminated, no game played, the room playing, and no winner, standing winner, last match, match or mark.
    // The departures not yet told are kept.
    void restart();

    // The players who have left since the last call, in the order they left, and nobody after it.
    [[nodiscard]] std::vector<LinkedProfile> takeDepartures();

    // The seats still in a Series' tie, in queue order, while the room is at its tie-breaker; none otherwise.
    [[nodiscard]] std::vector<int> tiedSeats() const;

    // The seat of the player who won the room, while it is over and they are seated.
    [[nodiscard]] std::optional<int> winner() const noexcept;

    [[nodiscard]] const std::vector<Seat>&       seats() const noexcept { return seats_; }
    [[nodiscard]] const std::optional<MatchStart>& match() const noexcept { return match_; }
    [[nodiscard]] const std::optional<MatchEnd>&   lastMatch() const noexcept { return lastMatch_; }
    [[nodiscard]] std::optional<int>              standing() const noexcept { return standing_; }
    [[nodiscard]] int                             maxPlayers() const noexcept { return maxPlayers_; }
    [[nodiscard]] RoomKind                        kind() const noexcept { return kind_; }
    [[nodiscard]] int                             games() const noexcept { return games_; }
    [[nodiscard]] RoomPhase                       phase() const noexcept { return phase_; }

    // The matches played toward the room's end: a Series' games, tie-breakers not among them, or a
    // Knockout's matches. An Endless room counts none.
    [[nodiscard]] int gamesPlayed() const noexcept { return gamesPlayed_; }

    friend bool operator==(const Room&, const Room&) = default;

private:
    // Where the seats a room remembers by index stand, by their arrivals, so a reordering can carry them.
    struct Marks {
        std::optional<int> standing{};
        std::optional<int> lastWinner{};
        std::optional<int> lastLoser{};
    };

    [[nodiscard]] std::optional<int> seatOfArrival(int arrival) const noexcept;
    [[nodiscard]] Marks              marks() const;
    void                             restoreMarks(const Marks& marks);
    void                             reorder(std::vector<Seat> order);
    [[nodiscard]] int                inPlayCount() const noexcept;
    void                             settle();
    void                             settleKnockout();
    void                             settleSeries();
    void                             endWith(std::optional<int> winnerArrival);
    void                             endIfLast();

    std::vector<Seat>          seats_;
    std::optional<MatchStart>  match_;
    std::optional<MatchEnd>    lastMatch_;  // the last match that ended, until the next one starts
    std::optional<int>         standing_;   // the seat of the player who won the last match
    std::vector<LinkedProfile> departures_;
    std::vector<int>           tied_;           // the arrivals still in a Series' tie
    std::optional<int>         winnerArrival_;  // the arrival of the player who won the room
    int                        maxPlayers_  = kRoomPlayersDefault;
    RoomKind                   kind_        = RoomKind::ENDLESS;
    int                        games_       = kGamesDefault;
    int                        gamesPlayed_ = 0;
    RoomPhase                  phase_       = RoomPhase::PLAYING;
    int                        nextArrival_ = 1;
    bool                       lastGame_    = false;  // the match being played is the room's last
};

// The room as the host's own screens read it: seated and hosting, its seat the host's, and the roster with
// each seat's standing, the standing winner, whether a match can start or is being played, the games and the
// games played, the phase, the room's winner, the last match and whether the match being played is marked the
// room's last, as `room` holds them.
// What the room's messages carry as events - the match starting, the departures told, the icons to put up -
// is not the room's to answer and is left at its default.
[[nodiscard]] RoomState roomStateOf(const Room& room);

}  // namespace kirpich::systems
