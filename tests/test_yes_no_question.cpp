// The yes/no question every guarded action asks through - behavioral tests over its input
// (src/systems/yes_no_question.h). Its picture is tested with the screens that ask.

#include <gtest/gtest.h>

#include <initializer_list>

#include <kirpich/action.h>

#include "data/sfx.h"
#include "retropp/input.h"
#include "systems/game_context.h"
#include "systems/settings_screen.h"  // kScreenBlinkFrames
#include "systems/yes_no_question.h"

namespace {

namespace sys = kirpich::systems;
using kirpich::Action;
using kirpich::SquareSfxId;
using sys::QuestionResult;

QuestionResult press(sys::GameContext& game, bool& yes, std::initializer_list<Action> actions) {
    game.joypad.pressed = {};
    for (const Action a : actions) game.joypad.pressed.set(retropp::actionId(a), true);
    game.audioCues = {};
    return sys::yesNoQuestionFrame(game, yes);
}

}  // namespace

// Opening and closing are the same change of picture: the answer on "no", the cursor on, one cue.
TEST(YesNoQuestion, OpensAndClosesOnNo) {
    for (const auto change : {sys::openYesNoQuestion, sys::closeYesNoQuestion}) {
        sys::GameContext game;
        game.screens.cursorVisible = false;
        bool yes                   = true;
        change(game, yes);
        EXPECT_FALSE(yes);
        EXPECT_TRUE(game.screens.cursorVisible);
        EXPECT_EQ(game.flow.timer1, sys::kScreenBlinkFrames);
        EXPECT_EQ(game.audioCues.square, SquareSfxId::CHANGE_SCREEN);
    }
}

TEST(YesNoQuestion, LeftAndRightPickAndAnEdgeSaysNothing) {
    sys::GameContext game;
    bool             yes = false;
    EXPECT_EQ(press(game, yes, {Action::MenuLeft}), QuestionResult::ASKING);
    EXPECT_FALSE(yes);
    EXPECT_EQ(game.audioCues.square, SquareSfxId::NONE);
    EXPECT_EQ(press(game, yes, {Action::MenuRight}), QuestionResult::ASKING);
    EXPECT_TRUE(yes);
    EXPECT_EQ(game.audioCues.square, SquareSfxId::TINK);
    EXPECT_EQ(press(game, yes, {Action::MenuRight}), QuestionResult::ASKING);
    EXPECT_EQ(game.audioCues.square, SquareSfxId::NONE);
    EXPECT_EQ(press(game, yes, {Action::MenuLeft}), QuestionResult::ASKING);
    EXPECT_FALSE(yes);
}

TEST(YesNoQuestion, AAndStartAnswerAndBIsNo) {
    for (const bool answer : {false, true}) {
        for (const Action a : {Action::Confirm, Action::Start}) {
            sys::GameContext game;
            bool             yes = answer;
            EXPECT_EQ(press(game, yes, {a}), answer ? QuestionResult::YES : QuestionResult::NO);
            EXPECT_EQ(yes, answer) << "an answer leaves the cursor for the close to put back";
            EXPECT_EQ(game.audioCues.square, SquareSfxId::NONE);
        }
        sys::GameContext game;
        bool             yes = answer;
        EXPECT_EQ(press(game, yes, {Action::Back}), QuestionResult::NO);
    }
}

TEST(YesNoQuestion, NoPressKeepsAsking) {
    sys::GameContext game;
    bool             yes = true;
    EXPECT_EQ(press(game, yes, {}), QuestionResult::ASKING);
    EXPECT_EQ(press(game, yes, {Action::Select, Action::MenuUp}), QuestionResult::ASKING);
    EXPECT_TRUE(yes);
}
