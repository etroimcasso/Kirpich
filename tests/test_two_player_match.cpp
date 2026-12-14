// A whole two-player match, as the game plays it: two copies, each with its own dispatcher running the
// installed handlers, the frame's beats after each tick, and the cable between them - from the music
// screen through rounds ended by a scripted finish, the victory and defeat screens, the rematch loop,
// and the match won at four. Then what the match left in each copy's statistics.

#include <gtest/gtest.h>

#include <cstdint>
#include <functional>

#include <kirpich/action.h>
#include <kirpich/game_state.h>
#include <kirpich/music_type.h>
#include <kirpich/serial_role.h>

#include "retropp/input.h"
#include "systems/game_context.h"
#include "systems/game_state_dispatcher.h"
#include "systems/gameplay.h"
#include "systems/line_clear.h"
#include "systems/link_notice.h"
#include "systems/serial_link.h"
#include "systems/two_player_round.h"
#include "systems/two_player_setup.h"
#include "systems/two_player_victory.h"
#include "two_player_test_support.h"

namespace {

using kirpich::Action;
using kirpich::GameState;
using kirpich::SerialRole;
using kirpich::systems::GameContext;
namespace sys = kirpich::systems;
using namespace two_player_test;

// One copy: its game, its dispatcher with every handler a match reaches, and the buttons held.
struct Copy {
    GameContext                      game;
    sys::GameStateDispatcher         dispatcher;
    retropp::ActionSet               held;
    std::function<std::uint8_t()>    draw = standInDraw();

    explicit Copy(SerialRole role) {
        game.multiplayer.role          = role;
        game.multiplayer.isMultiplayer = true;
        game.link.linked               = true;
        game.flow.musicType            = kirpich::MusicType::MUSIC_A;
        game.flow.gameState            = GameState::INIT_2P_MUSIC_SELECTION;
        game.multiplayer.transferCompleted = 1;  // the handshake's transfer

        const sys::TwoPlayerWiring wiring{.draw = draw, .garbageFold = standInFold()};
        sys::installTwoPlayerSetupHandlers(dispatcher, wiring);
        sys::installTwoPlayerRoundHandler(dispatcher, wiring);
        sys::installTwoPlayerVictoryHandlers(dispatcher);
        sys::installGameplayHandlers(dispatcher, sys::GameplayWiring{.draw = draw});
        sys::installLinkNotice(dispatcher);
    }
};

struct Match {
    Copy master{SerialRole::MASTER};
    Copy slave{SerialRole::SLAVE};
};

// One frame on both copies: the dispatch, the link beat, the cable both ways, and the frame's last
// beats - the line-clear flash and the field wipe - as the host runs them.
void frame(Match& m) {
    for (Copy* c : {&m.master, &m.slave}) {
        c->dispatcher.tick(c->game, c->held);
        sys::linkBeat(c->game);
    }
    deliver(m.master.game, m.slave.game);
    deliver(m.slave.game, m.master.game);
    for (Copy* c : {&m.master, &m.slave}) {
        sys::animateLineClear(c->game, c->draw);
        sys::playingFieldWipeTick(c->game, c->draw);
    }
}

// Run frames until `done` holds, at most `limit` of them. Answers whether it held.
bool runUntil(Match& m, const std::function<bool()>& done, int limit = 4000) {
    for (int i = 0; i < limit; ++i) {
        if (done()) return true;
        frame(m);
    }
    return done();
}

// The master presses and lets go of a button over two frames.
void masterPresses(Match& m, Action action) {
    m.master.held.set(retropp::actionId(action), true);
    frame(m);
    m.master.held = retropp::ActionSet{};
    frame(m);
}

bool bothIn(const Match& m, GameState state) {
    return m.master.game.flow.gameState == state && m.slave.game.flow.gameState == state;
}

bool onResultScreen(const GameContext& g) {
    return g.flow.gameState == GameState::TWO_PLAYER_VICTORY ||
           g.flow.gameState == GameState::TWO_PLAYER_DEFEAT;
}

// From the music screen to the first round's play.
void toFirstRound(Match& m) {
    ASSERT_TRUE(runUntil(m, [&m] { return bothIn(m, GameState::SELECT_2P_MUSIC); }));
    masterPresses(m, Action::Start);
    ASSERT_TRUE(runUntil(m, [&m] { return bothIn(m, GameState::SELECT_2P_HEIGHT); }));
    masterPresses(m, Action::Start);
    ASSERT_TRUE(runUntil(m, [&m] { return bothIn(m, GameState::TWO_PLAYER_GAME); }));
}

// One round, finished by `winner` clearing its lines, played to the result screens and - below a
// match won - on into the next round's play.
void playRound(Match& m, Copy& winner) {
    winner.game.multiplayer.linesGoalReached = true;
    ASSERT_TRUE(runUntil(m, [&m] { return onResultScreen(m.master.game) && onResultScreen(m.slave.game); }));
    const bool won = m.master.game.multiplayer.ourWins == sys::kMatchWonTally ||
                     m.master.game.multiplayer.theirWins == sys::kMatchWonTally;
    if (!won) {
        masterPresses(m, Action::Start);
        ASSERT_TRUE(runUntil(m, [&m] { return bothIn(m, GameState::TWO_PLAYER_GAME); }));
    }
}

}  // namespace

// The master wins four rounds to one: the tallies climb on both copies, the rematch keeps the match
// going until the fourth win is shown as five, and then a new match starts from the height screen.
TEST(TwoPlayerMatch, AWholeMatchIsPlayedToItsEnd) {
    Match m;
    toFirstRound(m);
    EXPECT_TRUE(m.master.game.stats.round.active);
    EXPECT_TRUE(m.slave.game.stats.round.active);

    playRound(m, m.master);
    EXPECT_EQ(m.master.game.multiplayer.ourWins, 1);
    EXPECT_EQ(m.slave.game.multiplayer.theirWins, 1);
    EXPECT_TRUE(m.master.game.multiplayer.subsequentRound == false);  // cleared by the round start

    playRound(m, m.slave);
    EXPECT_EQ(m.master.game.multiplayer.theirWins, 1);
    EXPECT_EQ(m.slave.game.multiplayer.ourWins, 1);

    playRound(m, m.master);
    playRound(m, m.master);
    playRound(m, m.master);
    EXPECT_EQ(m.master.game.multiplayer.ourWins, 5) << "four wins, shown as five";
    EXPECT_EQ(m.slave.game.multiplayer.theirWins, 5);
    EXPECT_EQ(m.master.game.flow.gameState, GameState::TWO_PLAYER_VICTORY);
    EXPECT_EQ(m.slave.game.flow.gameState, GameState::TWO_PLAYER_DEFEAT);

    // The won match's screen leaves by itself when its beats run out, and a new match starts.
    ASSERT_TRUE(runUntil(m, [&m] { return bothIn(m, GameState::SELECT_2P_HEIGHT); }));
    EXPECT_EQ(m.master.game.multiplayer.ourWins, 0);
    EXPECT_EQ(m.slave.game.multiplayer.theirWins, 0);
}

// What the match left in the statistics, on both copies.
TEST(TwoPlayerMatch, TheMatchIsRecordedOnBothCopies) {
    Match m;
    toFirstRound(m);
    playRound(m, m.master);
    playRound(m, m.slave);
    playRound(m, m.master);
    playRound(m, m.master);
    playRound(m, m.master);
    ASSERT_TRUE(runUntil(m, [&m] { return bothIn(m, GameState::SELECT_2P_HEIGHT); }));

    const kirpich::TwoPlayerSlice& master = m.master.game.stats.twoPlayer[0];
    EXPECT_EQ(master.play.rounds, 5u);
    EXPECT_EQ(master.match.roundsWon, 4u);
    EXPECT_EQ(master.match.wonByLines, 4u);
    EXPECT_EQ(master.match.roundsLost, 1u);
    EXPECT_EQ(master.match.lostByLines, 1u);
    EXPECT_EQ(master.match.roundsAsMario, 5u);
    EXPECT_EQ(master.match.matches, 1u);
    EXPECT_EQ(master.match.matchesWon, 1u);
    EXPECT_EQ(master.match.longestMatchRounds, 5u);

    const kirpich::TwoPlayerSlice& slave = m.slave.game.stats.twoPlayer[0];
    EXPECT_EQ(slave.play.rounds, 5u);
    EXPECT_EQ(slave.match.roundsWon, 1u);
    EXPECT_EQ(slave.match.roundsLost, 4u);
    EXPECT_EQ(slave.match.roundsAsLuigi, 5u);
    EXPECT_EQ(slave.match.matchesLost, 1u);
    EXPECT_FALSE(m.slave.game.stats.match.active);
}

// A round both copies finish in the same exchange raises neither tally and counts as drawn on both.
TEST(TwoPlayerMatch, ADrawnRoundCountsForNobody) {
    Match m;
    toFirstRound(m);
    m.master.game.multiplayer.linesGoalReached = true;
    m.slave.game.multiplayer.linesGoalReached  = true;
    ASSERT_TRUE(runUntil(m, [&m] { return onResultScreen(m.master.game) && onResultScreen(m.slave.game); }));
    EXPECT_EQ(m.master.game.multiplayer.ourWins, 0);
    EXPECT_EQ(m.master.game.multiplayer.theirWins, 0);
    EXPECT_EQ(m.slave.game.multiplayer.ourWins, 0);
    EXPECT_EQ(m.slave.game.multiplayer.theirWins, 0);
    EXPECT_EQ(m.master.game.stats.twoPlayer[0].match.roundsDrawn, 1u);
    EXPECT_EQ(m.slave.game.stats.twoPlayer[0].match.roundsDrawn, 1u);
}

// The loser's top-out curtain runs through the game-over handlers and leaves no achievement check
// pending: a two-player round arms no achievement round.
TEST(TwoPlayerMatch, ALostRoundRaisesNoAchievementCheck) {
    Match m;
    toFirstRound(m);
    m.master.game.multiplayer.linesGoalReached = true;
    ASSERT_TRUE(runUntil(m, [&m] { return m.slave.game.flow.gameState == GameState::GAME_OVER_CURTAIN; }));
    EXPECT_FALSE(m.slave.game.achievements.round.active);
    EXPECT_FALSE(m.slave.game.achievements.round.pendingEval);
}

// The other copy leaving mid-match abandons the match and raises the notice.
TEST(TwoPlayerMatch, APeerLeavingAbandonsTheMatch) {
    Match m;
    toFirstRound(m);
    playRound(m, m.master);
    sys::peerLeft(m.slave.game);
    EXPECT_EQ(m.slave.game.flow.gameState, GameState::LINK_DROPPED);
    EXPECT_EQ(m.slave.game.stats.twoPlayer[0].match.matchesAbandoned, 1u);
    EXPECT_EQ(m.slave.game.stats.twoPlayer[0].match.matches, 1u);
    EXPECT_EQ(m.slave.game.stats.twoPlayer[0].play.rounds, 2u) << "the round in play closed too";
}

// The master's heart rule reaches the slave, so both copies play at one gravity.
TEST(TwoPlayerMatch, TheMastersHeartRuleGovernsBoth) {
    Match m;
    m.master.game.flow.heartMode = 1;
    toFirstRound(m);
    EXPECT_EQ(m.master.game.flow.twoPlayerHeart, 1);
    EXPECT_EQ(m.slave.game.flow.twoPlayerHeart, 1);
    EXPECT_EQ(m.slave.game.flow.framesPerDrop, m.master.game.flow.framesPerDrop);
    EXPECT_TRUE(m.slave.game.stats.match.heart);
}
