#pragma once

// Where the countdown before a two-player round stands: the number it shows, and the ticks it has run since it
// last moved on.
//
// The countdown's own state, a GameContext member of its own. Nothing here persists: a cold boot and the reset
// chord return it to the values below (GameContext::reset), and so do the round init, which begins the
// countdown from 3, and the countdown's own end (render/screens/get_ready/get_ready.h).

#include <cstdint>

namespace kirpich {

struct GetReadyState {
    // The number in the fields: 3, 2 or 1.
    std::uint8_t count = 3;

    // The ticks since `count` last changed.
    std::uint16_t ticks = 0;

    void reset() { *this = GetReadyState{}; }

    friend constexpr bool operator==(const GetReadyState&, const GetReadyState&) = default;
};

}  // namespace kirpich
