#pragma once

// Finding a host on the local network: the announce a waiting host sends, and the datagram sockets
// that send it and hear it.
//
// A searching copy binds kDiscoveryPort and reads what arrives there. A host sends its announce from a
// socket on a port the operating system picks, to the broadcast address of every network it is on and
// to 127.0.0.1, every kAnnounceEveryTicks ticks while it waits. A host and a searcher on one machine
// never contend for a port, and the copy on the loopback hears the host beside it.
//
// The announce is twenty bytes: "KIRPICH2", then the port the host's link listens on (two bytes,
// least significant first), whether it wants a password (one byte, 0 or 1), the tag that tells one
// copy's announces from another's (four bytes, least significant first), the rules of the game it
// hosts (one byte: bit 0 is GameRules::ghost, the rest zero), the round wins that take its match
// (one byte, GameRules::wins), and its room: the room's kind (RoomKind's byte, or kNoRoomKind for a Host
// Game), how many players it seats and how many it holds, a byte each, all three zero for a game. Anything else
// arriving on the port - another length, another header, an announce from a copy before this one - is
// passed over.
//
// The bytes are pure functions (writeAnnounce, readAnnounce); LinkDiscovery holds the sockets. The
// connect screens reach it through their wiring (render/screens/connect/connect.h), never directly.

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>

#include "render/screens/connect/connect_state.h"  // FoundHost
#include "retropp/net.h"
#include "state/game_rules.h"

namespace kirpich::systems {

// The port a searching copy listens on.
inline constexpr std::uint16_t kDiscoveryPort = 47629;

// The announce's length on the wire.
inline constexpr std::size_t kAnnounceSize = 20;

// How often a waiting host announces, in ticks.
inline constexpr std::uint32_t kAnnounceEveryTicks = 30;

// What one announce says.
struct Announce {
    std::uint16_t port  = 0;      // the port the host's link listens on
    bool          keyed = false;  // the host wants a password
    std::uint32_t tag   = 0;      // tells this copy's announces from another's
    GameRules     rules{};        // the rules of the game it hosts
    AnnouncedRoom room{};         // its room, all zero for a game

    friend bool operator==(const Announce&, const Announce&) = default;
};

// The announce as its twenty bytes.
[[nodiscard]] std::array<std::byte, kAnnounceSize> writeAnnounce(const Announce& announce);

// The announce `bytes` carries, or nothing when they are not kAnnounceSize long or do not begin with
// the header. A keyed byte other than 0 reads as keyed, a rules bit that names no rule is ignored, and a wins
// of zero reads as kWinsLow.
[[nodiscard]] std::optional<Announce> readAnnounce(std::span<const std::byte> bytes);

// The two datagram sockets. Holds nothing until listen or announce opens one; stop closes both.
class LinkDiscovery {
public:
    // A tag drawn from std::random_device; no socket is opened.
    LinkDiscovery();

    // Bind kDiscoveryPort on every interface's IPv4 address, to hear announces. False when another
    // socket holds the port - a second searching copy on the same machine. Binding again while
    // listening keeps the socket and answers true.
    [[nodiscard]] bool listen();

    // Send one announce of `hostPort`, `keyed`, `rules` and `room`, with this copy's tag, from a socket on a port
    // the operating system picks (opened on the first call): to the broadcast address of every network
    // this machine is on, and to 127.0.0.1. A send the network refuses is passed over.
    void announce(std::uint16_t hostPort, bool keyed, GameRules rules, AnnouncedRoom room = {});

    // Read every datagram waiting on the listening socket and answer the newest announce that is not
    // this copy's own: the sender's address and the announce's port, mode, rules and room. Nothing when no
    // announce is waiting, or when the socket is not listening.
    [[nodiscard]] std::optional<FoundHost> hear();

    // Close both sockets. The next listen or announce opens them again.
    void stop();

    [[nodiscard]] std::uint32_t tag() const noexcept;

private:
    std::uint32_t                 tag_ = 0;
    retropp::net::DatagramSocket  listening_{};
    retropp::net::DatagramSocket  sending_{};
    bool                          isListening_ = false;
    bool                          isSending_   = false;
};

}  // namespace kirpich::systems
