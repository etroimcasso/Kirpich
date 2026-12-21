#pragma once

// The top-score name entry's two arrows, for the mouse: an up arrow over the picked cell and a down
// arrow under it, the text field's own (render/components/text_field.h), so a click can turn the cell's
// letter as Up and Down do (systems/high_scores.h, enterTopScore).
//
// The entry is the cartridge's screen: its six cells and its blinking cursor are written into the map
// by the handler. The arrows are not the cartridge's and are not in the map. They are sprites the frame
// adds over it while a name is entered and the mouse is over the picture, so a player without the
// mouse sees the cartridge's screen unchanged, and leaving the entry leaves nothing behind.

#include <cstdint>

#include "render/components/text_field.h"  // TextFieldLayout, kTextFieldGlyph
#include "render/tile_atlas.h"
#include "render/types.h"
#include "systems/high_scores.h"  // kTopScoreNameCol, kTopScoreNameLength, topScoreNameRow

namespace kirpich::render {

// The six name cells of the entry for `rank` (HighScoreState::newScoreRank) as a one-line text field
// stands, in viewport pixels: what the arrows are drawn from and what a click is tested against
// (textFieldPlaceAt, textFieldArrowAt).
[[nodiscard]] constexpr TextFieldLayout topScoreNameLayout(std::uint8_t rank) noexcept {
    return {.x             = static_cast<int>(kirpich::systems::kTopScoreNameCol) * kTextFieldGlyph,
            .y             = static_cast<int>(kirpich::systems::topScoreNameRow(rank)) * kTextFieldGlyph,
            .placesPerLine = static_cast<int>(kirpich::systems::kTopScoreNameLength),
            .lineGap       = kTextFieldGlyph};
}

// The two arrows over and under cell `column` of the entry for `rank`, through the object palette of
// `ramp`; none while the mouse is not `here`. Keys `top-score-name-up` and `top-score-name-down`.
[[nodiscard]] Sprites TopScoreNameArrows(bool here, std::uint8_t rank, std::uint8_t column,
                                         const TileAtlas& atlas, std::uint8_t ramp);

}  // namespace kirpich::render
