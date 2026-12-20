#pragma once

// The connect screens' logic: how two copies of the game find each other and link, from the title
// screen's two-player Start to the music screen. They draw nothing and name no drawing type - each
// picture is a function of the screens' state, built by ConnectScreen (screen.h beside this file).
//
// The connection menu opens from the title screen's two-player Start while no other copy is linked
// (openConnectMenu). Its rows sit under three headings: under `connect`, `direct`, `search` and
// `tournament`; under `host`, `game`, `room` and `tournament`; under `user`, `profile`.
// Both `tournament` rows are drawn dimmed and the cursor steps over them (connectMenuRowSelectable). Up and
// Down walk the other five, A or Start opens the row's screen, and B
// returns to the title screen with the cursor still on two players. Opening the menu gives up whatever
// an earlier match left of the link - a listener still waiting, a dial whose host has gone - so every
// row starts from a closed one.
//
// Every screen takes the mouse. Moving it onto a row the cursor can stand on puts the cursor there, cueing nothing,
// and its left button does what A does on that row - on a field's or a number's row it enters it; on a selector - the
// setup screens' `mode`, the Game Rules page's `ghost` and the room's `mode` - it is the selector's click
// (selectorClick, systems/selector.h): a step on an arrow, and on the words the next option, the last back to the first. The back arrow at the top left (systems/back_button.h) leaves the screen as B
// does, from the menu to the title screen, whatever is entered. The right button anywhere goes back one step, as B
// does: out of an entered field, the cursor kept on its row, out of an entered number with its value put back, and
// with nothing entered off the screen as the arrow does. On a notice that asks, the left button on either half of the presses' line
// gives that half's answer, and going back is a no.
//
// Moving the mouse never leaves a text field or a number that has been entered: it goes on taking the keys, and the
// cursor is drawn on the row under the mouse to show where the next click lands (ConnectState::pointedRow, pointAtRow
// in systems/field_row.h). Over what is entered - its places or digits and their arrows, which can stand on the next
// row's line - is over its own row. A click in a field enters it and puts the pick on the place under it, or on the
// first after the text (pickTextFieldPlace), and a click on one of the picked place's arrows, once the field is
// entered, turns it. A click on a number's row enters it on the digit under the click, and a click on its arrows
// steps it or moves its pick (clickNumberEntry, systems/number_entry.h). A click anywhere else leaves what was
// entered and acts there, on no row too. Going back with the mouse leaves the screen whatever is entered.
//
//   direct  The joiner types the host's address as `host:port` and, for a host that wants one, the
//           password; `connect` dials. Start dials from any row.
//   search  The joiner listens for a host's announce on the local network. An open host is dialed as
//           soon as it is heard; a host that wants a password shows the password row and `connect`,
//           and is dialed when the player presses.
//   game    The host's setup: `mode` reads open or password, `password` is the host's password (dimmed
//           while open), `port` is the port to listen on, and `set game rules` opens the Game Rules page,
//           where hosting starts. Start opens the Game Rules page from any row, from inside the password and
//           the port too. The port is a number, 0 to 65535 in five places, at 0 when the screen opens from
//           the menu; 0 has the operating system pick the port, and any other number is the port listened on.
//   room    Host Room's page: Host Game's rows, with `max players` after the port - a number, 2 to 16 in two
//           places, at 4 when the page opens - then `set game rules`. A host whose room has every seat taken,
//           held or welcomed refuses the next joiner, which reads room is full.
//   profile The player's own profile, which is no part of connecting: its screens are in
//           render/screens/profile/profile.h, and B on the first of them returns here.
//
// The Game Rules page holds the rules of what is about to be hosted (state/game_rules.h), a row each, and
// only those that apply to it, then `start hosting`. From Host Game: `ghost` reads off or on, Left for off
// and Right for on; `wins` is a number, 1 to 255 in three places, the round wins that take the match, which
// GameRules::wins follows. From Host Room: `ghost`; `mode`, the room's mode, which Left and Right step through
// series, knockout and endless in that order (kRoomModeOrder) with an end stop at each end, opening at series,
// an arrow drawn toward each mode that lies that way, and a click on its row cycling it; and, while the
// mode reads series, `games`, a number, 2 to 99 in two places at 2 when the page opens, the games a Series
// plays. Stepping the mode off series with the cursor on `games` moves the cursor to `mode`. Up, Down and Tab
// walk the rows the cursor stands on, and it opens on `ghost`. `start hosting`, and Start from any row or from
// inside the wins or the games, listens on the setup screen's
// port: a game goes to its waiting screen, and a room to its lobby (render/screens/room/room_screens.h). A
// port that cannot be taken keeps the page, which reads cannot host here. B returns to the setup screen it
// was opened from with the cursor on `set game rules`. Opening a setup screen from the menu returns the ghost
// piece to off and the wins to four for a game, or kRoomDefaultWins for a room, and starting to host makes
// the rules the game's (GameFlowState::twoPlayerRules).
//
// The waiting screen shows the host's address, its port and its password while it listens, and
// announces itself on the local network. B stops hosting and returns to the Game Rules page, the cursor on
// `start hosting`.
//
// Nobody plays before both players have said yes, the host first:
//
//   1  The joiner's dial is answered. The joiner goes to its waiting screen, which names the host it
//      awaits; the host goes from its own waiting screen to the approval screen, which names the joiner.
//   2  On the approval screen A accepts and B denies, and either returns the host to the screen it was
//      raised over (ConnectState::approvalReturn): its waiting screen, or a room's.
//      The joiner goes to its confirm screen, which shows the host and the rules of the game, or back to
//      the screen it dialed from with the reason.
//   3  On the confirm screen A accepts and B denies. An accepted game has the host clock the handshake,
//      and both copies go to the music screen. A denied one returns the joiner to the screen it dialed
//      from, and leaves the host waiting for the next. A room's joiner shows the room on its confirm screen,
//      and once it accepts and the room seats it, it goes to the room's lobby instead.
//
// B on the joiner's waiting screen gives the dial up, and the approval screen closes when its joiner
// goes. A host that goes before it has answered reads as no answer; after that, a copy that goes returns
// the other to the screen it started from, reading the connection as dropped. A search does not dial an
// open host again on its own once either side has said no to it (ConnectState::passedOver). Every wait
// shows its dots.
//
// B returns from every other screen to the one that opened it.
//
// A text field - the address, a password - is a row the cursor walks past like any other until it is
// entered: A on its row, or a click in it (ConnectState::fieldEntered). An entered field takes the frame
// (textFieldFrame, systems/text_field.h; the fields are TextFieldEntry::FREE) and the keyboard.
// Finishing is the screen's own Start: it dials, or opens the Game Rules page. NextField - Tab, or a controller's
// Select - leaves the field and moves the cursor to the next row, wrapping from the last to the first; on a
// row with nothing entered Up and Down walk the rows, and NextField does too. The field's ways out - Escape,
// B on the first place, Backspace in an empty field - leave the field with the cursor kept on its row, and a
// Backspace still held does nothing in it until it is let go; B on the row then leaves the screen. Changing
// screens leaves the field too.
//
// A number - the host's port, max players, the wins, the games - is a row of the same kind, entered by A or a click on its leftmost
// digit, or a click on the digit under it, and taking the frame as a number entry (numberEntryFrame,
// systems/number_entry.h): Up and Down step the picked place, Left and Right move the pick, the digit keys type.
// A and Start keep its value, B and Escape put back the value it had when it was entered, each leaving it with the
// cursor on its row, with TINK; Start from inside a setup screen's number also opens the Game Rules page, and from
// inside the wins or the games starts hosting. NextField leaves it for the next row.
//
// The screens reach the network only through ConnectWiring, so the logic opens no socket of its own and
// a test drives it with stand-ins. Each screen's state is GameContext::connect.

#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <string_view>

#include "render/screens/connect/connect_state.h"
#include "retropp/net.h"  // Status
#include "systems/game_context.h"

namespace kirpich::systems {

class GameStateDispatcher;

// What starting to host answered: the port the host listens on.
struct HostStarted {
    std::uint16_t port = 0;
};

// The network, as the connect screens reach it. Every member may be left unset, and an unset member
// reads as nothing having happened: host answers nothing, startSearch false, hear nothing, dial
// Unreachable and ownAddress nothing; the others do nothing.
struct ConnectWiring {
    // Listen as the host on `port`, or on a port the operating system picks when `port` is 0, and take
    // joiners that present `password`. Nothing when the port could not be taken.
    std::function<std::optional<HostStarted>(std::string_view password, std::uint16_t port)> host;

    // Listen as host() does, and serve a room of at most `maxPlayers` players over it, run as `kind` - a
    // Series of `games` games - the host's own player seated first. Nothing when the port could not be taken.
    std::function<std::optional<HostStarted>(std::string_view password, std::uint16_t port, int maxPlayers,
                                             RoomKind kind, int games)>
        hostRoom;

    // Close the listener and hang up on any joiner. Called by the waiting screen's B, and as the menu
    // opens.
    std::function<void()> stopHosting;

    // Accept the joiner that is asking: it is welcomed to the game. Called by the approval screen's A.
    std::function<void()> approveJoiner;

    // Refuse the joiner that is asking, and hang up on it. Called by the approval screen's B.
    std::function<void()> declineJoiner;

    // Send one announce of the host's port, mode and rules on the local network.
    std::function<void()> announce;

    // Listen for announces. False when another program holds the port they arrive on.
    std::function<bool()> startSearch;

    // Stop listening for announces.
    std::function<void()> stopSearch;

    // The newest host heard since the last call, or nothing.
    std::function<std::optional<FoundHost>()> hear;

    // Dial `host` at `port` and present `password`. Waits inside the call for at most the dial's
    // timeout (systems/link_transport.h, kDialTimeout); Ok means a host answered, and the transport
    // reads whether it accepts.
    std::function<retropp::net::Status(std::string_view host, std::uint16_t port,
                                       std::string_view password)>
        dial;

    // Tell the host this copy accepts the game it was welcomed to. Called by the confirm screen's A.
    std::function<void()> confirmJoin;

    // Hang up on the host this copy dialed, whether or not it has answered. Called by B on the joiner's
    // waiting and confirm screens, on the way out of the direct and search screens, and as the menu
    // opens.
    std::function<void()> cancelDial;

    // This machine's address on its network, for the waiting screen to show; nothing when it has
    // none off the loopback.
    std::function<std::optional<std::string>()> ownAddress;

    // What the wait between failed dials is drawn from, so two copies retry apart.
    std::uint32_t backoffSeed = 0;
};

// The ticks a search waits before dialing an open host again, after `attempt` dials have failed
// (retropp::net::backoffDelay, at sixty ticks a second, rounded up).
[[nodiscard]] std::uint32_t dialBackoffTicks(int attempt, std::uint32_t seed);

// Open the connection menu: the screens' state reset (the cursor on `direct`, both fields empty, no
// status), the cursor shown and the shared blink armed.
void openConnectMenu(GameContext& game);

// Back to the connection menu from a screen one of its rows opened: the menu opened afresh with the
// cursor on `row`, and the screen-change cue.
void returnToConnectMenu(GameContext& game, ConnectMenuRow row);

// Whether the menu's cursor can stand on `row`. It cannot on a row nothing is behind yet: either
// tournament. The walk steps over a row this denies, and the menu draws it dimmed.
[[nodiscard]] constexpr bool connectMenuRowSelectable(ConnectMenuRow row) noexcept {
    switch (row) {
        case ConnectMenuRow::JOIN_TOURNAMENT:
        case ConnectMenuRow::HOST_TOURNAMENT:
            return false;
        case ConnectMenuRow::DIRECT:
        case ConnectMenuRow::SEARCH:
        case ConnectMenuRow::HOST_GAME:
        case ConnectMenuRow::HOST_ROOM:
        case ConnectMenuRow::PROFILE:
            break;
    }
    return true;
}

// Whether the setup screen's cursor can stand on `row`, on Host Room's page (`hostingRoom`) or Host Game's.
// Max players is Host Room's alone.
[[nodiscard]] constexpr bool hostSetupRowSelectable(HostSetupRow row, bool hostingRoom) noexcept {
    return row != HostSetupRow::MAX_PLAYERS || hostingRoom;
}

// Whether `row` stands on the Game Rules page opened from Host Room's page (`hostingRoom`) or from Host
// Game's, with the room's mode reading `kind`: the wins on Host Game's alone, the room's mode on Host Room's
// alone, and the games on Host Room's while the mode reads series.
[[nodiscard]] constexpr bool gameRulesRowShown(GameRulesRow row, bool hostingRoom, RoomKind kind) noexcept {
    switch (row) {
        case GameRulesRow::WINS:
            return !hostingRoom;
        case GameRulesRow::MODE:
            return hostingRoom;
        case GameRulesRow::GAMES:
            return hostingRoom && kind == RoomKind::SERIES;
        case GameRulesRow::GHOST:
        case GameRulesRow::START:
            break;
    }
    return true;
}

// Whether the Game Rules page's cursor can stand on `row`: every row the page shows.
[[nodiscard]] constexpr bool gameRulesRowSelectable(GameRulesRow row, bool hostingRoom, RoomKind kind) noexcept {
    return gameRulesRowShown(row, hostingRoom, kind);
}

// Whether a connect screen's text field has been entered in the state `game` is in, and so takes the
// keyboard: the field or number on the cursor's row - the direct screen's address or password, the search
// screen's password while a host that wants one is found, the host's setup's password while it wants one,
// its port or Host Room's max players, or the Game Rules page's wins or games - with ConnectState::fieldEntered
// set.
// It is the connect screens' part of textFieldFocused (systems/text_input.h), which the host asks.
[[nodiscard]] bool connectFieldFocused(const GameContext& game) noexcept;

// One frame of each screen. Each blinks the shared cursor, counts ConnectState::tick, offers the SLAVE
// code to a copy that clocks it (as the title screen does), and then reads its presses as the comment
// at the top of this file says.
void connectMenu(GameContext& game, const ConnectWiring& wiring);
void connectDirect(GameContext& game, const ConnectWiring& wiring);
void connectSearch(GameContext& game, const ConnectWiring& wiring);
void hostSetup(GameContext& game, const ConnectWiring& wiring);
void hostWaiting(GameContext& game, const ConnectWiring& wiring);
void gameRules(GameContext& game, const ConnectWiring& wiring);
void hostApproval(GameContext& game, const ConnectWiring& wiring);
void joinWaiting(GameContext& game, const ConnectWiring& wiring);
void joinConfirm(GameContext& game, const ConnectWiring& wiring);

// The moves a room's screens share with these (render/screens/room/room_screens.h).
//
// raiseHostApproval: a joiner is asking: the approval screen, with the screen-change cue, which returns to
// `returnTo` once the host has answered (ConnectState::approvalReturn).
//
// stopHostingToGameRules: the host stops hosting - the listener closed and every joiner hung up on - and
// returns to the Game Rules page with the cursor on `start hosting`, the status cleared, with the
// screen-change cue. The waiting screen's B, and a room's lobby's.
//
// hangUpOnHost: a joiner hangs up on its host and returns to the screen it dialed from, which reads what it
// read before the dial; a search does not dial that host again on its own. B on the joiner's waiting and
// confirm screens, and on a room's lobby.
void raiseHostApproval(GameContext& game, GameState returnTo);
void stopHostingToGameRules(GameContext& game, const ConnectWiring& wiring);
void hangUpOnHost(GameContext& game, const ConnectWiring& wiring);

// Install the ten handlers into their slots: CONNECT_MENU, CONNECT_DIRECT, CONNECT_SEARCH, HOST_SETUP,
// HOST_ROOM_SETUP (hostSetup, which reads which page it is from ConnectState::hostingRoom), HOST_WAITING,
// GAME_RULES, HOST_APPROVAL, JOIN_WAITING and JOIN_CONFIRM.
void installConnectScreens(GameStateDispatcher& dispatcher, ConnectWiring wiring);

}  // namespace kirpich::systems
