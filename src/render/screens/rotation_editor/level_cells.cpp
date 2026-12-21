#include "render/screens/rotation_editor/level_cells.h"

#include <cstddef>
#include <optional>
#include <string>

#include "render/components/arrow.h"
#include "render/components/glyphs.h"
#include "render/screens/rotation_editor/layout.h"
#include "render/screens/rotation_editor/rotation_editor.h"  // levelPaletteChoice, enteredNumberCanStep
#include "systems/palette_walk.h"                            // paletteChoiceText

namespace kirpich::render {

using namespace rotation_editor;

Sprites LevelCells(const kirpich::RotationEditorState& ui, const kirpich::CustomRotations& rotations,
                   const kirpich::CustomPalettes& palettes, bool blinkOn, const TileAtlas& atlas,
                   std::uint8_t ramp) {
    Sprites    out;
    const auto add = [&out](const Sprites& part) { out.insert(out.end(), part.begin(), part.end()); };

    for (std::size_t level = 0; level < kirpich::kRotationLevelCount; ++level) {
        const int x = cellX(level);
        const int y = cellY(level);

        add(Glyphs(std::to_string(level), x + kCellLevelDx, y, kGlyph, atlas, ramp));
        add(Glyphs(":", x + kCellColonDx, y, kGlyph, atlas, ramp));

        const std::string number = systems::paletteChoiceText(
            systems::levelPaletteChoice(ui, rotations, &palettes, level));
        const bool entered = ui.entering && ui.level == level;
        add(entered ? SelectedGlyphs(number, x + kCellNumberDx, y, kGlyph, atlas, ramp)
                    : Glyphs(number, x + kCellNumberDx, y, kGlyph, atlas, ramp));

        // A ten-step clamps at the walk's ends, so it can move exactly where a single step can: Up
        // goes forward with Right, Down back with Left.
        if (entered && systems::enteredNumberCanStep(ui, &palettes, -1)) {
            add(Arrow("rotation-editor-number-left", x + kCellLeftArrowDx, y, ArrowDirection::LEFT,
                      kArrowZ, atlas, ramp));
            add(Arrow("rotation-editor-number-down", x + kCellVerticalArrowDx, y + kCellDownArrowDy,
                      ArrowDirection::DOWN, kArrowZ, atlas, ramp));
        }
        if (entered && systems::enteredNumberCanStep(ui, &palettes, +1)) {
            add(Arrow("rotation-editor-number-right", x + kCellRightArrowDx, y,
                      ArrowDirection::RIGHT, kArrowZ, atlas, ramp));
            add(Arrow("rotation-editor-number-up", x + kCellVerticalArrowDx, y + kCellUpArrowDy,
                      ArrowDirection::UP, kArrowZ, atlas, ramp));
        }
    }

    // The cursor on its cell, or while a number is entered on the cell the mouse points at, where the next click
    // lands.
    const std::optional<kirpich::RotationEditorSpot> spot =
        ui.entering ? ui.pointed
                    : std::optional{kirpich::RotationEditorSpot{.row = ui.row, .level = ui.level}};
    if (spot && spot->row == kirpich::RotationEditorRow::LEVELS && blinkOn) {
        add(Glyphs("-", cellX(spot->level) + kCellCursorDx, cellY(spot->level), kGlyph, atlas, ramp));
    }
    return out;
}

}  // namespace kirpich::render
