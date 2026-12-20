#pragma once

// The room this copy is in, as its screens read it: who is seated, in queue order; which seat is this
// copy's own; who stands; the match that is starting or has just ended; who has left since the last
// match ended; and, while this copy watches the match being played, what it has of it.
//
// The host's copy fills it from the room it holds (systems/room/room.h); every other copy fills it from what
// the host sends (systems/link_transport.h). A seat is an index into `roster`, which is the queue as the host
// last sent it, so every index this struct holds is read against it. Nothing here persists: a cold boot,
// the reset chord and leaving the room return it to the values below.

#include <array>
#include <cstdint>
#include <optional>
#include <vector>

#include "state/link_state.h"      // ScreenFrame, FieldFrame
#include "state/player_profile.h"  // LinkedProfile

namespace kirpich {

// A room's mode: how its queue runs and how the room ends. In every mode a match's winner stays first in the
// queue and plays the next challenger.
//   ENDLESS  - the loser goes to the back of the queue, and the room never ends.
//   KNOCKOUT - the loser is eliminated: they stay seated and watch, and are never paired again. The room
//              ends when one player is left standing.
//   SERIES   - the loser goes to the back, and the room ends after a set number of games, won by the player
//              who won the most of them in this room; a tie for the most is settled by tie-breaker matches.
// An enumerator's value is the byte the announce and the welcome carry; a Host Game carries kNoRoomKind
// there. The order the Game Rules page steps through is kRoomModeOrder, not the values' order.
enum class RoomKind : std::uint8_t {
    ENDLESS  = 1,
    KNOCKOUT = 2,
    SERIES   = 3,
};

// The byte the announce and the welcome carry for a game that is not a room.
inline constexpr std::uint8_t kNoRoomKind = 0;

// The modes in the order the Game Rules page's Mode row steps through them, Series first, and where a mode
// stands in it.
inline constexpr std::array<RoomKind, 3> kRoomModeOrder{RoomKind::SERIES, RoomKind::KNOCKOUT, RoomKind::ENDLESS};

[[nodiscard]] constexpr int roomModeIndex(RoomKind kind) noexcept {
    for (std::size_t i = 0; i < kRoomModeOrder.size(); ++i) {
        if (kRoomModeOrder[i] == kind) {
            return static_cast<int>(i);
        }
    }
    return 0;
}

// Where a room stands toward its end.
//   PLAYING   - matches are played as the mode runs them. An Endless room is always here.
//   TIE_BREAK - a Series has played its games with two or more players tied for the most wins; the tied
//               players play tie-breaker matches, the first two of them at the front of the queue, until
//               one is left.
//   OVER      - a Series or a Knockout has ended with a winner; no match starts until the host plays again.
enum class RoomPhase : std::uint8_t {
    PLAYING   = 0,
    TIE_BREAK = 1,
    OVER      = 2,
};

// What a seat holds besides its player: their wins and losses in this room's series, counted from zero
// when the series starts and cleared when the host plays again - never the player's lifetime record - and
// whether they are out of a Knockout's play: eliminated by a match they lost, or seated after its first
// match started, until the host plays again. A room of another mode leaves the counts at zero; only a
// Knockout puts a player out of play.
struct RoomSeatStanding {
    std::uint8_t seriesWins   = 0;
    std::uint8_t seriesLosses = 0;
    bool         eliminated   = false;

    friend constexpr bool operator==(const RoomSeatStanding&, const RoomSeatStanding&) = default;
};

// A match as it ends, in seats of the queue as it stands after the end: the winner, the loser (-1 when the
// loser left the room), and the next challenger, the player the winner meets next, if any - none when the
// match has brought a Series to its tie-breaker or a Series or Knockout to its end. A seat that has left
// since reads -1.
struct MatchEnd {
    int                winner = 0;
    int                loser  = -1;
    std::optional<int> next{};

    friend constexpr bool operator==(const MatchEnd&, const MatchEnd&) = default;
};

// The match this copy is told is starting: the seat it plays against and whether it clocks the handshake as
// the master, or, for a copy not playing it, no opponent.
struct RoomMatchStart {
    std::optional<int> opponentSeat{};
    bool               clocks = false;

    friend constexpr bool operator==(const RoomMatchStart&, const RoomMatchStart&) = default;
};

// The match a seated player who is not playing it watches, as the newest of each that has reached this copy: the
// master's screen, and the challenger's field beside it.
struct WatchedMatch {
    ScreenFrame screen{};
    FieldFrame  field{};

    friend bool operator==(const WatchedMatch&, const WatchedMatch&) = default;
};

struct RoomState {
    // This copy is seated in a room: set when the host's room message arrives, or when this copy opens one.
    bool inRoom = false;

    // This copy hosts the room.
    bool hosting = false;

    // This copy's own seat.
    int ownSeat = 0;

    // The room's maximum, and its mode.
    int      maxPlayers = 0;
    RoomKind kind       = RoomKind::ENDLESS;

    // The seat of the player who won the last match and stays on, until they leave; nothing before the first.
    std::optional<int> standing{};

    // The host's room can start a match: two players are seated and none is being played. Only the host's copy
    // sets it; every other copy reads false.
    bool canStart = false;

    // The host's room has a match being played. Only the host's copy sets it; every other copy reads false.
    bool matchPlaying = false;

    // Who holds each seat, in queue order, and where each stands in the room's mode, parallel to it: a seat is
    // its index in both.
    std::vector<LinkedProfile>    roster{};
    std::vector<RoomSeatStanding> standings{};

    // A Series' games, and the matches played toward the room's end: a Series' games, tie-breakers not among
    // them, or a Knockout's matches (systems/room/room.h).
    int games       = 0;
    int gamesPlayed = 0;

    // Where the room stands toward its end, and the seat of the player who won it while it is over and they
    // are seated.
    RoomPhase          phase = RoomPhase::PLAYING;
    std::optional<int> winner{};

    // A match the host has started, until the screen that acts on it takes it.
    std::optional<RoomMatchStart> matchStart{};

    // The last match that ended, until the next one starts.
    std::optional<MatchEnd> lastMatch{};

    // The host has marked the match being played the room's last: the room ends when it does
    // (systems/room/room.h, markLast). Only the host's copy sets it; nobody else is told, and every other copy
    // reads false.
    bool lastGame = false;

    // The players who have left, told with the last match's end; cleared when the next match starts. The
    // Room Updates page lists them.
    std::vector<LinkedProfile> departures{};

    // The seats whose icon the host program has still to put on the screen: a seat whose holder has an icon
    // of their own, when it is seated or moves.
    std::vector<int> iconsPending{};

    // This copy is seated and watches the match being played: set when a match starts that this copy does not
    // play, and cleared when one starts that it plays and when a match ends. `watched` is what it has of that
    // match, and returns to its defaults whenever `watching` is set or cleared.
    bool         watching = false;
    WatchedMatch watched{};

    // A joiner's view of the room it has been welcomed to and not yet seated in: how many are seated, as the
    // welcome counted them.
    int welcomeCount = 0;

    void reset() { *this = RoomState{}; }

    friend bool operator==(const RoomState&, const RoomState&) = default;
};

}  // namespace kirpich
