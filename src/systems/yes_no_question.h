#pragma once

// The yes/no question that guards an action that cannot be taken back: what its buttons do.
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
// It draws nothing and names no drawing type; its picture is the YesNoQuestion component
// (render/components/yes_no_question.h), handed the same `yes`. The palette editor, the rotation editor, the
// edit profile menu, the icon editor and the Controls screen all ask through this one question.

#include <cstddef>
#include <cstdint>
#include <optional>

#include "systems/settings_screen.h"  // kConfirmChoiceRow, kConfirmScreenCols

namespace kirpich::systems {

struct GameContext;

// The answer under a pixel of the screen, true for "yes", or nothing off them. The two halve the width of the screen,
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

// What a frame of the question asks of its screen.
enum class QuestionResult : std::uint8_t {
    ASKING,  // nothing: the question is still up
    YES,     // A or Start with the cursor on "yes"
    NO,      // A or Start with the cursor on "no", or B wherever it is
};

// Put the question up: `yes` false, so it opens on "no", the cursor shown, the shared blink armed and the
// screen-change cue raised.
void openYesNoQuestion(GameContext& game, bool& yes);

// One frame of the question. The first of these that was pressed is the frame's: Left moves the cursor to
// "no" and Right to "yes", each cueing TINK when it moves and saying nothing when it is already there; A and
// Start answer with where the cursor is; B answers no. With none of them pressed, the mouse: moving it onto an answer
// puts the cursor there, the left button on one answers with it, and the right button answers no, as B does. The
// mouse cues nothing. An answer leaves `yes` where the cursor was when it was given and cues nothing.
[[nodiscard]] QuestionResult yesNoQuestionFrame(GameContext& game, bool& yes);

// Take the question down: `yes` false, the cursor shown, the shared blink armed and the screen-change cue
// raised.
void closeYesNoQuestion(GameContext& game, bool& yes);

}  // namespace kirpich::systems
