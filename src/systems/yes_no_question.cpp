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

void pick(GameContext& game, bool& yes, bool answer) {
    if (yes == answer) {
        return;
    }
    yes                   = answer;
    game.audioCues.square = SquareSfxId::TINK;
}

}  // namespace

void openYesNoQuestion(GameContext& game, bool& yes) { changePicture(game, yes); }

QuestionResult yesNoQuestionFrame(GameContext& game, bool& yes) {
    if (pressed(game, Action::MenuLeft)) {
        pick(game, yes, false);
    } else if (pressed(game, Action::MenuRight)) {
        pick(game, yes, true);
    } else if (pressed(game, Action::Confirm) || pressed(game, Action::Start)) {
        return yes ? QuestionResult::YES : QuestionResult::NO;
    } else if (pressed(game, Action::Back)) {
        return QuestionResult::NO;
    } else if (const PointerState& mouse = game.joypad.pointer; mouse.onScreen) {
        if (mouse.rightClicked) {
            return QuestionResult::NO;
        }
        const std::optional<bool> answer = questionAnswerAt(mouse.cursor.x, mouse.cursor.y);
        if (answer && (mouse.moved || mouse.clicked)) {
            yes = *answer;
        }
        if (answer && mouse.clicked) {
            return yes ? QuestionResult::YES : QuestionResult::NO;
        }
    }
    return QuestionResult::ASKING;
}

void closeYesNoQuestion(GameContext& game, bool& yes) { changePicture(game, yes); }

}  // namespace kirpich::systems
