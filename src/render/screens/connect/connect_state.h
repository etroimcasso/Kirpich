#pragma once

// What the connect screens are currently showing: which row each screen's cursor is on, the two text
// fields, whether the host wants a password, the rules it sets, what the joiner's screen is doing, the
// host a search has found, and the counts the dial's spacing and the host's announce run on.
//
// This is the screens' own state, not the player's: nothing here persists. A cold boot and the reset
// chord both return it to the values below (GameContext::reset), and opening the connection menu does
// the same (openConnectMenu, connect.h beside this file). It is a GameContext member of its own,
// because the six screens own their whole state space in one place.

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>

#include "state/game_rules.h"
#include "systems/text_field.h"

namespace kirpich {

// How many places the address field and the password field use. Forty takes three lines of sixteen
// inside the screen's margins (layout.h beside this file); sixteen is one line, and the password a
// joiner sends with its hello (systems/link_transport.h).
inline constexpr std::uint8_t kAddressLimit  = 40;
inline constexpr std::uint8_t kPasswordLimit = 16;

// The connection menu's rows, top to bottom: under `connect`, direct and search; under `host`, game
// and room. HOST_ROOM is drawn dimmed and the cursor never stands on it.
enum class ConnectMenuRow : std::uint8_t { DIRECT, SEARCH, HOST_GAME, HOST_ROOM };

// The direct screen's rows: the address field, the password field, and `connect`.
enum class ConnectDirectRow : std::uint8_t { ADDRESS, PASSWORD, CONNECT };

// The search screen's rows, shown once a host that wants a password is found: the password field and
// `connect`.
enum class ConnectSearchRow : std::uint8_t { PASSWORD, CONNECT };

// The host's setup screen's rows: open or password, the password field, `game options`, and
// `start hosting`.
enum class HostSetupRow : std::uint8_t { MODE, PASSWORD, OPTIONS, START };

// The game options screen's rows, one a rule of GameRules.
enum class GameOptionsRow : std::uint8_t { GHOST };

// What a joiner's screen, or the host's, is doing, and so what its status line says.
enum class ConnectStatus : std::uint8_t {
    IDLE,              // nothing yet: the screen has just opened
    SEARCHING,         // listening for a host's announce
    FOUND,             // a host that wants a password was heard
    DIALING,           // a dial is out, or answered and waiting for the host to accept it
    LINKED,            // the host accepted this copy, or a joiner was accepted
    WAITING,           // the host is listening for a joiner
    NO_ANSWER,         // the dial found nobody, or the host closed without a word
    REFUSED_PASSWORD,  // the host refused this copy's password
    REFUSED_VERSION,   // the host runs a version this copy does not pair with
    REFUSED_BUSY,      // the host has already accepted another copy
    BAD_ADDRESS,       // the address has no host or no port
    CANNOT_SEARCH,     // another program holds the port a search listens on
    CANNOT_HOST,       // no port could be taken to listen on
    DROPPED,           // the copy that was linked has gone
};

// A host a search heard: its address as the announce's sender named it, the port its link listens on,
// whether it wants a password, and the rules of the game it hosts. 46 places hold a v6 literal's
// longest spelling.
struct FoundHost {
    std::array<char, 46> host{};
    std::uint16_t        port  = 0;
    bool                 keyed = false;
    GameRules            rules{};

    friend bool operator==(const FoundHost&, const FoundHost&) = default;
};

// The found host's address as text: its places up to the first zero.
[[nodiscard]] inline std::string_view foundHostName(const FoundHost& found) noexcept {
    const std::string_view all{found.host.data(), found.host.size()};
    return all.substr(0, all.find('\0'));
}

struct ConnectState {
    ConnectMenuRow   menuRow    = ConnectMenuRow::DIRECT;
    ConnectDirectRow directRow  = ConnectDirectRow::ADDRESS;
    ConnectSearchRow searchRow  = ConnectSearchRow::PASSWORD;
    HostSetupRow     hostRow    = HostSetupRow::MODE;
    GameOptionsRow   optionsRow = GameOptionsRow::GHOST;

    // The joiner's address, kAddressLimit places, and the password: the joiner's on the direct and
    // search screens, the host's own on its setup screen. kPasswordLimit places.
    systems::TextField address{};
    systems::TextField password{};

    // The setup screen's mode: open (false) or password (true).
    bool hostKeyed = false;

    // The rules the host sets on the game options screen. Not a setting and not kept between games:
    // opening the menu and opening the setup screen from it both return every rule to off. The game
    // takes them when hosting starts (GameFlowState::twoPlayerRules).
    GameRules rules{};

    ConnectStatus status = ConnectStatus::IDLE;

    // The host the search screen heard, until it is dialed or the screen is left.
    std::optional<FoundHost> found{};

    // The port the host listens on while it waits; 0 otherwise.
    std::uint16_t hostPort = 0;

    // Dials that failed since the screen opened, and the tick the next may go at. The wait between
    // them grows with the count (connect.h).
    std::uint8_t  attempt       = 0;
    std::uint32_t notBeforeTick = 0;

    // Ticks since the screen opened. The host's announce and the dial's spacing count on it.
    std::uint32_t tick = 0;

    // The host has clocked the handshake for the joiner it accepted.
    bool handshakeClocked = false;

    void reset() { *this = ConnectState{}; }

    friend bool operator==(const ConnectState&, const ConnectState&) = default;
};

}  // namespace kirpich
