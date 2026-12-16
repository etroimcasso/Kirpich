// The yes/no question every guarded action asks through - behavioral tests over its input
// (src/systems/yes_no_question.h). Its picture is tested with the screens that ask.

#include <gtest/gtest.h>

#include <initializer_list>
#include <optional>
#include <string_view>
#include <variant>

#include <kirpich/action.h>

#include "data/sfx.h"
#include "render/components/yes_no_question.h"
#include "render/tile_atlas.h"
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

// Moving onto an answer puts the cursor on it and a click gives it; the right button is B. A still mouse leaves the
// cursor to the pad, and one off the answers does nothing.
TEST(YesNoQuestion, TheMouseAnswers) {
    sys::GameContext game;
    bool             yes   = false;
    const auto       mouse = [&](int x, int y, bool moved, bool clicked = false, bool right = false) {
        game.joypad.pointer = {.cursor = {x, y}, .onScreen = true, .moved = moved, .clicked = clicked,
                               .rightClicked = right};
        return press(game, yes, {});
    };
    EXPECT_EQ(mouse(100, 90, true), QuestionResult::ASKING);
    EXPECT_TRUE(yes);
    EXPECT_EQ(game.audioCues.square, SquareSfxId::NONE);
    press(game, yes, {Action::MenuLeft});
    EXPECT_EQ(mouse(100, 90, false), QuestionResult::ASKING);
    EXPECT_FALSE(yes) << "a still mouse";
    EXPECT_EQ(mouse(100, 90, false, true), QuestionResult::YES);
    EXPECT_EQ(mouse(50, 90, false, true), QuestionResult::NO);
    EXPECT_FALSE(yes);
    EXPECT_EQ(mouse(100, 40, true, true), QuestionResult::ASKING) << "on the question's words";
    EXPECT_FALSE(yes);
    EXPECT_EQ(mouse(100, 40, false, false, true), QuestionResult::NO);

    yes                          = true;
    game.joypad.pointer          = {.cursor = {50, 90}, .moved = true, .clicked = true, .rightClicked = true};
    EXPECT_EQ(press(game, yes, {}), QuestionResult::ASKING) << "off the screen";
    EXPECT_TRUE(yes);
}

// What the mouse is read against is where the picture puts the answers: every pixel of each word answers as it.
TEST(YesNoQuestion, EachDrawnAnswerIsItsOwnUnderTheMouse) {
    const auto layer = kirpich::render::YesNoQuestion("q", "", "", "", false, false, {}, 0);
    int        seen  = 0;
    for (const retropp::Sprite& glyph : std::get<retropp::SpriteContent>(layer.content).sprites) {
        for (const int corner : {0, 7}) {
            const auto answer = sys::questionAnswerAt(glyph.x + corner, glyph.y + corner);
            ASSERT_TRUE(answer.has_value()) << glyph.x << "," << glyph.y;
            EXPECT_EQ(*answer, glyph.x >= 80);
        }
        ++seen;
    }
    EXPECT_EQ(seen, 5) << "n o y e s";
}
