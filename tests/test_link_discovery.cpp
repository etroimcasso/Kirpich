// The announce a waiting host sends: its bytes written and read back, and what is passed over. The
// sockets themselves open nothing here; finding a host on a real network is checked by hand.

#include <gtest/gtest.h>

#include <array>
#include <cstddef>
#include <optional>
#include <span>
#include <vector>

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
    const char* header = "KIRPICH1";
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

// A zero last byte is every rule off, and a bit that names no rule turns none on.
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
