#pragma once

// The rules a host sets for the two-player game it hosts. Every player in the game plays by them,
// whatever their own settings say.

namespace kirpich {

// Set on the Game Options screen (render/screens/connect/connect.h), carried in the host's announce
// (systems/link_discovery.h), in its welcome and in the master's rules frame
// (systems/link_transport.h), and read by the round (GameFlowState::twoPlayerRules). Every rule off is
// the game as the cartridge plays it.
//
// Heart is not one of these: it is the master's title-screen setting, read when the round is laid
// (GameFlowState::twoPlayerHeart).
struct GameRules {
    bool ghost = false;  // the falling piece casts a shadow on the row it would land on (render/ghost_piece.h)

    friend constexpr bool operator==(const GameRules&, const GameRules&) = default;
};

}  // namespace kirpich
