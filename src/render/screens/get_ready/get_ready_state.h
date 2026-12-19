#pragma once

// Where the countdown before a two-player round stands: the number it shows, and the ticks it has run since it
// last moved on.
//
// The countdown's own state, a GameContext member of its own. Nothing here persists: a cold boot and the reset
// chord return it to the values below (GameContext::reset), and so does every round's start, which begins the
// countdown from 3 (systems/two_player_setup.h).

#include <cstdint>

namespace kirpich {

struct GetReadyState {
    // The number on the screen, 3, 2 or 1; 0 while `go!` stands.
    std::uint8_t count = 3;

    // The ticks since `count` last changed.
    std::uint16_t ticks = 0;

    void reset() { *this = GetReadyState{}; }

    friend constexpr bool operator==(const GetReadyState&, const GetReadyState&) = default;
};

}  // namespace kirpich
