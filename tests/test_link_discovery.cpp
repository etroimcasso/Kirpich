// The announce a waiting host sends: its bytes written and read back, and what is passed over. The
// sockets themselves open nothing here; finding a host on a real network is checked by hand.

#include <gtest/gtest.h>

#include <array>
#include <cstddef>
#include <optional>
#include <span>
#include <vector>

#include "state/game_rules.h"
#include "systems/link_discovery.h"

using kirpich::systems::Announce;
using kirpich::systems::kAnnounceSize;
using kirpich::systems::readAnnounce;
using kirpich::systems::writeAnnounce;

TEST(LinkDiscovery, AnAnnounceReadsBackAsWritten) {
    const Announce sent{.port = 52011, .keyed = true, .tag = 0xDEADBEEF};
    const std::array<std::byte, kAnnounceSize> bytes = writeAnnounce(sent);
    const std::optional<Announce> read = readAnnounce(bytes);
    ASSERT_TRUE(read.has_value());
    EXPECT_EQ(*read, sent);

    const Announce open{.port = 1, .keyed = false, .tag = 7};
    EXPECT_EQ(readAnnounce(writeAnnounce(open)), open);
}

TEST(LinkDiscovery, TheHeaderIsTheGamesOwn) {
    std::array<std::byte, kAnnounceSize> bytes = writeAnnounce({.port = 4000});
    const char* header = "KIRPICH2";
    for (std::size_t i = 0; i < 8; ++i) {
        EXPECT_EQ(bytes[i], static_cast<std::byte>(header[i])) << "header byte " << i;
    }
    // The engine example's header is another program's announce.
    const char* other = "RPPLINK1";
    for (std::size_t i = 0; i < 8; ++i) {
        bytes[i] = static_cast<std::byte>(other[i]);
    }
    EXPECT_FALSE(readAnnounce(bytes).has_value());
}

TEST(LinkDiscovery, AnotherLengthIsPassedOver) {
    const std::array<std::byte, kAnnounceSize> bytes = writeAnnounce({.port = 4000});
    std::vector<std::byte> longer(bytes.begin(), bytes.end());
    longer.push_back(std::byte{0});
    EXPECT_FALSE(readAnnounce(longer).has_value());
    EXPECT_FALSE(readAnnounce(std::span<const std::byte>(bytes).first(kAnnounceSize - 1)).has_value());
}

TEST(LinkDiscovery, ThePortAndTagGoLeastSignificantFirst) {
    const std::array<std::byte, kAnnounceSize> bytes =
        writeAnnounce({.port = 0x1234, .keyed = true, .tag = 0x0A0B0C0D});
    EXPECT_EQ(bytes[8], std::byte{0x34});
    EXPECT_EQ(bytes[9], std::byte{0x12});
    EXPECT_EQ(bytes[10], std::byte{1});
    EXPECT_EQ(bytes[11], std::byte{0x0D});
    EXPECT_EQ(bytes[14], std::byte{0x0A});
    EXPECT_EQ(bytes[15], std::byte{0});
}

// The last byte is the rules of the game the host hosts, a bit a rule, and they read back as sent.
TEST(LinkDiscovery, TheRulesCrossInTheLastByte) {
    for (const bool ghost : {false, true}) {
        const Announce sent{.port = 4000, .tag = 9, .rules = {.ghost = ghost}};
        const std::array<std::byte, kAnnounceSize> bytes = writeAnnounce(sent);
        EXPECT_EQ(bytes[15], ghost ? std::byte{1} : std::byte{0});
        EXPECT_EQ(readAnnounce(bytes), sent);
    }
}

// The announce is twenty bytes; the wins that take the host's match follow the rules byte and read back as sent, and
// a game's three room bytes after them are zero.
TEST(LinkDiscovery, TheWinsCrossAfterTheRules) {
    EXPECT_EQ(kAnnounceSize, 20u);
    for (const std::uint8_t wins : {std::uint8_t{1}, std::uint8_t{4}, std::uint8_t{7}, std::uint8_t{255}}) {
        const Announce sent{.port = 4000, .tag = 9, .rules = {.ghost = true, .wins = wins}};
        const std::array<std::byte, kAnnounceSize> bytes = writeAnnounce(sent);
        EXPECT_EQ(bytes[15], std::byte{1});
        EXPECT_EQ(bytes[16], static_cast<std::byte>(wins));
        for (std::size_t i = 17; i < kAnnounceSize; ++i) {
            EXPECT_EQ(bytes[i], std::byte{0}) << "a game's room byte " << i;
        }
        EXPECT_EQ(readAnnounce(bytes), sent);
    }
    std::array<std::byte, kAnnounceSize> zero = writeAnnounce({.port = 4000});
    zero[16]                                  = std::byte{0};
    ASSERT_TRUE(readAnnounce(zero).has_value());
    EXPECT_EQ(readAnnounce(zero)->rules.wins, kirpich::kWinsLow) << "no match is won at zero";
}

// A room's announce carries its kind, its count and its maximum in its last three bytes, and reads them back.
TEST(LinkDiscovery, ARoomCrossesInTheLastThreeBytes) {
    const Announce sent{.port  = 4000,
                        .tag   = 9,
                        .rules = {.wins = 1},
                        .room  = kirpich::AnnouncedRoom{.kind = 1, .count = 3, .maxPlayers = 16}};
    const std::array<std::byte, kAnnounceSize> bytes = writeAnnounce(sent);
    EXPECT_EQ(bytes[17], std::byte{1});
    EXPECT_EQ(bytes[18], std::byte{3});
    EXPECT_EQ(bytes[19], std::byte{16});
    ASSERT_TRUE(readAnnounce(bytes).has_value());
    EXPECT_EQ(readAnnounce(bytes)->room, sent.room);
    EXPECT_EQ(readAnnounce(writeAnnounce({.port = 4000}))->room, kirpich::AnnouncedRoom{}) << "a game's are zero";
}

// Every room mode crosses as its byte and reads back.
TEST(LinkDiscovery, EveryRoomModeCrosses) {
    for (const kirpich::RoomKind kind : kirpich::kRoomModeOrder) {
        const auto     byte = static_cast<std::uint8_t>(kind);
        const Announce sent{.port = 4000, .room = kirpich::AnnouncedRoom{.kind = byte, .count = 2, .maxPlayers = 4}};
        const std::array<std::byte, kAnnounceSize> bytes = writeAnnounce(sent);
        EXPECT_EQ(bytes[17], std::byte{byte});
        ASSERT_TRUE(readAnnounce(bytes).has_value());
        EXPECT_EQ(readAnnounce(bytes)->room.kind, byte);
    }
}

// An announce from a copy before this one - sixteen bytes under "KIRPICH1" - is passed over.
TEST(LinkDiscovery, AnEarlierCopysAnnounceIsPassedOver) {
    std::array<std::byte, 16> earlier{};
    const char*               header = "KIRPICH1";
    for (std::size_t i = 0; i < 8; ++i) earlier[i] = static_cast<std::byte>(header[i]);
    earlier[8] = std::byte{0xA0};
    EXPECT_FALSE(readAnnounce(earlier).has_value());

    std::array<std::byte, kAnnounceSize> padded = writeAnnounce({.port = 4000});
    for (std::size_t i = 0; i < 8; ++i) padded[i] = static_cast<std::byte>(header[i]);
    EXPECT_FALSE(readAnnounce(padded).has_value()) << "the old header at the new length";
}

// A zero rules byte is the ghost piece off, and a bit that names no rule turns none on.
TEST(LinkDiscovery, AnUnknownRuleBitTurnsNothingOn) {
    std::array<std::byte, kAnnounceSize> bytes =
        writeAnnounce({.port = 4000, .rules = {.ghost = true}});
    for (const std::byte last : {std::byte{0}, std::byte{0xFE}}) {
        bytes[15]       = last;
        const auto read = readAnnounce(bytes);
        ASSERT_TRUE(read.has_value());
        EXPECT_EQ(read->rules, kirpich::GameRules{});
    }
}
