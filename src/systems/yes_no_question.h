#pragma once

// A question with two answers, and the yes/no one that guards an action that cannot be taken back: what the
// buttons and the mouse do to it. Every two-answer dialog in the game is asked through here, so all of them take
// the same presses and the same clicks.
//
// A screen keeps which question it is asking and the answer the cursor is on, as plain fields of its own
// state. It opens the question (openYesNoQuestion), gives it the frame while it is up
// (yesNoQuestionFrame), does what the answer calls for, and closes it (closeYesNoQuestion):
//
//     switch (yesNoQuestionFrame(game, ui.answerYes)) {
//         case QuestionResult::ASKING: return;
//         case QuestionResult::YES:    erase(game); break;
//         case QuestionResult::NO:     break;
//     }
//     ui.question = Question::NONE;
//     closeYesNoQuestion(game, ui.answerYes);
//
// The screen acts before it closes, so the question's closing cue is the frame's whatever the action cued.
//
// A dialog whose answers are both actions, where going back is neither of them, asks twoChoiceFrame instead, which
// tells the three apart.
//
// It draws nothing and names no drawing type; its picture is the YesNoQuestion component, or TwoChoiceQuestion for
// answers of the caller's own (render/components/yes_no_question.h), handed the same flag. The palette editor, the
// rotation editor, the edit profile menu, the icon editor, the icon library, the Controls screen and the settings
// screen's confirm all ask through this one question.

#include <cstddef>
#include <cstdint>
#include <optional>

#include "systems/settings_screen.h"  // kConfirmChoiceRow, kConfirmScreenCols

namespace kirpich::systems {

struct GameContext;

// The answer under a pixel of the screen, true for the right one, "yes", or nothing off them. The two halve the width of the screen,
// "no" the left, on the answers' line and a cell either side of it.
[[nodiscard]] constexpr std::optional<bool> questionAnswerAt(int x, int y) noexcept {
    constexpr int kCell  = 8;
    constexpr int kWidth = static_cast<int>(kConfirmScreenCols) * kCell;
    constexpr int kTop   = (static_cast<int>(kConfirmChoiceRow) - 1) * kCell;
    if (x < 0 || x >= kWidth || y < kTop || y >= kTop + 3 * kCell) {
        return std::nullopt;
    }
    return x >= kWidth / 2;
}

// What a frame of a two-answer question asks of its screen.
enum class TwoChoiceResult : std::uint8_t {
    ASKING,  // nothing: the question is still up
    LEFT,    // the left answer, given
    RIGHT,   // the right answer, given
    BACK,    // neither: B, or the mouse's right button
};

// One frame of the question, `right` being the answer the cursor is on. The first of these that was pressed is the
// frame's: Left and Right move the cursor to that answer, cueing TINK when it moves and saying nothing when it is
// already there; A and Start give the answer it is on; B goes back. With none of them pressed, the mouse: moving it
// onto an answer puts the cursor there, the left button on one gives it, and the right button goes back, as B does.
// The mouse cues nothing. An answer leaves `right` where the cursor was when it was given and cues nothing.
[[nodiscard]] TwoChoiceResult twoChoiceFrame(GameContext& game, bool& right);

// What a frame of the yes/no question asks of its screen.
enum class QuestionResult : std::uint8_t {
    ASKING,  // nothing: the question is still up
    YES,     // "yes", given
    NO,      // "no", given, or going back
};

// Put the question up: `yes` false, so it opens on "no", the cursor shown, the shared blink armed and the
// screen-change cue raised.
void openYesNoQuestion(GameContext& game, bool& yes);

// One frame of the question: twoChoiceFrame with "no" at the left and "yes" at the right, where going back is a no.
[[nodiscard]] QuestionResult yesNoQuestionFrame(GameContext& game, bool& yes);

// Take the question down: `yes` false, the cursor shown, the shared blink armed and the screen-change cue
// raised.
void closeYesNoQuestion(GameContext& game, bool& yes);

}  // namespace kirpich::systems
