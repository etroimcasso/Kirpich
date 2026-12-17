#pragma once

// The three figures a player's profile shows (ProfileFigures, state/player_profile.h), read from the records.

#include "state/player_profile.h"  // ProfileFigures

namespace kirpich {
struct AchievementState;
struct StatsState;
}  // namespace kirpich

namespace kirpich::systems {

// The player's own figures as their records stand: the ones the All Time statistics pages show with no
// filter on. None of them is stored, so erasing the statistics or the achievements takes the figure with
// them.
[[nodiscard]] ProfileFigures profileFigures(const StatsState& stats, const AchievementState& achievements);

}  // namespace kirpich::systems
