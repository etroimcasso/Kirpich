#pragma once

// The connect screens' logic: how two copies of the game find each other and link, from the title
// screen's two-player Start to the music screen. They draw nothing and name no drawing type - each
// picture is a function of the screens' state, built by ConnectScreen (screen.h beside this file).
//
// The connection menu opens from the title screen's two-player Start while no other copy is linked
// (openConnectMenu). Its rows sit under two headings: under `connect`, `direct` and `search`; under
// `host`, `game` and `room`. `room` is drawn dimmed and the cursor never stands on it. Up and Down walk
// the other three, A or Start opens the row's screen, and B returns to the title screen with the cursor
// still on two players. Opening the menu gives up whatever an earlier match left of the link - a
// listener still waiting, a dial whose host has gone - so every row starts from a closed one.
//
//   direct  The joiner types the host's address as `host:port` and, for a host that wants one, the
//           password; `connect` dials. Start dials from any row.
//   search  The joiner listens for a host's announce on the local network. An open host is dialed as
//           soon as it is heard; a host that wants a password shows the password row and `connect`,
//           and is dialed when the player presses.
//   game    The host's setup: `mode` reads open or password, `password` is the host's password (dimmed
//           while open), `game options` opens the game options screen, and `start hosting` opens the
//           waiting screen. Start starts hosting from any row but `game options`, which it opens.
//
// The game options screen holds the rules of the game about to be hosted (state/game_rules.h), one row
// a rule: `ghost` reads off or on, Left for off and Right for on. B returns to the setup screen with the
// cursor on `game options`; no other press leaves it. Opening the setup screen from the menu returns
// every rule to off, and starting to host makes them the game's (GameFlowState::twoPlayerRules).
//
// The waiting screen shows the host's address, its port and its password while it listens, and
// announces itself on the local network. B stops hosting and returns to the setup screen.
//
// Nobody plays before both players have said yes, the host first:
//
//   1  The joiner's dial is answered. The joiner goes to its waiting screen, which names the host it
//      awaits; the host goes from its own waiting screen to the approval screen, which names the joiner.
//   2  On the approval screen A accepts and B denies, and either returns the host to its waiting screen.
//      The joiner goes to its confirm screen, which shows the host and the rules of the game, or back to
//      the screen it dialed from with the reason.
//   3  On the confirm screen A accepts and B denies. An accepted game has the host clock the handshake,
//      and both copies go to the music screen. A denied one returns the joiner to the screen it dialed
//      from, and leaves the host waiting for the next.
//
// B on the joiner's waiting screen gives the dial up, and the approval screen closes when its joiner
// goes. A host that goes before it has answered reads as no answer; after that, a copy that goes returns
// the other to the screen it started from, reading the connection as dropped. A search does not dial an
// open host again on its own once either side has said no to it (ConnectState::passedOver). Every wait
// shows its dots.
//
// B returns from every other screen to the one that opened it.
//
// A text field's row - the address, a password - takes the buttons its own way. Up and Down turn the
// picked place's wheel, on the key repeat; A or Right moves the pick forward and B or Left moves it
// back, each stopping at the field's ends; what the keyboard types lands at the pick
// (systems/text_field.h). NextField - Tab, or a controller's Select - moves the cursor to the next row,
// wrapping from the last to the first; on every other row Up and Down walk the rows, and NextField does
// too.
//
// Three presses back out of a field: Escape (LeaveField), wherever the pick stands; B on the field's
// first place or in an empty field; and Backspace with nothing to clear. Backing out goes to the row
// above - from the host's password to `mode`, from the direct screen's password to the address - and
// from a screen's first row, the address or the search screen's password, to the menu.
//
// While a field has the cursor the keyboard's lettered keys type rather than act (textFieldFocused), so
// the keyboard acts there with Enter, Tab, Escape and the arrows.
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
    // Listen on a port the operating system picks, as the host. Nothing when no port could be taken.
    std::function<std::optional<HostStarted>(std::string_view password)> host;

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

// Whether a text field has the cursor in the state `game` is in: the address or password row of the
// direct screen, the password row of the search screen while a host that wants one is found, and the
// password row of the host's setup while it wants one. The host declares text input for every tick
// this holds (retropp::Platform::textInput), so what the keyboard types reaches the field.
[[nodiscard]] bool textFieldFocused(const GameContext& game) noexcept;

// One frame of each screen. Each blinks the shared cursor, counts ConnectState::tick, offers the SLAVE
// code to a copy that clocks it (as the title screen does), and then reads its presses as the comment
// at the top of this file says.
void connectMenu(GameContext& game, const ConnectWiring& wiring);
void connectDirect(GameContext& game, const ConnectWiring& wiring);
void connectSearch(GameContext& game, const ConnectWiring& wiring);
void hostSetup(GameContext& game, const ConnectWiring& wiring);
void hostWaiting(GameContext& game, const ConnectWiring& wiring);
void gameOptions(GameContext& game, const ConnectWiring& wiring);
void hostApproval(GameContext& game, const ConnectWiring& wiring);
void joinWaiting(GameContext& game, const ConnectWiring& wiring);
void joinConfirm(GameContext& game, const ConnectWiring& wiring);

// Install the nine handlers into their slots: CONNECT_MENU, CONNECT_DIRECT, CONNECT_SEARCH, HOST_SETUP,
// HOST_WAITING, GAME_OPTIONS, HOST_APPROVAL, JOIN_WAITING and JOIN_CONFIRM.
void installConnectScreens(GameStateDispatcher& dispatcher, ConnectWiring wiring);

}  // namespace kirpich::systems
