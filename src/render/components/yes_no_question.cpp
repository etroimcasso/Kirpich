#include "render/components/yes_no_question.h"

#include <algorithm>
#include <cstddef>

#include "render/components/glyphs.h"
#include "render/components/cell_grid.h"  // optionPixels, optionHeadingX, kOptionHeadingY, kOptionCell
#include "render/components/sprite_layer.h"
#include "systems/settings_screen.h"       // the confirm's rows and columns

namespace kirpich::render {

namespace {

constexpr int kFirstLineY  = optionPixels(systems::kConfirmQuestionFirstRow);
constexpr int kSecondLineY = optionPixels(systems::kConfirmQuestionSecondRow);
constexpr int kChoiceY     = optionPixels(systems::kConfirmChoiceRow);
constexpr int kLowerChoiceY = optionPixels(systems::kStackedLowerChoiceRow);

}  // namespace

retropp::DrawLayer TwoChoiceQuestion(std::string_view key, std::string_view title,
                                     std::string_view firstLine, std::string_view secondLine,
                                     std::string_view left, std::string_view right, bool onRight,
                                     bool blinkOn, const TileAtlas& atlas, std::uint8_t ramp) {
    const systems::ConfirmChoiceColumns columns = systems::confirmChoiceColumns(left.size(), right.size());
    const std::size_t cursorCol = (onRight ? columns.right : columns.left) - systems::kConfirmCursorGap;

    return SpriteLayer(key, kQuestionZ, {
        Glyphs(title, optionHeadingX(title.size()), kOptionHeadingY, kOptionCell, atlas, ramp),
        Glyphs(firstLine, optionHeadingX(firstLine.size()), kFirstLineY, kOptionCell, atlas, ramp),
        Glyphs(secondLine, optionHeadingX(secondLine.size()), kSecondLineY, kOptionCell, atlas,
               ramp),
        Glyphs(left, optionPixels(columns.left), kChoiceY, kOptionCell, atlas, ramp),
        Glyphs(right, optionPixels(columns.right), kChoiceY, kOptionCell, atlas, ramp),
        blinkOn ? Glyphs("-", optionPixels(cursorCol), kChoiceY, kOptionCell, atlas, ramp)
                : Sprites{},
    });
}

retropp::DrawLayer StackedChoiceQuestion(std::string_view key, std::string_view title,
                                         std::string_view firstLine, std::string_view secondLine,
                                         std::string_view upper, std::string_view lower, bool onLower,
                                         bool blinkOn, const TileAtlas& atlas, std::uint8_t ramp) {
    const std::size_t block     = systems::kConfirmCursorGap + std::max(upper.size(), lower.size());
    const std::size_t cursorCol = block >= systems::kConfirmScreenCols ? 0 : (systems::kConfirmScreenCols - block) / 2;
    const std::size_t answerCol = cursorCol + systems::kConfirmCursorGap;

    return SpriteLayer(key, kQuestionZ, {
        Glyphs(title, optionHeadingX(title.size()), kOptionHeadingY, kOptionCell, atlas, ramp),
        Glyphs(firstLine, optionHeadingX(firstLine.size()), kFirstLineY, kOptionCell, atlas, ramp),
        Glyphs(secondLine, optionHeadingX(secondLine.size()), kSecondLineY, kOptionCell, atlas, ramp),
        Glyphs(upper, optionPixels(answerCol), kChoiceY, kOptionCell, atlas, ramp),
        Glyphs(lower, optionPixels(answerCol), kLowerChoiceY, kOptionCell, atlas, ramp),
        blinkOn ? Glyphs("-", optionPixels(cursorCol), onLower ? kLowerChoiceY : kChoiceY, kOptionCell, atlas, ramp)
                : Sprites{},
    });
}

retropp::DrawLayer YesNoQuestion(std::string_view key, std::string_view title,
                                 std::string_view firstLine, std::string_view secondLine, bool yes,
                                 bool blinkOn, const TileAtlas& atlas, std::uint8_t ramp) {
    return TwoChoiceQuestion(key, title, firstLine, secondLine, kQuestionNo, kQuestionYes, yes, blinkOn,
                             atlas, ramp);
}

}  // namespace kirpich::render
