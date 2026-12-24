#pragma once

// A question with two answers, as the layer it takes the screen with - side by side, or one above the other - and
// the yes/no one that guards an action that cannot be taken back.
//
// It stands where every confirm in the settings family stands (systems/settings_screen.h): the title
// on the heading row, the question on its two lines, and the two answers on the answer line, centered
// as a pair by confirmChoiceColumns, with a hyphen cursor kConfirmCursorGap cells before the answer
// the cursor is on - drawn only while `blinkOn`. Every part is centered across the screen. The words are
// the caller's, and the second line may be empty; the layout is the family's. What the buttons and the mouse do to
// the answer is twoChoiceFrame and yesNoQuestionFrame (systems/yes_no_question.h).

#include <cstdint>
#include <string_view>

#include <retropp/draw_state.h>  // DrawLayer

#include "render/tile_atlas.h"

namespace kirpich::render {

// The yes/no question's two answers, in the order they stand.
inline constexpr std::string_view kQuestionNo  = "no";
inline constexpr std::string_view kQuestionYes = "yes";

// The question draws over its screen's backdrop.
inline constexpr std::int32_t kQuestionZ = 10;

// The sprite layer named `key`, at kQuestionZ, through the object palettes of `ramp`: `title` on the
// heading row, `firstLine` and `secondLine` on the question lines, the answers `left` and `right`, and the cursor
// on the right one while `onRight`, else on the left, while `blinkOn`.
[[nodiscard]] retropp::DrawLayer TwoChoiceQuestion(std::string_view key, std::string_view title,
                                                   std::string_view firstLine, std::string_view secondLine,
                                                   std::string_view left, std::string_view right, bool onRight,
                                                   bool blinkOn, const TileAtlas& atlas, std::uint8_t ramp);

// The same with the answers one above the other, for answers too long to stand side by side: `upper` on the
// answers' row and `lower` two rows under it, both starting at one column, the cursor kConfirmCursorGap cells
// before them on the lower while `onLower`, else on the upper, while `blinkOn`. The block of the cursor and the
// longer answer is centered across the screen. The icon editor's `import where?` asks it.
[[nodiscard]] retropp::DrawLayer StackedChoiceQuestion(std::string_view key, std::string_view title,
                                                       std::string_view firstLine, std::string_view secondLine,
                                                       std::string_view upper, std::string_view lower, bool onLower,
                                                       bool blinkOn, const TileAtlas& atlas, std::uint8_t ramp);

// The same as TwoChoiceQuestion with the answers "no" and "yes", the cursor on the one `yes` names.
[[nodiscard]] retropp::DrawLayer YesNoQuestion(std::string_view key, std::string_view title,
                                               std::string_view firstLine,
                                               std::string_view secondLine, bool yes, bool blinkOn,
                                               const TileAtlas& atlas, std::uint8_t ramp);

}  // namespace kirpich::render
