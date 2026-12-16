// The rules a host sets for the two-player game it hosts (src/state/game_rules.h).

#include <gtest/gtest.h>

#include "state/game_flow_state.h"
#include "state/game_rules.h"

using kirpich::GameRules;

// Boot is every rule off: the game as the cartridge plays it.
TEST(GameRules, EveryRuleIsOffAtBoot) {
    EXPECT_FALSE(GameRules{}.ghost);
    EXPECT_EQ(kirpich::GameFlowState{}.twoPlayerRules, GameRules{});
}

TEST(GameRules, RulesCompareByField) {
    EXPECT_EQ(GameRules{.ghost = true}, GameRules{.ghost = true});
    EXPECT_NE(GameRules{.ghost = true}, GameRules{});
}
