#pragma once

// What the connect screens are currently showing: which row each screen's cursor is on, the two text
// fields and the number entries, whether the host wants a password, the rules it sets, what the joiner's
// screen is doing, the host a search has found, the joiner asking to connect, the host this copy dialed,
// what each of the two has accepted, and the counts the dial's spacing, the host's announce and the waits'
// dots run on.
//
// This is the screens' own state, not the player's: nothing here persists. A cold boot and the reset
// chord both return it to the values below (GameContext::reset), and opening the connection menu does
// the same (openConnectMenu, connect.h beside this file). It is a GameContext member of its own,
// because the ten screens own their whole state space in one place.

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>
#include <vector>

#include <kirpich/game_state.h>

#include "state/game_rules.h"
#include "state/room_state.h"  // RoomKind
#include "systems/number_entry.h"
#include "systems/text_field.h"

namespace kirpich {

// How many places the address and password fields use, and the port and wins entries show. Forty takes
// three lines of sixteen inside the screen's margins (layout.h beside this file); sixteen is one line, and
// the password a joiner sends with its hello (systems/link_transport.h); five hold every port, up to
// 65535; three hold every number of wins, up to 255.
inline constexpr std::uint8_t kAddressLimit  = 40;
inline constexpr std::uint8_t kPasswordLimit = 16;
inline constexpr std::uint8_t kPortLimit     = 5;
inline constexpr std::uint8_t kWinsPlaces    = 3;
inline constexpr std::uint32_t kHighestPort  = 65535;

// Host Room's page: the most players a room seats, in two places; and a Series' games, in two places on the
// Game Rules page Host Room opens.
inline constexpr std::uint8_t kMaxPlayersPlaces = 2;
inline constexpr std::uint8_t kGamesPlaces      = 2;

// The GameRules::wins a room hosts with. A room has no wins rule - its Game Rules page holds the ghost piece and
// the room's mode - and with this value each of its games ends at the first round won (winningTally,
// systems/two_player_round.h).
inline constexpr std::uint8_t kRoomDefaultWins = 1;

// The connection menu's rows, top to bottom: under `connect`, direct, search and tournament; under
// `host`, game, room and tournament; under `user`, profile. Both tournament rows are drawn dimmed and the
// cursor never stands on them. PROFILE is last.
enum class ConnectMenuRow : std::uint8_t {
    DIRECT,
    SEARCH,
    JOIN_TOURNAMENT,
    HOST_GAME,
    HOST_ROOM,
    HOST_TOURNAMENT,
    PROFILE,
};

// The direct screen's rows: the address field, the password field, and `connect`.
enum class ConnectDirectRow : std::uint8_t { ADDRESS, PASSWORD, CONNECT };

// The search screen's rows, shown once a host that wants a password is found: the password field and
// `connect`.
enum class ConnectSearchRow : std::uint8_t { PASSWORD, CONNECT };

// The host's setup screens' rows: open or password, the password field, the port entry, on Host Room's page
// alone the max players entry, and `set game rules`, which opens the Game Rules page.
enum class HostSetupRow : std::uint8_t { MODE, PASSWORD, PORT, MAX_PLAYERS, RULES };

// The Game Rules page's rows: the ghost piece; the wins entry, on the page Host Game opens alone; the room's
// mode, on the page Host Room opens alone; a Series' games entry, on that page while the mode reads series;
// and `start hosting`, last.
enum class GameRulesRow : std::uint8_t { GHOST, WINS, MODE, GAMES, START };

// What a joiner's screen, or the host's, is doing, and so what its status line says.
enum class ConnectStatus : std::uint8_t {
    IDLE,              // nothing yet: the screen has just opened
    SEARCHING,         // listening for a host's announce
    FOUND,             // a host that wants a password was heard
    DIALING,           // a host answered the dial, and has not accepted or refused this copy yet
    LINKED,            // the host accepted this copy, or accepted a joiner it now waits for
    WAITING,           // the host is listening for a joiner
    NO_ANSWER,         // the dial found nobody, or the host closed without a word
    REFUSED_PASSWORD,  // the host refused this copy's password
    REFUSED_VERSION,   // the host runs a version this copy does not pair with
    REFUSED_BUSY,      // the host has another copy, or is on no screen that takes one
    DECLINED,          // the host denied this copy
    BAD_ADDRESS,       // the address has no host or no port
    CANNOT_SEARCH,     // another program holds the port a search listens on
    CANNOT_HOST,       // no port could be taken to listen on
    DROPPED,           // the copy that was linked has gone
    ROOM_FULL,         // the room this copy dialed has every seat taken
};

// An address held as text, zeros past its end. 46 places hold a v6 literal's longest spelling.
using AddressPlaces = std::array<char, 46>;

// The address as text: its places up to the first zero.
[[nodiscard]] inline std::string_view addressText(const AddressPlaces& places) noexcept {
    const std::string_view all{places.data(), places.size()};
    return all.substr(0, all.find('\0'));
}

// Text as an address holds it. What runs past the last place is left off.
[[nodiscard]] inline AddressPlaces addressPlaces(std::string_view text) noexcept {
    AddressPlaces places{};
    text.copy(places.data(), places.size());
    return places;
}

// A room as a host's announce tells it: its kind (RoomKind's byte, or kNoRoomKind for a Host Game), how many
// players it seats now and how many it holds.
struct AnnouncedRoom {
    std::uint8_t kind       = 0;
    std::uint8_t count      = 0;
    std::uint8_t maxPlayers = 0;

    friend bool operator==(const AnnouncedRoom&, const AnnouncedRoom&) = default;
};

// A host a search heard: its address as the announce's sender named it, the port its link listens on,
// whether it wants a password, the rules of the game it hosts, and its room, if it hosts one.
struct FoundHost {
    AddressPlaces host{};
    std::uint16_t port  = 0;
    bool          keyed = false;
    GameRules     rules{};
    AnnouncedRoom room{};

    friend bool operator==(const FoundHost&, const FoundHost&) = default;
};

// The found host's address as text.
[[nodiscard]] inline std::string_view foundHostName(const FoundHost& found) noexcept {
    return addressText(found.host);
}

struct ConnectState {
    // The mouse is over the picture, so the screens' back arrow is drawn (mouseHereNow, systems/back_button.h).
    bool mouseHere = false;

    ConnectMenuRow   menuRow    = ConnectMenuRow::DIRECT;
    ConnectDirectRow directRow  = ConnectDirectRow::ADDRESS;
    ConnectSearchRow searchRow  = ConnectSearchRow::PASSWORD;
    HostSetupRow     hostRow    = HostSetupRow::MODE;
    GameRulesRow     rulesRow   = GameRulesRow::GHOST;

    // The joiner's address, kAddressLimit places, and the password: the joiner's on the direct and
    // search screens, the host's own on its setup screen. kPasswordLimit places.
    systems::TextField address{};
    systems::TextField password{};

    // The port the host listens on, 0 to 65535 in kPortLimit places; 0 means the operating system picks
    // it. Opened at 0 each time the setup screen opens from the menu.
    systems::NumberEntry port{};

    // How many round wins take a match, kWinsLow to kWinsHigh in kWinsPlaces places, entered on the Game Rules
    // page Host Game opens. Opened at kDefaultWins with the setup screen; `rules.wins` follows it there.
    systems::NumberEntry wins{};

    // The field or number entry on the cursor's row has been entered - by A or a click - and takes the pad and
    // the keyboard. The cursor stands on its row without entering it; Up and Down walk past it then. Leaving
    // it by any of its ways out, a click anywhere else, moving to the next row and changing screens all clear
    // it. Moving the mouse does not.
    bool fieldEntered = false;

    // While something is entered, the row the mouse has moved onto - where the next click lands - which the
    // cursor is drawn on in place of the entered row; nothing while the mouse is on the entered row
    // (pointAtRow, systems/field_row.h). Held as the screen's row's value; cleared with nothing entered.
    std::optional<std::uint8_t> pointedRow{};

    // The setup screen's mode: open (false) or password (true).
    bool hostKeyed = false;

    // The setup screen is Host Room's page, not Host Game's.
    bool hostingRoom = false;

    // Host Room's page: the most players the room seats, kRoomPlayersLow to kRoomPlayersHigh in
    // kMaxPlayersPlaces places, opened at kRoomPlayersDefault.
    systems::NumberEntry maxPlayers{};

    // The Game Rules page Host Room opens: the room's mode, opened at series; and a Series' games,
    // kGamesLow to kGamesHigh (systems/room/room.h) in kGamesPlaces places, opened at kGamesDefault.
    RoomKind             roomKind = RoomKind::SERIES;
    systems::NumberEntry games{};

    // The rules the host sets on the Game Rules page. Not a setting and not kept between games: opening the
    // menu and opening a setup screen from it both return the ghost piece to off, and the wins to kDefaultWins
    // for a game or kRoomDefaultWins for a room. The game takes them when hosting starts
    // (GameFlowState::twoPlayerRules).
    GameRules rules{};

    ConnectStatus status = ConnectStatus::IDLE;

    // The host the search screen heard, until the screen is left or an open host's dial comes to nothing.
    std::optional<FoundHost> found{};

    // The open hosts a search does not dial on its own: each denied this copy, or this copy gave the dial
    // up or denied the game. Opening the search screen from the menu forgets them.
    std::vector<FoundHost> passedOver{};

    // The port the host listens on while it waits; 0 otherwise.
    std::uint16_t hostPort = 0;

    // Dials that failed since the screen opened, and the tick the next may go at. The wait between
    // them grows with the count (connect.h).
    std::uint8_t  attempt       = 0;
    std::uint32_t notBeforeTick = 0;

    // Ticks since the screen opened; the joiner's waiting and confirm screens go on with the count of the
    // screen that dialed. The host's announce, the dial's spacing and the waits' dots run on it.
    std::uint32_t tick = 0;

    // A joiner whose hello passed is waiting for the host's answer: set by the transport once the joiner's
    // profile has arrived behind its hello (LinkState::opponentProfile), and cleared when the host answers
    // or the joiner goes. joinerName is the address it connected from, empty while the engine names no
    // accepted peer.
    bool          joinerKnocking = false;
    AddressPlaces joinerName{};

    // The screen the approval screen returns to once it is answered: the waiting screen, or the room's screen
    // the joiner was raised over.
    GameState approvalReturn = GameState::HOST_WAITING;

    // The joiner the host accepted has accepted the game: set by the transport when its CONFIRM arrives,
    // cleared when the host accepts a joiner. The host clocks the handshake once it holds this.
    bool joinerConfirmed = false;

    // The host has clocked the handshake for the joiner it accepted.
    bool handshakeClocked = false;

    // The host this copy dialed, its address as typed or heard and its port; and the screen it was dialed
    // from, where a refusal or a B returns to.
    AddressPlaces joinedHost{};
    std::uint16_t joinedPort = 0;
    GameState     joinedFrom = GameState::CONNECT_DIRECT;

    // This copy has accepted the game on the confirm screen, and waits for the host's handshake.
    bool joinConfirmed = false;

    void reset() { *this = ConnectState{}; }

    friend bool operator==(const ConnectState&, const ConnectState&) = default;
};

}  // namespace kirpich
