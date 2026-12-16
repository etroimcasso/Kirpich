#pragma once

// The three figures a player's profile shows, read from the records.

#include <cstddef>
#include <cstdint>

namespace kirpich {
struct AchievementState;
struct StatsState;
}  // namespace kirpich

namespace kirpich::systems {

// The whole game's score, how many achievements are earned, and the time played in rounds, in whole
// seconds with pauses left out - not the time the program has been open. They are the figures the
// All Time statistics pages show with no filter on.
//
// None of them is stored: each is read from the records whenever a screen asks, so erasing the
// statistics or the achievements takes the figure with them.
struct ProfileFigures {
    std::uint32_t score        = 0;
    std::size_t   achievements = 0;
    std::uint32_t playSeconds  = 0;

    friend constexpr bool operator==(const ProfileFigures&, const ProfileFigures&) = default;
};

[[nodiscard]] ProfileFigures profileFigures(const StatsState& stats, const AchievementState& achievements);

}  // namespace kirpich::systems
