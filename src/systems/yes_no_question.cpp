#include "systems/yes_no_question.h"

#include <kirpich/action.h>

#include "data/sfx.h"       // SquareSfxId
#include "retropp/input.h"  // actionId
#include "systems/game_context.h"
#include "systems/input.h"            // PointerState
#include "systems/settings_screen.h"  // kScreenBlinkFrames

namespace kirpich::systems {

namespace {

bool pressed(const GameContext& game, Action action) {
    return game.joypad.pressed.test(retropp::actionId(action));
}

// What opening and closing share: the answer back on "no", and the next picture opening with its cursor on.
void changePicture(GameContext& game, bool& yes) {
    yes                        = false;
    game.screens.cursorVisible = true;
    game.flow.timer1           = kScreenBlinkFrames;
    game.audioCues.square      = SquareSfxId::CHANGE_SCREEN;
}

void pick(GameContext& game, bool& right, bool answer) {
    if (right == answer) {
        return;
    }
    right                 = answer;
    game.audioCues.square = SquareSfxId::TINK;
}

}  // namespace

void openYesNoQuestion(GameContext& game, bool& yes) { changePicture(game, yes); }

TwoChoiceResult twoChoiceFrame(GameContext& game, bool& right) {
    const auto given = [&right] { return right ? TwoChoiceResult::RIGHT : TwoChoiceResult::LEFT; };
    if (pressed(game, Action::MenuLeft)) {
        pick(game, right, false);
    } else if (pressed(game, Action::MenuRight)) {
        pick(game, right, true);
    } else if (pressed(game, Action::Confirm) || pressed(game, Action::Start)) {
        return given();
    } else if (pressed(game, Action::Back)) {
        return TwoChoiceResult::BACK;
    } else if (const PointerState& mouse = game.joypad.pointer; mouse.onScreen) {
        if (mouse.rightClicked) {
            return TwoChoiceResult::BACK;
        }
        const std::optional<bool> answer = questionAnswerAt(mouse.cursor.x, mouse.cursor.y);
        if (answer && (mouse.moved || mouse.clicked)) {
            right = *answer;
        }
        if (answer && mouse.clicked) {
            return given();
        }
    }
    return TwoChoiceResult::ASKING;
}

StackedChoiceResult stackedChoiceFrame(GameContext& game, bool& lower) {
    const auto given = [&lower] { return lower ? StackedChoiceResult::LOWER : StackedChoiceResult::UPPER; };
    if (pressed(game, Action::MenuUp)) {
        pick(game, lower, false);
    } else if (pressed(game, Action::MenuDown)) {
        pick(game, lower, true);
    } else if (pressed(game, Action::Confirm) || pressed(game, Action::Start)) {
        return given();
    } else if (pressed(game, Action::Back)) {
        return StackedChoiceResult::BACK;
    } else if (const PointerState& mouse = game.joypad.pointer; mouse.onScreen) {
        if (mouse.rightClicked) {
            return StackedChoiceResult::BACK;
        }
        const std::optional<bool> answer = stackedAnswerAt(mouse.cursor.x, mouse.cursor.y);
        if (answer && (mouse.moved || mouse.clicked)) {
            lower = *answer;
        }
        if (answer && mouse.clicked) {
            return given();
        }
    }
    return StackedChoiceResult::ASKING;
}

QuestionResult yesNoQuestionFrame(GameContext& game, bool& yes) {
    switch (twoChoiceFrame(game, yes)) {
        case TwoChoiceResult::ASKING: return QuestionResult::ASKING;
        case TwoChoiceResult::RIGHT:  return QuestionResult::YES;
        case TwoChoiceResult::LEFT:
        case TwoChoiceResult::BACK:   break;
    }
    return QuestionResult::NO;
}

void closeYesNoQuestion(GameContext& game, bool& yes) { changePicture(game, yes); }

}  // namespace kirpich::systems
