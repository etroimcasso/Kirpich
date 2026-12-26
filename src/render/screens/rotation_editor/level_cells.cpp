#include "render/screens/rotation_editor/level_cells.h"

#include <cstddef>
#include <optional>
#include <string>

#include "render/components/glyphs.h"
#include "render/components/selector.h"
#include "render/screens/rotation_editor/layout.h"           // cellX, cellY, cellSelectorLayout
#include "render/screens/rotation_editor/rotation_editor.h"  // levelPaletteChoice
#include "systems/palette_walk.h"                            // paletteChoiceText, paletteWalkPlaceOf

namespace kirpich::render {

using namespace rotation_editor;

Sprites LevelCells(const kirpich::RotationEditorState& ui, const kirpich::CustomRotations& rotations,
                   const kirpich::CustomPalettes& palettes, bool blinkOn, const TileAtlas& atlas,
                   std::uint8_t ramp) {
    Sprites    out;
    const auto add = [&out](const Sprites& part) { out.insert(out.end(), part.begin(), part.end()); };

    for (std::size_t level = 0; level < kirpich::kRotationLevelCount; ++level) {
        const int         x      = cellX(level);
        const int         y      = cellY(level);
        const std::string digit  = std::to_string(level);
        const std::string number = systems::paletteChoiceText(
            systems::levelPaletteChoice(ui, rotations, &palettes, level));

        if (ui.entering && ui.level == level) {
            // The entered cell is the selector: its arrows stand where the walk can step, and a ten-step clamps at
            // the walk's ends, so the up and down arrows stand exactly where the right and left arrows do.
            const systems::PaletteWalkPlace place = systems::paletteWalkPlaceOf(ui.entered, &palettes);
            add(Selector(cellSelectorLayout(level), digit + ":", number, place.index, place.count,
                         {.option = SelectorInk::SELECTED, .key = "rotation-editor-number"}, atlas, ramp));
            continue;
        }
        add(Glyphs(digit, x + kCellLevelDx, y, kGlyph, atlas, ramp));
        add(Glyphs(":", x + kCellColonDx, y, kGlyph, atlas, ramp));
        add(Glyphs(number, x + kCellNumberDx, y, kGlyph, atlas, ramp));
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
