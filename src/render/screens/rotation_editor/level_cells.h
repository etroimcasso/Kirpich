#pragma once

// The rotation editor's grid as text: for each of the ten levels, its digit, a colon and the number of
// the palette it wears, at its cell of the grid (cellX and cellY in layout.h beside this file).
//
// The number is paletteChoiceText of the level's stop (levelPaletteChoice): a ramp's number counted
// from one, `C` and a saved palette's slot, or `C` alone for colors on no stop. The cell whose number
// is entered is the shared selector (render/components/selector.h), laid out by cellSelectorLayout:
// the digit and colon its label, the number in the selected font palette, an arrow either side where
// the palette walk can step (its place, paletteWalkPlaceOf), named `rotation-editor-number-left` and
// `-right`, and an arrow over and under it for the ten-steps, named `-up` and `-down`. Up stands with
// the right arrow and Down with the left, because a ten-step clamps at the walk's ends and so moves
// exactly where one step does. Every glyph is named by position, so a cell's text keeps its identity
// as it is entered and kept. The cursor stands before the cell it is on while the cursor is in the
// grid, no number is entered and `blinkOn`. LevelCellSwatches draws each level's colors under its text.

#include <cstdint>

#include "render/screens/rotation_editor/rotation_editor_state.h"
#include "render/tile_atlas.h"
#include "render/types.h"
#include "state/custom_palettes.h"
#include "state/custom_rotations.h"

namespace kirpich::render {

[[nodiscard]] Sprites LevelCells(const kirpich::RotationEditorState& ui,
                                 const kirpich::CustomRotations&     rotations,
                                 const kirpich::CustomPalettes& palettes, bool blinkOn,
                                 const TileAtlas& atlas, std::uint8_t ramp);

}  // namespace kirpich::render
