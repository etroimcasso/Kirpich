#pragma once

// The rules a host sets for the two-player game it hosts. Every player in the game plays by them,
// whatever their own settings say.

#include <cstdint>

namespace kirpich {

// How many round wins take a match: Host Game opens at kDefaultWins, and a host enters any number from
// kWinsLow to kWinsHigh (one byte). At kDefaultWins the match is the cartridge's: four wins, the fourth
// shown as five.
inline constexpr std::uint8_t kDefaultWins = 4;
inline constexpr std::uint8_t kWinsLow     = 1;
inline constexpr std::uint8_t kWinsHigh    = 255;

// Set on the Game Options screen (render/screens/connect/connect.h), carried in the host's announce
// (systems/link_discovery.h), in its welcome and in the master's rules frame
// (systems/link_transport.h), and read by the round and the result screens (GameFlowState::twoPlayerRules).
// The ghost piece off and four wins is the game as the cartridge plays it.
//
// Heart is not one of these: it is the master's title-screen setting, read when the round is laid
// (GameFlowState::twoPlayerHeart).
struct GameRules {
    bool ghost = false;  // the falling piece casts a shadow on the row it would land on (render/ghost_piece.h)

    // The round wins that take a match, kWinsLow to kWinsHigh (systems/two_player_round.h, winningTally).
    std::uint8_t wins = kDefaultWins;

    friend constexpr bool operator==(const GameRules&, const GameRules&) = default;
};

}  // namespace kirpich
