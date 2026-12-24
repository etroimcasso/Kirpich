// The two-answer question every dialog asks through, and the yes/no one - behavioral tests over its input
// (src/systems/yes_no_question.h) and where its answers stand. The rest of its picture is tested with the screens
// that ask.

#include <gtest/gtest.h>

#include <initializer_list>
#include <optional>
#include <string_view>
#include <utility>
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

// Where both answers act, going back is told apart from the left one; the yes/no question reads the two alike.
TEST(YesNoQuestion, GoingBackIsNeitherAnswer) {
    using sys::TwoChoiceResult;
    const auto ask = [](std::initializer_list<Action> as, sys::PointerState mouse, bool on) {
        sys::GameContext game;
        for (const Action a : as) game.joypad.pressed.set(retropp::actionId(a), true);
        game.joypad.pointer = mouse;
        bool       right    = on;
        const auto result   = sys::twoChoiceFrame(game, right);
        bool       yes      = on;
        EXPECT_EQ(sys::yesNoQuestionFrame(game, yes),
                  result == TwoChoiceResult::ASKING  ? QuestionResult::ASKING
                  : result == TwoChoiceResult::RIGHT ? QuestionResult::YES
                                                     : QuestionResult::NO);
        return result;
    };
    for (const bool on : {false, true}) {
        EXPECT_EQ(ask({Action::Confirm}, {}, on), on ? TwoChoiceResult::RIGHT : TwoChoiceResult::LEFT);
        EXPECT_EQ(ask({Action::Back}, {}, on), TwoChoiceResult::BACK);
        EXPECT_EQ(ask({}, {.cursor = {50, 90}, .onScreen = true, .clicked = true}, on), TwoChoiceResult::LEFT);
        EXPECT_EQ(ask({}, {.cursor = {110, 90}, .onScreen = true, .clicked = true}, on), TwoChoiceResult::RIGHT);
        EXPECT_EQ(ask({}, {.cursor = {110, 90}, .onScreen = true, .rightClicked = true}, on),
                  TwoChoiceResult::BACK);
        EXPECT_EQ(ask({}, {}, on), TwoChoiceResult::ASKING);
    }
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

// What the mouse is read against is where the picture puts the answers: every pixel of each word answers as it, for
// short answers and for the longest pair the game asks with.
TEST(YesNoQuestion, EachDrawnAnswerIsItsOwnUnderTheMouse) {
    for (const auto& [left, right] : {std::pair<std::string_view, std::string_view>{"no", "yes"},
                                      std::pair<std::string_view, std::string_view>{"title", "desktop"}}) {
        const auto  layer = kirpich::render::TwoChoiceQuestion("q", "", "", "", left, right, false, false, {}, 0);
        std::size_t seen  = 0;
        for (const retropp::Sprite& glyph : std::get<retropp::SpriteContent>(layer.content).sprites) {
            for (const int corner : {0, 7}) {
                const auto answer = sys::questionAnswerAt(glyph.x + corner, glyph.y + corner);
                ASSERT_TRUE(answer.has_value()) << glyph.x << "," << glyph.y;
                EXPECT_EQ(*answer, seen >= left.size());
            }
            ++seen;
        }
        EXPECT_EQ(seen, left.size() + right.size());
    }
}

// ── Stacked answers ─────────────────────────────────────────────────────────────────────────────

namespace {

sys::StackedChoiceResult pressStacked(sys::GameContext& game, bool& lower, std::initializer_list<Action> actions,
                                      sys::PointerState mouse = {}) {
    game.joypad.pressed = {};
    for (const Action a : actions) game.joypad.pressed.set(retropp::actionId(a), true);
    game.joypad.pointer = mouse;
    game.audioCues      = {};
    return sys::stackedChoiceFrame(game, lower);
}

}  // namespace

// Up and Down move between the two, an edge saying nothing; A and Start give the one the cursor is on; B goes back.
TEST(YesNoQuestion, StackedAnswersTakeUpAndDown) {
    sys::GameContext game;
    bool             lower = false;
    EXPECT_EQ(pressStacked(game, lower, {Action::MenuUp}), sys::StackedChoiceResult::ASKING);
    EXPECT_FALSE(lower);
    EXPECT_EQ(game.audioCues.square, SquareSfxId::NONE);
    EXPECT_EQ(pressStacked(game, lower, {Action::MenuDown}), sys::StackedChoiceResult::ASKING);
    EXPECT_TRUE(lower);
    EXPECT_EQ(game.audioCues.square, SquareSfxId::TINK);
    EXPECT_EQ(pressStacked(game, lower, {Action::MenuRight}), sys::StackedChoiceResult::ASKING) << "not its keys";
    EXPECT_TRUE(lower);
    EXPECT_EQ(pressStacked(game, lower, {Action::Confirm}), sys::StackedChoiceResult::LOWER);
    EXPECT_EQ(pressStacked(game, lower, {Action::MenuUp}), sys::StackedChoiceResult::ASKING);
    EXPECT_EQ(pressStacked(game, lower, {Action::Start}), sys::StackedChoiceResult::UPPER);
    EXPECT_EQ(pressStacked(game, lower, {Action::Back}), sys::StackedChoiceResult::BACK);
    EXPECT_EQ(pressStacked(game, lower, {}, {.cursor = {80, 20}, .onScreen = true, .rightClicked = true}),
              sys::StackedChoiceResult::BACK);
    EXPECT_EQ(pressStacked(game, lower, {}, {.cursor = {80, 106}, .onScreen = true, .clicked = true}),
              sys::StackedChoiceResult::LOWER);
    EXPECT_TRUE(lower);
}

// The answers one above the other, from one column, the cursor two cells before the one it is on; every pixel of
// each word answers as it under the mouse.
TEST(YesNoQuestion, StackedAnswersStandOneAboveTheOther) {
    const auto layer = kirpich::render::StackedChoiceQuestion("q", "", "", "", "icon editor", "icon library", true,
                                                              true, {}, 0);
    const auto sprites = std::get<retropp::SpriteContent>(layer.content).sprites;
    ASSERT_EQ(sprites.size(), 10u + 11u + 1u) << "a space draws nothing";
    std::size_t seen = 0;
    for (const retropp::Sprite& glyph : sprites) {
        if (seen == sprites.size() - 1) {
            EXPECT_EQ(glyph.x, 24) << "the cursor";
            EXPECT_EQ(glyph.y, 104);
            break;
        }
        const bool isLower = seen >= 10;
        EXPECT_EQ(glyph.y, isLower ? 104 : 88);
        EXPECT_GE(glyph.x, 40);
        for (const int corner : {0, 7}) {
            const auto answer = sys::stackedAnswerAt(glyph.x + corner, glyph.y + corner);
            ASSERT_TRUE(answer.has_value()) << glyph.x << "," << glyph.y;
            EXPECT_EQ(*answer, isLower);
        }
        ++seen;
    }
}
