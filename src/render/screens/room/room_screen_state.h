#pragma once

// What a room's screens are showing: how far the lobby's roster is scrolled, how the match this copy has just
// played ended, whether it has been shown the room's tie-breaker or end, the host's row on the choice screen,
// and where the next match's handshake stands.
//
// This is the screens' own state, not the room's. Who is seated and what the host has told this copy are in
// state/room_state.h. It is a GameContext member of its own, because the screens own their whole state space
// in one place.
//
// Nothing here persists. A cold boot and the reset chord both return it to the values below
// (GameContext::reset), and so do leaving the lobby and a player's way onto the end-of-match screen
// (enterRoomResult, render/screens/room/room_screens.h).

#include <cstdint>

namespace kirpich {

struct RoomScreenState {
    // The first of the roster's rows the lobby shows: 0 shows the queue from its front.
    std::uint8_t scroll = 0;

    // The mouse is over the picture, so the back arrow is drawn (mouseHereNow, systems/back_button.h).
    bool mouseHere = false;

    // The screen is asking whether to leave the room - for the host, to close it - and the answer the cursor is
    // on. It opens on "no". The lobby, the tie-breaker screen and a joiner's choice screen ask.
    bool asking    = false;
    bool answerYes = false;

    // This copy played the match that has just ended, and whether it won it. A seated player who watched it
    // played neither.
    bool played = false;
    bool won    = false;

    // This copy has still to tell the room's host how its match ended (RoomWiring::report). Set on the way onto
    // the end-of-match screen, and cleared on the first frame of it or of Room Updates.
    bool reportOwed = false;

    // This copy's protocol has still to return to boot for the next match's handshake. Set on the way onto a
    // room's end-of-match screen, and done on the first frame of it or of Room Updates, whichever comes up
    // first: by then the master's last barrier code, which the slave is waiting on to leave the match, has gone
    // out.
    bool protocolResetOwed = false;

    // This copy has been shown Room Updates for the match that has just ended, which comes up by itself, ahead of
    // the end-of-match screen, while anyone has left since the last match ended.
    bool updatesShown = false;

    // This copy has been shown the end of the last match (RoomState::lastMatch), so the lobby does not bring it
    // there again. Cleared once no match has ended since the last one started.
    bool resultShown = false;

    // This copy has been taken on to the tie-breaker screen or the choice screen for the room as it stands, so
    // the lobby does not bring it there again - a seated player who does not play the tie-breaker waits for it
    // on the lobby. Cleared when a match ends and when the room is playing again.
    bool endShown = false;

    // The host's row on the choice screen: `close room`, or `play again` while false.
    bool chooseClose = false;

    // This copy has taken up the match the host started (RoomState::matchStart): its opponent is named, and
    // the handshake is under way.
    bool matchTaken = false;

    // This copy clocks the next match's handshake and has clocked it, and is waiting for the answer.
    bool handshakeClocked = false;

    // Frames the room's screens have run since this state was last reset; the host's lobby announces the room
    // on every kAnnounceEveryTicks-th of them (systems/link_discovery.h).
    std::uint32_t tick = 0;

    void reset() { *this = RoomScreenState{}; }

    friend constexpr bool operator==(const RoomScreenState&, const RoomScreenState&) = default;
};

}  // namespace kirpich
