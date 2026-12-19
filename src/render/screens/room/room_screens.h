#pragma once

// A room's screens' logic: the lobby, the end-of-match screen and the Room Updates page. They draw nothing
// and name no drawing type - each picture is a function of the room and the screens' state, built by
// RoomScreen (screen.h beside this file).
//
// The lobby (ROOM_LOBBY) is where a room's players wait. The host reaches it by starting to host from Host
// Room's Game Rules page (render/screens/connect/connect.h); a joiner, once it has accepted the room on its
// confirm screen and the host has seated it.
//
//   Up, Down       scroll the roster a row, with TINK, stopping at either end
//   Start          the host: begin the next match, when two players are seated and none is being played
//   B              asks first, through the shared yes/no question (systems/yes_no_question.h), under the
//                  lobby's heading: the host's `close the room`, a joiner's `leave the room`. On "yes" the
//                  host stops hosting - every player is hung up on - and returns to the Game Rules page on
//                  `start hosting`, and a joiner leaves the room for the screen it dialed from; on "no" the
//                  lobby is as it was. Every other way out - the back arrow, the right button, a click on the
//                  presses' B - asks the same.
//
// While a match is being played the host's lobby shows only `b close`, and its Start does nothing.
//
// The end-of-match screen (ROOM_RESULT) follows every match in a room, and every match of a Host Game. A
// player in a room reaches it from the match's last result screen (enterRoomResult) and tells the room's
// host whether it won; a seated player who watched the match is brought to it from the lobby once the host
// says the match has ended. It shows what the match came to for this copy:
//
//   the winner     `you won!`, and over the card of the player it meets next `the next challenger`
//   the loser      `you lost!`, and `you will return to the back of the queue`
//   a watcher      `<winner> has defeated <loser>!`, and over the card `next challenger`
//   Host Game      the winner's screen or `you lost!`, both with the other player's card over `the next
//                  challenger`, and `push start` on the master's
//
//   Start          the room's host: start the next match, while one can start (`start next match` shows
//                  then); the Host Game's master: the next match, which both copies start on the height
//                  screen; the slave goes with it
//   B              in a room, the lobby, where the host can close the room and a joiner leave it; a Host
//                  Game's end-of-match screen takes no B
//
// Room Updates (ROOM_UPDATES) names every player who has left since the last match ended. While anyone has, it
// comes up by itself as a match ends, ahead of the end-of-match screen - for a player, a watcher and the host
// alike - and A, B, Start, a click, the right button or the back arrow moves on to the end-of-match screen, the
// same for every copy, once a match. The next match starts only from the end-of-match screen.
//
// On all three a room's next match is taken up as the host tells it (RoomState::matchStart): a copy that plays
// it clocks the handshake when it is the master, or answers the master's clock, and both go to the music
// screen; a copy that does not play it waits on the lobby, and its end brings it to the end-of-match screen,
// once a match: a copy that goes back to the lobby from there stays.
// The host raises its approval screen over any of the three when a joiner asks to come in, and the approval
// returns to the screen it was raised over.
//
// The mouse: the back arrow at the top left of the lobby, of a room's end-of-match screen and of Room Updates
// (systems/back_button.h), and the right button anywhere on them, go back as B does. A click on the lobby's
// presses gives the half it lands on - the host's left half Start and its right half B, or either half B while
// only `b close` or a joiner's `b leave` shows - and a click on a scroll arrow scrolls. The question takes the
// mouse as every question does. On the end-of-match screen a click on the presses' line is Start for the
// room's host and for a Host Game's master; on Room Updates any click moves on.
//
// The screens reach the room only through RoomWiring and the network through ConnectWiring
// (render/screens/connect/connect.h), so a test drives them with stand-ins. Their own state is
// GameContext::roomScreen; the room is GameContext::room.

#include <functional>

#include "render/screens/connect/connect.h"  // ConnectWiring
#include "systems/game_context.h"

namespace kirpich::systems {

class GameStateDispatcher;

// The room, as its screens reach it. Every member may be left unset, and an unset member reads as nothing
// having happened: startMatch answers false and report does nothing.
struct RoomWiring {
    // The room's host: start the next match. Answers whether one started; it sets RoomState::matchStart when
    // it does.
    std::function<bool()> startMatch;

    // This copy's match in a room has ended, and whether it won: told to the room's host.
    std::function<void(bool won)> report;

    // The room's host, on a Series or Knockout that is over: play again - every seat back in arrival order,
    // the scores cleared - or close the room, hanging up on everyone and returning to the Game Rules page.
    std::function<void()> restart;
    std::function<void()> closeRoom;
};

// Onto the end-of-match screen as a player - or, in a room where anyone has left since the last match ended,
// onto Room Updates ahead of it: the screens' state reset, `won` kept, and the report owed to the host when
// `report` is set and this copy is in a room. Whichever of the two comes up first sends the report on its
// first frame and, in a room, returns the protocol to boot (returnProtocolToBoot, systems/link_notice.h) with
// the two-player flag kept, so the next match's handshake finds it waiting - not before, since the master's
// last barrier code has still to go out on the frame it arrives. A Host Game keeps its protocol, since its
// next match is started over it, and counts the match in the other player's profile
// (LinkState::opponentProfile), so their card's record keeps up. Called at the end of a match
// (twoPlayerRematch, systems/two_player_victory.h) and when the other player leaves a room's match
// (opponentLeftRoom).
void enterRoomResult(GameContext& game, bool won, bool report);

// One frame of each screen. Each blinks the shared cursor, keeps the back arrow, offers the SLAVE code to a
// copy that clocks it while in a room, takes up a match the host has started, raises the host's approval
// when a joiner is asking, and then reads its presses as the comment at the top of this file says.
void roomLobby(GameContext& game, const RoomWiring& room, const ConnectWiring& connect);
void roomResult(GameContext& game, const RoomWiring& room, const ConnectWiring& connect);
void roomUpdates(GameContext& game, const RoomWiring& room, const ConnectWiring& connect);

// Install the three handlers into ROOM_LOBBY, ROOM_RESULT and ROOM_UPDATES.
void installRoomScreens(GameStateDispatcher& dispatcher, RoomWiring room, ConnectWiring connect);

}  // namespace kirpich::systems
