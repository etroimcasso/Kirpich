#include "systems/profile_figures.h"

#include "systems/achievements.h"  // achievementsUnlocked
#include "systems/stats.h"         // lifetimeTotals

namespace kirpich::systems {

ProfileFigures profileFigures(const StatsState& stats, const AchievementState& achievements) {
    const StatSlice all = lifetimeTotals(stats, StatFilter{});
    return {.score        = all.score,
            .achievements = achievementsUnlocked(achievements),
            .playSeconds  = all.seconds};
}

}  // namespace kirpich::systems
