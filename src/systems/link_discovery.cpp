#include "systems/link_discovery.h"

#include <algorithm>
#include <random>
#include <string>
#include <string_view>

namespace kirpich::systems {

namespace net = retropp::net;

namespace {

constexpr std::string_view kAnnounceHeader = "KIRPICH2";

constexpr std::size_t kPortAt  = 8;
constexpr std::size_t kKeyedAt = 10;
constexpr std::size_t kTagAt   = 11;
constexpr std::size_t kRulesAt = 15;
constexpr std::size_t kWinsAt  = 16;
constexpr std::size_t kKindAt  = 17;
constexpr std::size_t kCountAt = 18;
constexpr std::size_t kMaxAt   = 19;

// The rules byte's bits, one a rule.
constexpr unsigned kGhostBit = 0x01;

// Larger than an announce, so a longer datagram reads as itself and is passed over for its length.
constexpr std::size_t kReadBuffer = 64;

}  // namespace

std::array<std::byte, kAnnounceSize> writeAnnounce(const Announce& announce) {
    std::array<std::byte, kAnnounceSize> bytes{};
    for (std::size_t i = 0; i < kAnnounceHeader.size(); ++i) {
        bytes[i] = static_cast<std::byte>(kAnnounceHeader[i]);
    }
    bytes[kPortAt]     = static_cast<std::byte>(announce.port & 0xFFU);
    bytes[kPortAt + 1] = static_cast<std::byte>(announce.port >> 8U);
    bytes[kKeyedAt]    = static_cast<std::byte>(announce.keyed ? 1 : 0);
    for (std::size_t i = 0; i < 4; ++i) {
        bytes[kTagAt + i] = static_cast<std::byte>((announce.tag >> (8U * i)) & 0xFFU);
    }
    bytes[kRulesAt] = static_cast<std::byte>(announce.rules.ghost ? kGhostBit : 0U);
    bytes[kWinsAt]  = static_cast<std::byte>(announce.rules.wins);
    bytes[kKindAt]  = static_cast<std::byte>(announce.room.kind);
    bytes[kCountAt] = static_cast<std::byte>(announce.room.count);
    bytes[kMaxAt]   = static_cast<std::byte>(announce.room.maxPlayers);
    return bytes;
}

std::optional<Announce> readAnnounce(std::span<const std::byte> bytes) {
    if (bytes.size() != kAnnounceSize) {
        return std::nullopt;
    }
    for (std::size_t i = 0; i < kAnnounceHeader.size(); ++i) {
        if (bytes[i] != static_cast<std::byte>(kAnnounceHeader[i])) {
            return std::nullopt;
        }
    }
    Announce announce;
    announce.port = static_cast<std::uint16_t>(std::to_integer<unsigned>(bytes[kPortAt]) |
                                               (std::to_integer<unsigned>(bytes[kPortAt + 1]) << 8U));
    announce.keyed = std::to_integer<unsigned>(bytes[kKeyedAt]) != 0;
    for (std::size_t i = 0; i < 4; ++i) {
        announce.tag |= std::to_integer<std::uint32_t>(bytes[kTagAt + i]) << (8U * i);
    }
    announce.rules.ghost = (std::to_integer<unsigned>(bytes[kRulesAt]) & kGhostBit) != 0;
    announce.rules.wins  = std::max(std::to_integer<std::uint8_t>(bytes[kWinsAt]), kWinsLow);
    announce.room        = AnnouncedRoom{.kind       = std::to_integer<std::uint8_t>(bytes[kKindAt]),
                                         .count      = std::to_integer<std::uint8_t>(bytes[kCountAt]),
                                         .maxPlayers = std::to_integer<std::uint8_t>(bytes[kMaxAt])};
    return announce;
}

LinkDiscovery::LinkDiscovery() : tag_(std::random_device{}()) {}

bool LinkDiscovery::listen() {
    if (isListening_) {
        return true;
    }
    net::Bound bound = net::bindDatagram({.port = kDiscoveryPort});
    if (bound.status != net::Status::Ok) {
        return false;
    }
    listening_   = std::move(bound.socket);
    isListening_ = true;
    return true;
}

void LinkDiscovery::announce(std::uint16_t hostPort, bool keyed, GameRules rules, AnnouncedRoom room) {
    if (!isSending_) {
        net::Bound bound = net::bindDatagram({.port = 0});
        if (bound.status != net::Status::Ok) {
            return;
        }
        sending_   = std::move(bound.socket);
        isSending_ = true;
    }
    const std::array<std::byte, kAnnounceSize> bytes =
        writeAnnounce({.port = hostPort, .keyed = keyed, .tag = tag_, .rules = rules, .room = room});
    for (const net::Interface& iface : net::localAddresses()) {
        if (iface.loopback) continue;
        if (const std::optional<std::string> everyone = net::broadcastAddress(iface)) {
            (void)sending_.send({.host = *everyone, .port = kDiscoveryPort}, bytes);
        }
    }
    (void)sending_.send({.host = "127.0.0.1", .port = kDiscoveryPort}, bytes);
}

std::optional<FoundHost> LinkDiscovery::hear() {
    if (!isListening_) {
        return std::nullopt;
    }
    std::optional<FoundHost>          found;
    std::array<std::byte, kReadBuffer> buffer{};
    for (;;) {
        const net::Received heard = listening_.receive(buffer);
        if (heard.status == net::Status::Truncated) continue;
        if (heard.status != net::Status::Ok) return found;

        const std::optional<Announce> other =
            readAnnounce(std::span<const std::byte>(buffer).first(heard.bytes));
        if (!other || other->tag == tag_) continue;

        FoundHost host{.port = other->port, .keyed = other->keyed, .rules = other->rules, .room = other->room};
        const std::size_t length = std::min(heard.from.host.size(), host.host.size());
        std::copy_n(heard.from.host.begin(), length, host.host.begin());
        found = host;
    }
}

void LinkDiscovery::stop() {
    listening_   = net::DatagramSocket{};
    sending_     = net::DatagramSocket{};
    isListening_ = false;
    isSending_   = false;
}

std::uint32_t LinkDiscovery::tag() const noexcept { return tag_; }

}  // namespace kirpich::systems
