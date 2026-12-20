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
// A room's host can remove a seated player (LinkTransport::removeFromRoom). The removed copy is told so, and
// removedByHost takes it to a notice of its own from any screen: the warning icon and the words YOU HAVE BEEN
// REMOVED BY THE HOST, on REMOVED_BY_HOST. Its presses are the dropped-link notice's.
//
// The notices draw nothing here and name no drawing type: their pictures are the screens under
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

// The other copy has left the link. Does nothing while either notice is already up. Otherwise it counts
// the drop, and then either returns the protocol to boot quietly (on the title screen, the copyright
// screens, or with no role elected, and never in a room - the title screen's cursor is left where it was)
// or ends the round and the match as abandoned, returns the protocol to boot, forgets the room, clears the
// pause, stops the music and raises the notice. The protocol returns to boot as returnProtocolToBoot says.
// A settings screen open over the round, or over a room's match this copy watches, is closed first, so what
// it borrowed from the screen under it goes back.
void peerLeft(GameContext& game, const LinkNoticeWiring& wiring = {});

// The player this copy was playing in a room has left the room. The round and the match end as abandoned,
// a settings screen open over the round is closed, the protocol returns to boot with the two-player flag
// kept, the pause is cleared and the music stops; then this copy goes to the room's end-of-match screen as the
// winner (enterRoomResult, render/screens/room/room_screens.h). The match is recorded as abandoned, not won,
// and nothing is reported to the host, which ended it when the other player left.
void opponentLeftRoom(GameContext& game, const LinkNoticeWiring& wiring = {});

// The room's host has removed this copy's player from the room. A round and a match under way end as
// abandoned, a settings screen open over the round or over a watched match is closed, the protocol returns to
// boot, the room and its screens' state are forgotten (RoomState::reset, RoomScreenState::reset), the pause is
// cleared, the music stops, and the game goes to REMOVED_BY_HOST. It is not a dropped link, and is not counted as one. The link
// itself is the transport's, which hangs up as it calls this.
void removedByHost(GameContext& game, const LinkNoticeWiring& wiring = {});

// The room's host has closed the room. As removedByHost - a round and a match under way end as abandoned, the
// screens over them close, the protocol returns to boot, the room is forgotten, the pause is cleared and the
// music stops - but the game goes to LINK_DROPPED with LinkState::roomClosedByHost set, whose notice reads GAME
// ENDED BY HOST. It is not a dropped link, and is not counted as one. The link is the transport's, which hangs
// up as it calls this.
void roomClosedByHost(GameContext& game, const LinkNoticeWiring& wiring = {});

// The protocol back to boot: MultiplayerState cleared, and the cable's protocol fields - what is staged, the
// handshake wait, the bulk transfer, the three message flags and the queued bytes. LinkState::linked,
// serialEnabled and the other player's profile (opponentProfile and opponentIconPending) are kept: they
// describe the cable and who is on it rather than the conversation. peerLeft returns it this way.
void returnProtocolToBoot(GameContext& game);

// ── State handler ─────────────────────────────────────────────────────────────────────────────────

// LINK_DROPPED and REMOVED_BY_HOST: Confirm or Start goes to the title screen; every other press does nothing.
void linkNotice(GameContext& game);

// ── Installer ─────────────────────────────────────────────────────────────────────────────────────

// Install linkNotice into LINK_DROPPED's and REMOVED_BY_HOST's dispatch slots.
void installLinkNotice(GameStateDispatcher& dispatcher);

}  // namespace kirpich::systems
