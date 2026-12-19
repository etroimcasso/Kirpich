#pragma once

// The other copy leaving the link, and the notice that says so.
//
// A copy learns the other has left in one of two ways, and both arrive through the link transport
// (systems/link_transport.h): the connection falls, or a LEFT message arrives - the other copy's reset
// sends one before it resets, because its link stays open through a reset and the connection never
// falls. Quitting to the title screen from a paused round closes the link, and the other copy sees the
// connection fall. Either one calls peerLeft.
//
// What peerLeft does depends on where this copy is. On the title screen, the copyright screens, or
// anywhere a link role has not been elected, the protocol quietly returns to boot and nothing is shown:
// a title screen with nobody on the other end of the cable looks the same as one with somebody on it.
// A copy seated in a room (RoomState::inRoom) is never in the first group: the host leaving takes it to the
// notice from any screen, and the room is forgotten (RoomState::reset).
//
// Anywhere else - the setup screens, a round, the victory and defeat screens - the round and the match
// end as abandoned, the protocol returns to boot, the music stops, and the game goes to LINK_DROPPED:
// a notice with a warning icon and the words CONNECTION DROPPED. Confirm or Start on the notice goes to
// the title screen. After a LEFT the link itself stays open, so the two copies can start another match;
// after the connection falls, two-player Start opens the connection menu.
//
// The notice draws nothing here and names no drawing type: its picture is the screen under
// src/render/screens/link_notice/.

#include "systems/game_context.h"
#include "systems/stats.h"  // NowNanos

namespace kirpich::systems {

class GameStateDispatcher;

// What peerLeft needs from outside the game state: the clock an abandoned round is closed against.
// Unset, an abandoned round is closed at a length of zero; everything else about it is still counted.
struct LinkNoticeWiring {
    NowNanos now{};
};

// The other copy has left the link. Does nothing while the notice is already up. Otherwise it counts
// the drop, and then either returns the protocol to boot quietly (on the title screen, the copyright
// screens, or with no role elected, and never in a room - the title screen's cursor is left where it was)
// or ends the round and the match as abandoned, returns the protocol to boot, forgets the room, clears the
// pause, stops the music and raises the notice. The protocol returns to boot as returnProtocolToBoot says.
// A settings screen open over the round is closed first, so what it borrowed from the round goes back.
void peerLeft(GameContext& game, const LinkNoticeWiring& wiring = {});

// The player this copy was playing in a room has left the room. The round and the match end as abandoned,
// a settings screen open over the round is closed, the protocol returns to boot with the two-player flag
// kept, the pause is cleared and the music stops; then this copy goes to the room's end-of-match screen as the
// winner (enterRoomResult, render/screens/room/room_screens.h). The match is recorded as abandoned, not won,
// and nothing is reported to the host, which ended it when the other player left.
void opponentLeftRoom(GameContext& game, const LinkNoticeWiring& wiring = {});

// The protocol back to boot: MultiplayerState cleared, and the cable's protocol fields - what is staged, the
// handshake wait, the bulk transfer, the three message flags and the queued bytes. LinkState::linked,
// serialEnabled and the other player's profile (opponentProfile and opponentIconPending) are kept: they
// describe the cable and who is on it rather than the conversation. peerLeft returns it this way.
void returnProtocolToBoot(GameContext& game);

// ── State handler ─────────────────────────────────────────────────────────────────────────────────

// LINK_DROPPED: Confirm or Start goes to the title screen; every other press does nothing.
void linkNotice(GameContext& game);

// ── Installer ─────────────────────────────────────────────────────────────────────────────────────

// Install linkNotice into LINK_DROPPED's dispatch slot.
void installLinkNotice(GameStateDispatcher& dispatcher);

}  // namespace kirpich::systems
