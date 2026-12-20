#include "systems/profile_figures.h"

#include <cstdint>
#include <limits>

#include "systems/achievements.h"  // achievementsUnlocked
#include "systems/stats.h"         // lifetimeTotals

namespace kirpich::systems {

ProfileFigures profileFigures(const StatsState& stats, const AchievementState& achievements) {
    const StatSlice      all = lifetimeTotals(stats, StatFilter{});
    const StatSlice      one = lifetimeTotals(stats, StatFilter{.players = StatPlayers::ONE, .heart = StatScope::ALL});
    const TwoPlayerSlice two = twoPlayerTotals(stats, TwoPlayerSelection{});
    return {.score             = all.score,
            .achievements      = achievementsUnlocked(achievements),
            .playSeconds       = all.seconds,
            .onePlayerRounds   = one.rounds,
            .onePlayerScore    = one.score,
            .onePlayerLines    = one.lines,
            .onePlayerTetrises = one.tetrises,
            .matches           = two.match.matches,
            .matchesWon        = two.match.matchesWon,
            .matchesLost       = two.match.matchesLost,
            .twoPlayerRounds   = two.play.rounds};
}

void countMatch(ProfileFigures& figures, MatchOutcome outcome) noexcept {
    const auto add = [](std::uint32_t& count) {
        if (count != std::numeric_limits<std::uint32_t>::max()) ++count;
    };
    add(figures.matches);
    if (outcome == MatchOutcome::WON) add(figures.matchesWon);
    if (outcome == MatchOutcome::LOST) add(figures.matchesLost);
}

}  // namespace kirpich::systems
