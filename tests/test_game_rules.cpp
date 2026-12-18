// The rules a host sets for the two-player game it hosts (src/state/game_rules.h).

#include <gtest/gtest.h>

#include "state/game_flow_state.h"
#include "state/game_rules.h"
#include "state/multiplayer_state.h"
#include "systems/two_player_round.h"

using kirpich::GameRules;

// Boot is the ghost piece off and four wins: the game as the cartridge plays it.
TEST(GameRules, EveryRuleIsOffAtBoot) {
    EXPECT_FALSE(GameRules{}.ghost);
    EXPECT_EQ(GameRules{}.wins, 4);
    EXPECT_EQ(kirpich::GameFlowState{}.twoPlayerRules, GameRules{});
}

TEST(GameRules, RulesCompareByField) {
    EXPECT_EQ(GameRules{.ghost = true}, GameRules{.ghost = true});
    EXPECT_NE(GameRules{.ghost = true}, GameRules{});
}

// A host enters one to 255 round wins, one byte.
TEST(GameRules, TheWinsRunFromOneTo255) {
    EXPECT_EQ(kirpich::kDefaultWins, 4);
    EXPECT_EQ(kirpich::kWinsLow, 1);
    EXPECT_EQ(kirpich::kWinsHigh, 255);
    EXPECT_NE(GameRules{.wins = 7}, GameRules{});
}

// The tally that wins a match is the rule's number, except at four, where the cartridge's match is first to four
// shown as five.
TEST(GameRules, TheWinningTallyIsTheRulesExceptAtFour) {
    using kirpich::systems::winningTally;
    EXPECT_EQ(winningTally(GameRules{.wins = 1}), 1);
    EXPECT_EQ(winningTally(GameRules{.wins = 3}), 3);
    EXPECT_EQ(winningTally(GameRules{.wins = 4}), 5);
    EXPECT_EQ(winningTally(GameRules{.wins = 5}), 5);
    EXPECT_EQ(winningTally(GameRules{.wins = 7}), 7);
    EXPECT_EQ(winningTally(GameRules{.wins = 255}), 255);
}

// A match is won when either side's tally reaches the winning tally.
TEST(GameRules, AMatchIsWonAtTheWinningTally) {
    using kirpich::systems::matchWon;
    kirpich::MultiplayerState m;
    m.ourWins   = 4;
    m.theirWins = 3;
    EXPECT_FALSE(matchWon(m, GameRules{}));
    EXPECT_TRUE(matchWon(m, GameRules{.wins = 3}));
    EXPECT_FALSE(matchWon(m, GameRules{.wins = 7}));
    m.ourWins = 5;
    EXPECT_TRUE(matchWon(m, GameRules{}));
    m.ourWins   = 0;
    m.theirWins = 7;
    EXPECT_TRUE(matchWon(m, GameRules{.wins = 7}));
    m.theirWins = 1;
    EXPECT_TRUE(matchWon(m, GameRules{.wins = 1}));
}
