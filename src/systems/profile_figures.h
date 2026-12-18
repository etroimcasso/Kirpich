#pragma once

// The figures a player's profile shows (ProfileFigures, state/player_profile.h), read from the records.

#include "state/player_profile.h"  // ProfileFigures

namespace kirpich {
struct AchievementState;
struct StatsState;
}  // namespace kirpich

namespace kirpich::systems {

// The player's own figures as their records stand: the All-Time ones as the All Time statistics pages show them
// with no filter on, the Single Player ones as they show the one-player tables, heart and not, and the
// Multiplayer ones as the two-player pages show every set and height. None of them is stored, so erasing the
// statistics or the achievements takes the figure with them.
[[nodiscard]] ProfileFigures profileFigures(const StatsState& stats, const AchievementState& achievements);

}  // namespace kirpich::systems
