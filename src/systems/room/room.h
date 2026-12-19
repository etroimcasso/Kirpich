#pragma once

// A room: the players one copy of the game hosts at once, the queue they wait in, and the match two of them
// are playing.
//
// The seats stand in queue order. The host's own seat is the first one admitted and is first in the queue;
// every player admitted after it takes the next seat at the back. A match is always the first two seats:
// before any match that is the host and the first joiner, and after one it is the player who won it - the
// standing winner, who stays first - and the next challenger behind them. When a match ends the winner
// stays where they are and the loser goes to the back of the queue. The first of the two plays as the
// master and clocks the handshake.
//
// A seat is named by its index in the queue, and an index changes when a seat ahead of it leaves or when a
// match's loser moves to the back. The host sends every member the whole queue each time it moves
// (systems/link_transport.h), and every message that names a seat names it by its index in the queue sent
// last, so a member reads every index against the queue it holds.
//
// A player who leaves is a departure: their name is held until it is told (takeDepartures). A player who
// leaves in the middle of a match ends it, and the other player wins.
//
// Room is plain logic, with no link and no screen: the host's copy holds one and its transport feeds it
// (systems/link_transport.h), and the room's screens read it through RoomState (state/room_state.h).

#include <cstdint>
#include <optional>
#include <vector>

#include "state/player_profile.h"  // LinkedProfile
#include "state/room_state.h"      // RoomKind, MatchEnd, RoomState

namespace kirpich::systems {

using kirpich::MatchEnd;
using kirpich::RoomKind;

// How many players a room holds, the host included: a host sets it from kRoomPlayersLow to
// kRoomPlayersHigh on Host Room's page, which opens at kRoomPlayersDefault.
inline constexpr int kRoomPlayersLow     = 2;
inline constexpr int kRoomPlayersHigh    = 16;
inline constexpr int kRoomPlayersDefault = 4;

// The peer a seat names for the host's own player, who is not one of the link's peers.
inline constexpr int kHostSeat = -1;

// One seat: the link's peer the player is on (kHostSeat for the host's own) and who they are.
struct Seat {
    int           peer = kHostSeat;
    LinkedProfile profile{};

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
    // kRoomPlayersLow-kRoomPlayersHigh.
    explicit Room(LinkedProfile host = {}, int maxPlayers = kRoomPlayersDefault,
                  RoomKind kind = RoomKind::ENDLESS) noexcept;

    // Seat the player on `peer` at the back of the queue, and answer their seat. A full room seats nobody
    // and answers nothing; so does a peer that already has a seat.
    std::optional<int> admit(int peer, const LinkedProfile& profile);

    // Whether every seat is taken.
    [[nodiscard]] bool full() const noexcept;

    // The seat the player on `peer` holds, if any.
    [[nodiscard]] std::optional<int> seatOf(int peer) const noexcept;

    // Whether a match can start: none is being played, and two players are seated.
    [[nodiscard]] bool canStart() const noexcept;

    // The first seat that is waiting: behind the first seat, and not in the match being played.
    [[nodiscard]] std::optional<int> nextChallenger() const noexcept;

    // Start the next match - the first seat against the next challenger, the first seat the master - and
    // answer it. Answers nothing, and starts nothing, unless canStart.
    std::optional<MatchStart> startMatch();

    // The match being played ends with the player at `winnerSeat` (one of its two seats) the winner: the
    // winner stands, the loser goes to the back of the queue, and the end is answered in seats of the queue
    // as it now stands. Each player's figures count the match, the winner's as won and the loser's as lost,
    // as their own copies count it, so the queue shows every record as it stands. Does nothing, and answers
    // nothing, with no match being played or a seat that is not in it.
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
    // lost. Answers nothing for a peer with no seat; the host's own seat never leaves this way.
    std::optional<Departure> depart(int peer);

    // The players who have left since the last call, in the order they left, and nobody after it.
    [[nodiscard]] std::vector<LinkedProfile> takeDepartures();

    [[nodiscard]] const std::vector<Seat>&       seats() const noexcept { return seats_; }
    [[nodiscard]] const std::optional<MatchStart>& match() const noexcept { return match_; }
    [[nodiscard]] const std::optional<MatchEnd>&   lastMatch() const noexcept { return lastMatch_; }
    [[nodiscard]] std::optional<int>              standing() const noexcept { return standing_; }
    [[nodiscard]] int                             maxPlayers() const noexcept { return maxPlayers_; }
    [[nodiscard]] RoomKind                        kind() const noexcept { return kind_; }

    friend bool operator==(const Room&, const Room&) = default;

private:
    std::vector<Seat>          seats_;
    std::optional<MatchStart>  match_;
    std::optional<MatchEnd>    lastMatch_;  // the last match that ended, until the next one starts
    std::optional<int>         standing_;   // the seat of the player who won the last match
    std::vector<LinkedProfile> departures_;
    int                        maxPlayers_ = kRoomPlayersDefault;
    RoomKind                   kind_       = RoomKind::ENDLESS;
};

// The room as the host's own screens read it: seated and hosting, its seat the host's, and the roster, the
// standing winner, whether a match can start or is being played, and the last match as `room` holds them.
// What the room's messages carry as events - the match starting, the departures told, the icons to put up -
// is not the room's to answer and is left at its default.
[[nodiscard]] RoomState roomStateOf(const Room& room);

}  // namespace kirpich::systems
