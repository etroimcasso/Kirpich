#pragma once

// The figures a player's profile shows (ProfileFigures, state/player_profile.h), read from the records.

#include <cstdint>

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

// How a match ended for one player: won, lost, or abandoned when the other left it.
enum class MatchOutcome : std::uint8_t { WON, LOST, ABANDONED };

// Count one match in another player's figures as that player's own copy counts it - one more match, and one
// more won or lost, or neither for one abandoned - so a record shown on this copy keeps up with the matches
// played since it crossed. Each count stops at its largest value.
void countMatch(ProfileFigures& figures, MatchOutcome outcome) noexcept;

}  // namespace kirpich::systems
