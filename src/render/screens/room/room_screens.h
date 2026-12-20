#pragma once

// A room's screens' logic: the lobby, the end-of-match screen, the Room Updates page, the tie-breaker screen, the
// choice screen, the watched match and the Room menu. They draw nothing and name no drawing type - each picture is
// a function of the room and the screens' state, built by RoomScreen (screen.h beside this file) and, for the
// watched match, by SpectateScreen (spectate_screen.h beside it).
//
// The lobby (ROOM_LOBBY) is where a room's players wait. The host reaches it by starting to host from Host
// Room's Game Rules page (render/screens/connect/connect.h); a joiner, once it has accepted the room on its
// confirm screen and the host has seated it.
//
//   Up, Down       scroll the roster a row, with TINK, stopping at either end; on the host's, Up from the
//                  roster's top goes to the page above it - where the room can be reached, the address, the port
//                  and the password as Host Game's waiting screen shows them - and Down there comes back, each
//                  with TINK (RoomScreenState::connectionShown). A click on a page arrow does the same
//   Start          the host: begin the next match, when two players are seated and none is being played
//   Select         opens the Room menu, which returns here
//   B              asks first, through the shared yes/no question (systems/yes_no_question.h), under the
//                  lobby's heading: the host's `close the room`, a joiner's `leave the room`. On "yes" the
//                  host stops hosting - every player is hung up on - and returns to the Game Rules page on
//                  `start hosting`, and a joiner leaves the room for the screen it dialed from; on "no" the
//                  lobby is as it was. Every other way out - the back arrow, the right button, a click on the
//                  presses' B - asks the same.
//
// While a match is being played the host's lobby shows only `b close`, and its Start does nothing. A room that has
// stopped playing - a seat leaving settled a Knockout or a tie, or this copy was seated after it stopped - takes a
// copy on the lobby on to the tie-breaker screen or the choice screen, once: a seated player who does not play the
// tie-breaker waits for it on the lobby.
//
// The end-of-match screen (ROOM_RESULT) follows every match in a room, and every match of a Host Game. A
// player in a room reaches it from the match's last result screen (enterRoomResult) and tells the room's
// host whether it won; a seated player who watched the match is brought to it from the lobby once the host
// says the match has ended. It shows what the match came to for this copy:
//
//   the winner     `you won!`, and over the card of the player it meets next `the next challenger`
//   the loser      `you lost!`, and `you will return to the back of the queue` - in a Knockout `you have been
//                  eliminated`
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
// When the match has brought a Series to its tie-breaker, or a Series or a Knockout to its end, the screen shows
// no `start next match`, and A, Start, B, a click anywhere, the right button or the back arrow move every copy
// on to the tie-breaker screen or the choice screen; the lobby is not reached from it until the room plays again.
//
// Room Updates (ROOM_UPDATES) names every player who has left since the last match ended. While anyone has, it
// comes up by itself as a match ends, ahead of the end-of-match screen - for a player, a watcher and the host
// alike - and A, B, Start, a click, the right button or the back arrow moves on to the end-of-match screen, the
// same for every copy, once a match. The next match starts only from the end-of-match screen.
//
// The tie-breaker screen (ROOM_TIE_BREAK) comes up when a Series' games are played with two or more players tied
// for the most wins. It names the two tied players who play the tie-breaker - the room has moved them to the
// front of the queue - and their wins and losses in the series.
//
//   Start          the host: begin the tie-breaker match; a click on the presses' line does the same
//   B              asks first, as on the lobby: the host's `close the room`, a joiner's `leave the room`; the
//                  back arrow and the right button ask the same
//
// The choice screen (ROOM_CHOICE) comes up when a Series or a Knockout has ended, and when the host has ended an
// Endless room, between matches (RoomWiring::endGame) or at the end of a match it marked the last
// (RoomWiring::markLastGame). It names who won the room - an Endless room's after `the host has ended the game
// early`.
//
//   Up, Down       the host: the cursor between `play again` and `close room`, with TINK, stopping at either
//                  end
//   A              the host: take the row - `play again` puts every seat back in arrival order with the scores
//                  cleared, and every copy goes to the lobby; `close room` hangs up on everyone, with no question
//                  first, and returns the host to the Game Rules page on `start hosting`
//   B              a joiner, who waits for the host: asks first, as on the lobby, and leaves the room on "yes";
//                  the host's B does nothing, its two rows being its ways out
//
// Both follow the room: once the host plays again every copy goes to the lobby, the roster from its front, and a
// tie a departure has settled gives way to the choice screen.
//
// The watched match (SPECTATING) is where a seated player who does not play a match watches it: the round, the
// master's screen as it relays it with the challenger's field beside it, and at the match's end the winner's
// victory screen (systems/spectate.h). The music and height screens are not shown: a copy goes here from the room
// screen it is on once the round, or the victory screen, has reached it (watchedMatchShown). The host watches the
// matches it does not play here too. Nothing a player presses acts on the match.
//
//   Start          opens the settings screen over the match (openSettings, systems/settings_screen.h); closing
//                  it returns here, and the match has gone on under it. A match the host starts that this copy
//                  plays closes the settings (leaveSettingsForMatch, systems/spectate.h)
//   Select         opens the Room menu over the match, which returns here
//
// It takes no B, no back arrow, no right button and no click. The match's end brings the copy to the end-of-match
// screen, or to Room Updates ahead of it, as it brings a copy waiting on the lobby; a room that has stopped
// playing takes it on to the tie-breaker screen or the choice screen; the host's copy announces the room, as its
// lobby does.
//
// The Room menu (ROOM_MENU) opens from the lobby and from the watched match, for the host and a joiner alike, and
// from the host's own paused round by Select (openRoomMenu; handleStartSelect, systems/gameplay.h), and returns to
// the one it opened from - the round still paused. It shows the seats' cards, two at a time in queue order, the
// cursor on one, the first seat's when it opens.
//
//   Up, Down       the cursor a card, with TINK, stopping at either end; the cards follow so the cursor's is shown
//   A              a joiner: that player's profile (openProfileOf, render/screens/profile/profile.h), which
//                  returns here; the host: that card's menu
//   Start          the host: its menu for the room, while that offers a row
//   B              back to the screen the menu opened from
//
// The card menu, the host's: the card, then `view profile` and `remove player`, the cursor on the first.
// `remove player` is not offered on the host's own card, nor on any card over the host's own round
// (cardMenuOffersRemove, room_screen_state.h).
//
//   Up, Down       the cursor a row, with TINK, stopping at either end
//   A              `view profile`: that player's profile, which returns to the cards; `remove player` asks
//                  first, through the shared yes/no question, `remove <name>` / `from the room?`; on "yes" the
//                  player is removed (RoomWiring::removePlayer) and the menu returns to the cards, and on "no" it
//                  is as it was
//   B              back to the cards
//
// The host's menu: `end game` while the room is Endless and either a match is being played or one has been won
// (hostMenuOffersEnd, room_screen_state.h), then `close room` but over the host's own round (hostMenuOffersClose);
// the cursor on the first. Over the host's own round in a Series or a Knockout it has no row, and Start on the
// cards does nothing.
//
//   Up, Down       as on the card menu
//   A              `end game` asks first. Between matches it asks `end the game?` / `<standing winner> has won`,
//                  and on "yes" the game ends with the standing winner the room's winner (RoomWiring::endGame)
//                  and every copy goes on to the choice screen. During a match it asks `end the game` /
//                  `after this match?`, and on "yes" marks the match the room's last (RoomWiring::markLastGame):
//                  nobody else is told, the row reads `cancel end game`, and the room ends, the match's winner its
//                  winner, when the match does. A on `cancel end game` takes the mark back at once, with no
//                  question, the cursor staying on the row. `close room` asks the lobby's `close` / `the room`, and
//                  on "yes" does what the lobby's does
//   B              back to the cards
//
// Opened from the lobby, the menu gives way to the watched match once its round reaches this copy, as the lobby
// does; opened from the watched match, it stays up while the match goes on. A player leaving moves every seat behind
// theirs up, so the card menu and the question about removing a player, which name a seat, give way to the cards,
// removing nobody. A match's end brings it to the end-of-match screen, and a room that has stopped playing to the
// tie-breaker screen or the choice screen, as it brings the lobby. The host's copy announces the room from it.
//
// Over the host's own paused round the menu is centered in the two-player picture, as the settings screen over a
// round is (roomMenuOverTwoPlayerRound, systems/picture.h). It leaves the round's link exchange alone - it stages no
// answer for a next match's handshake - and the host neither announces the room from it nor lets a joiner knock: an
// approval waits for the match to end. When the other copy ends the pause, or the match ends under it, the menu, a
// profile opened from it and a question it is asking come down at once (closeRoomMenuOverRound), and the round
// plays on.
//
// On all seven a room's next match is taken up as the host tells it (RoomState::matchStart): a copy that plays
// it clocks the handshake when it is the master, or answers the master's clock, and both go to the music
// screen; a copy that does not play it stays where it is until the match's round reaches it and then goes to
// watch it - a copy asking whether to leave the room answers the question first, and goes once it has said no -
// and the match's end brings it to the end-of-match screen, once a match: a copy that goes back to the lobby from
// there stays.
// The host raises its approval screen over the lobby, the end-of-match screen, Room Updates, the tie-breaker
// screen, the choice screen and the Room menu when a joiner asks to come in, and the approval returns to the
// screen it was raised over; the host program asks for a joiner only between matches, so the approval waits while
// the host watches or plays.
//
// The mouse: the back arrow at the top left of the lobby, of a room's end-of-match screen, of Room Updates, of the
// tie-breaker screen and of a joiner's choice screen (systems/back_button.h), and the right button anywhere on
// them, go back as B does. A click on the lobby's
// presses gives the half it lands on - the host's left half Start and its right half B, or either half B while
// only `b close` or a joiner's `b leave` shows - and a click on a scroll arrow scrolls. The question takes the
// mouse as every question does. On the end-of-match screen a click on the presses' line is Start for the
// room's host and for a Host Game's master; on Room Updates any click moves on. On the tie-breaker screen a click
// on the presses' line is the host's Start. On the host's choice screen moving onto a row puts the cursor there and
// a click on a row takes it; the host's has no back arrow, and its right button does nothing. On the Room menu the
// back arrow and the right button go back as B does; on the cards, moving onto a card puts the cursor on it, a
// click on one acts as A, and a click on a scroll arrow moves the cards one card; on the card menu and the host's
// menu, moving onto a row puts the cursor there and a click on a row takes it.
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

    // The room's host, on a room that is over: play again - every seat back in arrival order, the scores
    // cleared - or close the room, hanging up on everyone and returning to the Game Rules page.
    std::function<void()> restart;
    std::function<void()> closeRoom;

    // The room's host: remove the player at a seat from the room - their copy is told and hung up on, and they
    // leave as any player leaving does - and end an Endless room with its standing winner the room's winner,
    // which takes every copy on to the choice screen.
    std::function<void(int seat)> removePlayer;
    std::function<void()>         endGame;

    // The room's host, during a match of an Endless room: mark that match the room's last, or take the mark
    // back. Nobody is told; the room ends, its winner the match's, when the match does.
    std::function<void(bool last)> markLastGame;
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

// One frame of each screen. Each blinks the shared cursor, keeps the back arrow where it has one, offers the
// SLAVE code to a copy that clocks it while in a room, takes up a match the host has started, raises the host's
// approval when a joiner is asking, and then reads its presses as the comment at the top of this file says.
void roomLobby(GameContext& game, const RoomWiring& room, const ConnectWiring& connect);
void roomResult(GameContext& game, const RoomWiring& room, const ConnectWiring& connect);
void roomUpdates(GameContext& game, const RoomWiring& room, const ConnectWiring& connect);
void roomTieBreak(GameContext& game, const RoomWiring& room, const ConnectWiring& connect);
void roomChoice(GameContext& game, const RoomWiring& room, const ConnectWiring& connect);
void spectate(GameContext& game, const RoomWiring& room, const ConnectWiring& connect);
void roomMenu(GameContext& game, const RoomWiring& room, const ConnectWiring& connect);

// Open the Room menu on its cards, the cursor on the first seat, to return to `returnTo` - ROOM_LOBBY,
// SPECTATING, or TWO_PLAYER_GAME for the host's paused round (handleStartSelect) - with the screen-change cue.
void openRoomMenu(GameContext& game, GameState returnTo);

// Take down the Room menu over the host's paused round, and another player's profile opened from it or a question
// it is asking, so the dispatch that follows finds the round: the pause has ended under it, or the match is over.
// The round is as it was, nothing of it having been borrowed; no cue sounds.
void closeRoomMenuOverRound(GameContext& game);

// Whether the room has something waiting that the Room menu acts on: a match the host has started, a match's end
// or the room's tie-breaker or end not yet shown, a player having left since the menu last looked
// (RoomMenuState::seats), or - for a menu opened from the lobby - the watched match's round having reached this copy.
// Another player's profile, opened from the menu, returns to it when this holds.
[[nodiscard]] bool roomEventWaiting(const GameContext& game) noexcept;

// Install the seven handlers into ROOM_LOBBY, ROOM_RESULT, ROOM_UPDATES, ROOM_TIE_BREAK, ROOM_CHOICE, SPECTATING and
// ROOM_MENU.
void installRoomScreens(GameStateDispatcher& dispatcher, RoomWiring room, ConnectWiring connect);

}  // namespace kirpich::systems
