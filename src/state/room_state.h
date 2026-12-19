#pragma once

// The room this copy is in, as its screens read it: who is seated, in queue order; which seat is this
// copy's own; who stands; the match that is starting or has just ended; and who has left since the last
// match ended.
//
// The host's copy fills it from the room it holds (systems/room/room.h); every other copy fills it from what
// the host sends (systems/link_transport.h). A seat is an index into `roster`, which is the queue as the host
// last sent it, so every index this struct holds is read against it. Nothing here persists: a cold boot,
// the reset chord and leaving the room return it to the values below.

#include <cstdint>
#include <optional>
#include <vector>

#include "state/player_profile.h"  // LinkedProfile

namespace kirpich {

// How a room's queue runs. Endless is the queue that never ends: the winner stays and the loser goes to the
// back. Its byte is the one the announce and the welcome carry; a Host Game carries kNoRoomKind there.
enum class RoomKind : std::uint8_t {
    ENDLESS = 1,
};

// The byte the announce and the welcome carry for a game that is not a room.
inline constexpr std::uint8_t kNoRoomKind = 0;

// A match as it ends, in seats of the queue as it stands after the end: the winner, the loser (-1 when the
// loser left the room), and the next challenger, the player the winner meets next, if any. A seat that has
// left since reads -1.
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

struct RoomState {
    // This copy is seated in a room: set when the host's room message arrives, or when this copy opens one.
    bool inRoom = false;

    // This copy hosts the room.
    bool hosting = false;

    // This copy's own seat.
    int ownSeat = 0;

    // The room's maximum, and its kind.
    int      maxPlayers = 0;
    RoomKind kind       = RoomKind::ENDLESS;

    // The seat of the player who won the last match and stays on, until they leave; nothing before the first.
    std::optional<int> standing{};

    // The host's room can start a match: two players are seated and none is being played. Only the host's copy
    // sets it; every other copy reads false.
    bool canStart = false;

    // The host's room has a match being played. Only the host's copy sets it; every other copy reads false.
    bool matchPlaying = false;

    // Who holds each seat, in queue order.
    std::vector<LinkedProfile> roster{};

    // A match the host has started, until the screen that acts on it takes it.
    std::optional<RoomMatchStart> matchStart{};

    // The last match that ended, until the next one starts.
    std::optional<MatchEnd> lastMatch{};

    // The players who have left, told with the last match's end; cleared when the next match starts. The
    // Room Updates page lists them.
    std::vector<LinkedProfile> departures{};

    // The seats whose icon the host program has still to put on the screen: a seat whose holder has an icon
    // of their own, when it is seated or moves.
    std::vector<int> iconsPending{};

    // A joiner's view of the room it has been welcomed to and not yet seated in: how many are seated, as the
    // welcome counted them.
    int welcomeCount = 0;

    void reset() { *this = RoomState{}; }

    friend bool operator==(const RoomState&, const RoomState&) = default;
};

}  // namespace kirpich
