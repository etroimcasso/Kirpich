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

#include "data/misc.h"
#include "data/tilemaps.h"
#include "render/screens/room/room_screens.h"
#include "render/two_player_names.h"
#include "retropp/input.h"
#include "state/player_profile.h"
#include "systems/game_context.h"
#include "systems/game_state_dispatcher.h"
#include "systems/gameplay.h"
#include "systems/line_clear.h"
#include "systems/opponent_field.h"
#include "systems/picture.h"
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

    // `profile` is this copy's player; without one they are MARIO or LUIGI.
    explicit Copy(SerialRole role, const kirpich::PlayerProfile* profile = nullptr) {
        game.multiplayer.role          = role;
        game.multiplayer.isMultiplayer = true;
        game.link.linked               = true;
        game.flow.musicType            = kirpich::MusicType::MUSIC_A;
        game.flow.gameState            = GameState::INIT_2P_MUSIC_SELECTION;
        game.multiplayer.transferCompleted = 1;  // the handshake's transfer

        const sys::TwoPlayerWiring wiring{.draw = draw, .garbageFold = standInFold(), .profile = profile};
        sys::installTwoPlayerSetupHandlers(dispatcher, wiring);
        sys::installTwoPlayerRoundHandler(dispatcher, wiring);
        sys::installTwoPlayerVictoryHandlers(dispatcher, profile);
        sys::installGameplayHandlers(dispatcher, sys::GameplayWiring{.draw = draw});
        sys::installLinkNotice(dispatcher);
        sys::installRoomScreens(dispatcher, {}, {});
    }
};

// The two-player table's rule sets, by the rules a round was played under.
constexpr std::size_t kNoRules   = kirpich::twoPlayerRuleSet(false, {});
constexpr std::size_t kGhostRule = kirpich::twoPlayerRuleSet(false, {.ghost = true});

struct Match {
    Copy master{SerialRole::MASTER};
    Copy slave{SerialRole::SLAVE};

    Match() = default;
    // Two players with profiles, each copy holding the other's as the link leaves it.
    Match(const kirpich::PlayerProfile& masters, const kirpich::PlayerProfile& slaves)
        : master{SerialRole::MASTER, &masters}, slave{SerialRole::SLAVE, &slaves} {
        master.game.link.opponentProfile = kirpich::linkedProfile(slaves, {}, true);
        slave.game.link.opponentProfile  = kirpich::linkedProfile(masters, {}, true);
    }
};

// One frame on both copies: the dispatch, the link beat, the cable both ways, and the frame's last
// beats - the line-clear flash and the field wipe - as the host runs them.
void frame(Match& m) {
    for (Copy* c : {&m.master, &m.slave}) {
        sys::twoPlayerPauseBeat(c->game);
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

// From a won match's screens through the end-of-match screen, where the master's Start starts the next match,
// to the height screen on both copies.
void toNextMatch(Match& m) {
    ASSERT_TRUE(runUntil(m, [&m] { return bothIn(m, GameState::ROOM_RESULT); }));
    masterPresses(m, Action::Start);
    ASSERT_TRUE(runUntil(m, [&m] { return bothIn(m, GameState::SELECT_2P_HEIGHT); }));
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
    const bool won = sys::matchWon(m.master.game.multiplayer, m.master.game.flow.twoPlayerRules);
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

    // The won match's screen leaves by itself when its beats run out, for the end-of-match screen; the
    // master's Start there starts a new match.
    ASSERT_NO_FATAL_FAILURE(toNextMatch(m));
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
    ASSERT_NO_FATAL_FAILURE(toNextMatch(m));

    const kirpich::TwoPlayerSlice& master = m.master.game.stats.twoPlayer[kNoRules][0];
    EXPECT_EQ(master.play.rounds, 5u);
    EXPECT_EQ(master.match.roundsWon, 4u);
    EXPECT_EQ(master.match.wonByLines, 4u);
    EXPECT_EQ(master.match.roundsLost, 1u);
    EXPECT_EQ(master.match.lostByLines, 1u);
    EXPECT_EQ(master.match.roundsAsMario, 5u);
    EXPECT_EQ(master.match.matches, 1u);
    EXPECT_EQ(master.match.matchesWon, 1u);
    EXPECT_EQ(master.match.longestMatchRounds, 5u);

    const kirpich::TwoPlayerSlice& slave = m.slave.game.stats.twoPlayer[kNoRules][0];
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
    EXPECT_EQ(m.master.game.stats.twoPlayer[kNoRules][0].match.roundsDrawn, 1u);
    EXPECT_EQ(m.slave.game.stats.twoPlayer[kNoRules][0].match.roundsDrawn, 1u);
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
    EXPECT_EQ(m.slave.game.stats.twoPlayer[kNoRules][0].match.matchesAbandoned, 1u);
    EXPECT_EQ(m.slave.game.stats.twoPlayer[kNoRules][0].match.matches, 1u);
    EXPECT_EQ(m.slave.game.stats.twoPlayer[kNoRules][0].play.rounds, 2u) << "the round in play closed too";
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

// The host's ghost rule governs both copies, in the first round and the one after it, over whatever the
// other copy held.
TEST(TwoPlayerMatch, TheHostsGhostRuleGovernsBoth) {
    for (const bool ghost : {true, false}) {
        Match m;
        m.master.game.flow.twoPlayerRules.ghost = ghost;
        m.slave.game.flow.twoPlayerRules.ghost  = !ghost;
        toFirstRound(m);
        EXPECT_EQ(m.master.game.flow.twoPlayerRules.ghost, ghost);
        EXPECT_EQ(m.slave.game.flow.twoPlayerRules.ghost, ghost);
        playRound(m, m.master);
        EXPECT_EQ(m.slave.game.flow.twoPlayerRules.ghost, ghost) << "the round after";
    }
}

// A match hosted with the ghost piece is filed under that rule on both copies, round after round, and
// nothing of it reaches the rounds played without a rule.
TEST(TwoPlayerMatch, AGhostMatchIsFiledUnderItsRuleOnBothCopies) {
    Match m;
    m.master.game.flow.twoPlayerRules.ghost = true;
    toFirstRound(m);
    playRound(m, m.master);
    playRound(m, m.slave);
    playRound(m, m.master);
    playRound(m, m.master);
    playRound(m, m.master);
    ASSERT_NO_FATAL_FAILURE(toNextMatch(m));

    for (const Copy* c : {&m.master, &m.slave}) {
        const auto& table = c->game.stats.twoPlayer;
        EXPECT_EQ(table[kGhostRule][0].play.rounds, 5u);
        EXPECT_EQ(table[kGhostRule][0].match.roundsWon + table[kGhostRule][0].match.roundsLost, 5u);
        EXPECT_EQ(table[kGhostRule][0].match.matches, 1u);
        EXPECT_EQ(table[kGhostRule][0].match.longestMatchRounds, 5u);
        for (const kirpich::TwoPlayerSlice& slice : table[kNoRules]) {
            EXPECT_EQ(slice, kirpich::TwoPlayerSlice{});
        }
    }
}

// Frame by frame through two rounds and the screens between them, the round is called on screen exactly
// while the displayed map holds its frame. The game state alone does not say so: it names the handler
// the next frame runs, a frame early at the round's start and for the final board's hold at its end.
TEST(TwoPlayerMatch, TheRoundIsOnScreenExactlyWhileTheMapHoldsIt) {
    Match m;
    int   roundFrames = 0;
    int   otherFrames = 0;
    const auto check = [&] {
        for (const GameContext* g : {&m.master.game, &m.slave.game}) {
            bool framed = true;
            for (std::size_t row = 0; row < 18; ++row) {
                framed = framed &&
                         g->display.map[row][1] == kirpich::kMultiplayerGameplayTilemap[row][1] &&
                         g->display.map[row][12] == kirpich::kMultiplayerGameplayTilemap[row][12];
            }
            ASSERT_EQ(sys::twoPlayerRoundOnScreen(*g), framed)
                << "in state " << static_cast<int>(g->flow.gameState);
            ASSERT_EQ(sys::pictureFor(*g), sys::Picture::TWO_PLAYER);
            ++(framed ? roundFrames : otherFrames);
        }
    };
    const auto runChecked = [&](const std::function<bool()>& done) {
        for (int i = 0; i < 4000 && !done(); ++i) {
            frame(m);
            ASSERT_NO_FATAL_FAILURE(check());
        }
        ASSERT_TRUE(done());
    };
    const auto press = [&](Action action) {
        m.master.held.set(retropp::actionId(action), true);
        frame(m);
        ASSERT_NO_FATAL_FAILURE(check());
        m.master.held = retropp::ActionSet{};
        frame(m);
        ASSERT_NO_FATAL_FAILURE(check());
    };

    ASSERT_NO_FATAL_FAILURE(runChecked([&] { return bothIn(m, GameState::SELECT_2P_MUSIC); }));
    ASSERT_NO_FATAL_FAILURE(press(Action::Start));
    ASSERT_NO_FATAL_FAILURE(runChecked([&] { return bothIn(m, GameState::SELECT_2P_HEIGHT); }));
    ASSERT_NO_FATAL_FAILURE(press(Action::Start));
    for (int round = 0; round < 2; ++round) {
        ASSERT_NO_FATAL_FAILURE(runChecked([&] { return bothIn(m, GameState::TWO_PLAYER_GAME); }));
        (round == 0 ? m.master : m.slave).game.multiplayer.linesGoalReached = true;
        ASSERT_NO_FATAL_FAILURE(runChecked(
            [&] { return onResultScreen(m.master.game) && onResultScreen(m.slave.game); }));
        ASSERT_NO_FATAL_FAILURE(press(Action::Start));
    }
    EXPECT_GT(roundFrames, 0);
    EXPECT_GT(otherFrames, 0);
}

// Each copy holds the other's field as it stands through the round, wherever its piece has fallen to,
// and an empty one on the screens before and after it.
TEST(TwoPlayerMatch, EachCopySeesTheOthersFieldDuringTheRound) {
    Match m;
    GameContext& master = m.master.game;
    GameContext& slave  = m.slave.game;
    const kirpich::FieldFrame empty{};

    ASSERT_TRUE(runUntil(m, [&m] { return bothIn(m, GameState::SELECT_2P_MUSIC); }));
    masterPresses(m, Action::Start);
    ASSERT_TRUE(runUntil(m, [&m] { return bothIn(m, GameState::SELECT_2P_HEIGHT); }));
    EXPECT_EQ(master.link.opponent, empty);
    EXPECT_EQ(slave.link.opponent, empty);

    masterPresses(m, Action::Start);
    ASSERT_TRUE(runUntil(m, [&] {
        return bothIn(m, GameState::TWO_PLAYER_GAME) && master.flow.wipeCounter == 0 &&
               slave.flow.wipeCounter == 0;
    }));
    const kirpich::FieldFrame atStart = slave.link.opponent;
    for (int i = 0; i < 120; ++i) {
        frame(m);
        ASSERT_EQ(slave.link.opponent, sys::fieldFrame(master)) << "frame " << i;
        ASSERT_EQ(master.link.opponent, sys::fieldFrame(slave)) << "frame " << i;
    }
    EXPECT_NE(slave.link.opponent, atStart) << "the master's piece has fallen";

    master.multiplayer.linesGoalReached = true;
    ASSERT_TRUE(runUntil(m, [&] { return onResultScreen(master) && onResultScreen(slave); }));
    frame(m);
    EXPECT_EQ(master.link.opponent, empty);
    EXPECT_EQ(slave.link.opponent, empty);
}

// Either copy pauses the round for both, and only that copy can let it go: the other's Start does
// nothing. The round then runs on both again.
TEST(TwoPlayerMatch, EitherCopyPausesAndOnlyThatCopyUnpauses) {
    for (const bool masterPauses : {true, false}) {
        SCOPED_TRACE(masterPauses ? "the master paused" : "the slave paused");
        Match m;
        toFirstRound(m);
        Copy& holder = masterPauses ? m.master : m.slave;
        Copy& other  = masterPauses ? m.slave : m.master;
        const auto start = [&m](Copy& who) {
            who.held.set(retropp::actionId(Action::Start), true);
            frame(m);
            who.held = retropp::ActionSet{};
            frame(m);
            frame(m);
        };

        start(holder);
        ASSERT_TRUE(holder.game.flow.paused);
        ASSERT_TRUE(other.game.flow.paused);
        start(other);
        EXPECT_TRUE(holder.game.flow.paused);
        EXPECT_TRUE(other.game.flow.paused);
        start(holder);
        EXPECT_FALSE(holder.game.flow.paused);
        EXPECT_FALSE(other.game.flow.paused);

        // And the other way round, in the same round.
        start(other);
        EXPECT_TRUE(holder.game.flow.paused);
        EXPECT_TRUE(other.game.link.pausedHere);
        start(other);
        EXPECT_FALSE(holder.game.flow.paused);
        EXPECT_FALSE(other.game.flow.paused);

        playRound(m, m.master);
        EXPECT_EQ(m.master.game.multiplayer.ourWins, 1) << "the round is played on to its end";
    }
}

// Both pressing Start on one frame leaves one copy holding the pause, the master, and both run again
// when it lets go.
TEST(TwoPlayerMatch, BothPausingAtOnceLeavesTheMasterHolding) {
    Match m;
    toFirstRound(m);
    for (Copy* c : {&m.master, &m.slave}) c->held.set(retropp::actionId(Action::Start), true);
    frame(m);
    for (Copy* c : {&m.master, &m.slave}) c->held = retropp::ActionSet{};
    frame(m);
    frame(m);
    EXPECT_TRUE(m.master.game.link.pausedHere);
    EXPECT_FALSE(m.slave.game.link.pausedHere);
    EXPECT_TRUE(m.slave.game.flow.paused);

    masterPresses(m, Action::Start);
    frame(m);
    EXPECT_FALSE(m.master.game.flow.paused);
    EXPECT_FALSE(m.slave.game.flow.paused);
}

// The round ending on one copy as the other pauses: the copy that paused learns how it ended when it
// lets the pause go, and both reach the result screens.
TEST(TwoPlayerMatch, ARoundThatEndsAsTheOtherCopyPausesStillEnds) {
    for (const bool masterPauses : {true, false}) {
        SCOPED_TRACE(masterPauses ? "the master paused" : "the slave paused");
        Match m;
        toFirstRound(m);
        Copy& holder = masterPauses ? m.master : m.slave;
        Copy& other  = masterPauses ? m.slave : m.master;
        holder.held.set(retropp::actionId(Action::Start), true);
        other.game.multiplayer.linesGoalReached = true;
        frame(m);
        holder.held = retropp::ActionSet{};
        for (int i = 0; i < 200; ++i) frame(m);
        ASSERT_TRUE(holder.game.flow.paused);
        ASSERT_EQ(other.game.flow.gameState, GameState::TWO_PLAYER_END_JINGLE);

        holder.held.set(retropp::actionId(Action::Start), true);
        frame(m);
        holder.held = retropp::ActionSet{};
        ASSERT_TRUE(runUntil(
            m, [&m] { return onResultScreen(m.master.game) && onResultScreen(m.slave.game); }));
        EXPECT_EQ(other.game.multiplayer.ourWins, 1);
        EXPECT_EQ(holder.game.multiplayer.theirWins, 1);
    }
}

// Two players with usernames through a match: the height screen names them, each result screen leaves both
// plates to them, and the height screen of the next match names them again, on both copies.
TEST(TwoPlayerMatch, TheUsernamesAreOnTheScreensOfBothCopies) {
    const kirpich::PlayerProfile eric   = ownProfile("eric", true);
    const kirpich::PlayerProfile blocky = ownProfile("blockman", false);
    Match m{eric, blocky};
    const auto expectHeightScreen = [&m] {
        for (const GameContext* g : {&m.master.game, &m.slave.game}) {
            EXPECT_EQ(mapText(*g, 9, 3, 4), "eric");
            EXPECT_EQ(mapText(*g, 16, 2, 8), "blockman");
            EXPECT_EQ(mapText(*g, 2, 2, 16), "eric vs.blockman");
        }
    };
    ASSERT_TRUE(runUntil(m, [&m] { return bothIn(m, GameState::SELECT_2P_MUSIC); }));
    masterPresses(m, Action::Start);
    ASSERT_TRUE(runUntil(m, [&m] { return bothIn(m, GameState::SELECT_2P_HEIGHT); }));
    expectHeightScreen();
    masterPresses(m, Action::Start);
    ASSERT_TRUE(runUntil(m, [&m] { return bothIn(m, GameState::TWO_PLAYER_GAME); }));

    for (int round = 0; round < 4; ++round) {
        playRound(m, m.master);
    }
    ASSERT_TRUE(onResultScreen(m.master.game) && onResultScreen(m.slave.game));
    for (const GameContext* g : {&m.master.game, &m.slave.game}) {
        for (std::size_t col = 1; col <= 5; ++col) {
            EXPECT_EQ(g->display.map[2][col], 0x2F);
            EXPECT_EQ(g->display.map[16][col], 0x2F);
        }
        EXPECT_EQ(g->display.map[5][9], kirpich::kMarioWinsText[5]) << "WINS! after four letters";
        EXPECT_EQ(g->display.map[5][10], kirpich::kMarioWinsText[6]);
    }

    ASSERT_NO_FATAL_FAILURE(toNextMatch(m));
    expectHeightScreen();
}

// Frame by frame through two rounds, the frame is told to draw an icon exactly while the game has a face
// standing in the box: an icon comes and goes with the face it replaces.
TEST(TwoPlayerMatch, AnIconIsShownExactlyWhileAFaceWouldBe) {
    Match m;
    int   heightFrames = 0;
    int   roundFrames  = 0;
    const auto check = [&] {
        for (const GameContext* g : {&m.master.game, &m.slave.game}) {
            const bool heightFaces = kirpich::render::twoPlayerHeightFacesShown(*g);
            const bool roundFace   = sys::twoPlayerRoundOnScreen(*g);
            ASSERT_EQ(heightFaces || roundFace, g->engine.oam[32].y != 0)
                << "in state " << static_cast<int>(g->flow.gameState);
            heightFrames += heightFaces ? 1 : 0;
            roundFrames += roundFace ? 1 : 0;
        }
    };
    const auto runChecked = [&](const std::function<bool()>& done) {
        for (int i = 0; i < 4000 && !done(); ++i) {
            frame(m);
            ASSERT_NO_FATAL_FAILURE(check());
        }
        ASSERT_TRUE(done());
    };
    const auto press = [&](Action action) {
        for (const bool down : {true, false}) {
            m.master.held = retropp::ActionSet{};
            m.master.held.set(retropp::actionId(action), down);
            frame(m);
            ASSERT_NO_FATAL_FAILURE(check());
        }
    };
    ASSERT_NO_FATAL_FAILURE(runChecked([&] { return bothIn(m, GameState::SELECT_2P_MUSIC); }));
    ASSERT_NO_FATAL_FAILURE(press(Action::Start));
    ASSERT_NO_FATAL_FAILURE(runChecked([&] { return bothIn(m, GameState::SELECT_2P_HEIGHT); }));
    ASSERT_NO_FATAL_FAILURE(press(Action::Start));
    for (int round = 0; round < 2; ++round) {
        ASSERT_NO_FATAL_FAILURE(runChecked([&] { return bothIn(m, GameState::TWO_PLAYER_GAME); }));
        (round == 0 ? m.master : m.slave).game.multiplayer.linesGoalReached = true;
        ASSERT_NO_FATAL_FAILURE(runChecked(
            [&] { return onResultScreen(m.master.game) && onResultScreen(m.slave.game); }));
        ASSERT_NO_FATAL_FAILURE(press(Action::Start));
    }
    EXPECT_GT(heightFrames, 0);
    EXPECT_GT(roundFrames, 0);
}

// A room's next match, from the end-of-match screen through the handshake, both copies on the music screen and
// on to the height screen with the master going through the music screen at once.
TEST(TwoPlayerMatch, ARoomsNextMatchGoesThroughTheMusicScreen) {
    Match m;
    for (Copy* c : {&m.master, &m.slave}) {
        c->game.room.inRoom              = true;
        c->game.room.roster              = {kirpich::LinkedProfile{}, kirpich::LinkedProfile{}};
        c->game.flow.twoPlayerRules.wins = 1;
    }
    m.master.game.room.hosting = true;
    m.slave.game.room.ownSeat  = 1;
    toFirstRound(m);
    playRound(m, m.master);
    ASSERT_TRUE(runUntil(m, [&m] { return bothIn(m, GameState::ROOM_RESULT); }))
        << "master " << int(m.master.game.flow.gameState) << " slave " << int(m.slave.game.flow.gameState);
    for (int i = 0; i < 5; ++i) frame(m);
    m.master.game.room.matchStart = kirpich::RoomMatchStart{.opponentSeat = 1, .clocks = true};
    m.slave.game.room.matchStart  = kirpich::RoomMatchStart{.opponentSeat = 0, .clocks = false};
    ASSERT_TRUE(runUntil(m, [&m] { return bothIn(m, GameState::SELECT_2P_MUSIC); }, 400))
        << int(m.master.game.flow.gameState) << " " << int(m.slave.game.flow.gameState);
    masterPresses(m, Action::Start);
    const bool through = runUntil(m, [&m] { return bothIn(m, GameState::SELECT_2P_HEIGHT); }, 400);
    EXPECT_TRUE(through) << "master " << int(m.master.game.flow.gameState) << " slave "
                         << int(m.slave.game.flow.gameState) << " slave protocol "
                         << int(m.slave.game.multiplayer.protocolState) << " slave rx "
                         << int(m.slave.game.multiplayer.rx);
}

// The same with the cable's bytes arriving `delay` frames late, as over a network.
TEST(TwoPlayerMatch, ARoomsNextMatchGoesThroughTheMusicScreenLate) {
    for (const int delay : {1, 2, 3, 5}) {
        Match m;
        for (Copy* c : {&m.master, &m.slave}) {
            c->game.room.inRoom              = true;
            c->game.room.roster              = {kirpich::LinkedProfile{}, kirpich::LinkedProfile{}};
            c->game.flow.twoPlayerRules.wins = 1;
        }
        m.master.game.room.hosting = true;
        m.slave.game.room.ownSeat  = 1;
        toFirstRound(m);
        playRound(m, m.master);
        ASSERT_TRUE(runUntil(m, [&m] { return bothIn(m, GameState::ROOM_RESULT); }));
        for (int i = 0; i < 5; ++i) frame(m);
        m.master.game.room.matchStart = kirpich::RoomMatchStart{.opponentSeat = 1, .clocks = true};
        m.slave.game.room.matchStart  = kirpich::RoomMatchStart{.opponentSeat = 0, .clocks = false};

        struct InFlight { int due; kirpich::LinkByte byte; };
        std::vector<InFlight> toSlave, toMaster;
        int now = 0;
        bool pressedStart = false;
        const auto tick = [&] {
            for (Copy* c : {&m.master, &m.slave}) {
                c->dispatcher.tick(c->game, c->held);
                sys::linkBeat(c->game);
            }
            for (const kirpich::LinkByte& b : m.master.game.link.outgoing) toSlave.push_back({now + delay, b});
            for (const kirpich::LinkByte& b : m.slave.game.link.outgoing) toMaster.push_back({now + delay, b});
            m.master.game.link.outgoing = {};
            m.slave.game.link.outgoing  = {};
            ++now;
            const auto land = [now](std::vector<InFlight>& q, GameContext& to) {
                while (!q.empty() && q.front().due <= now) {
                    const kirpich::LinkByte b = q.front().byte;
                    q.erase(q.begin());
                    if (b.kind == kirpich::LinkByteKind::CLOCK) sys::onClockArrived(to, b.byte);
                    else sys::onShiftArrived(to, b.byte);
                }
            };
            land(toSlave, m.slave.game);
            land(toMaster, m.master.game);
            if (!pressedStart && m.master.game.flow.gameState == GameState::SELECT_2P_MUSIC) {
                m.master.held.set(retropp::actionId(Action::Start), true);
                pressedStart = true;
            } else {
                m.master.held = retropp::ActionSet{};
            }
        };
        bool through = false;
        for (int i = 0; i < 600 && !through; ++i) {
            tick();
            through = m.master.game.flow.gameState == GameState::SELECT_2P_HEIGHT &&
                      m.slave.game.flow.gameState == GameState::SELECT_2P_HEIGHT;
        }
        EXPECT_TRUE(through) << "delay " << delay << ": master " << int(m.master.game.flow.gameState) << " slave "
                             << int(m.slave.game.flow.gameState);
    }
}
