#pragma once

// Where the rotation editor puts things, in viewport pixels.
//
// Every position here is a pixel. The held preview is the heading over shared components with their
// own geometry - PalettePreview's words, pieces and `level` item, and PreviewBackdrop's brick
// walls, the one part of the screen laid out by cell. The checks at the bottom keep every part clear
// of its neighbors. Shared by the screen function, its components, the logic's grid walk and mouse, and
// the tests that read it back.
//
// The screen, top to bottom: the heading; the preset selector and its three actions; the grid of the
// ten levels, two columns of five, level `i` in column `i / kGridRows` of row `i % kGridRows`. A cell,
// from its left edge, is the cursor, the level's digit, a colon, a place for the entered number's left
// arrow, the number and its right arrow, with the level's four colors under the digit and the entered
// number's up and down arrows over and under the number.

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>

#include "render/components/palette_preview.h"   // kPalettePreviewWordFirstY, palettePreviewWordsInside
#include "render/components/preview_backdrop.h"  // kPreviewWallLeftX, kPreviewWallRightX
#include "render/components/name_entry.h"        // nameEntryFieldFits
#include "render/components/selector.h"          // SelectorLayout
#include "render/components/text_field.h"        // TextFieldLayout, kTextFieldArrowRise
#include "render/rotation_presets.h"             // kRotationPresetNameMaxGlyphs
#include "render/screens/rotation_editor/rotation_editor_state.h"  // RotationEditorRow, RotationEditorSpot
#include "state/custom_rotations.h"              // kRotationLevelCount, kRotationNameLength

namespace kirpich::render::rotation_editor {

inline constexpr int kScreenWidth  = 160;
inline constexpr int kScreenHeight = 144;

// A glyph's side, and so the distance from one character of a run to the next.
inline constexpr int kGlyph = 8;

// The heading, centered as fifteen glyphs, and the asterisk in the cell after it while the working
// rotation has unsaved changes. The heading never moves for the asterisk. The held preview draws the
// heading too, without the asterisk.
inline constexpr std::string_view kHeading   = "custom rotation";
inline constexpr int              kHeadingX  = 20;
inline constexpr int              kHeadingY  = 16;
inline constexpr int              kAsteriskX = 140;

// The labels of the four rows above the grid, and the cursor before them.
inline constexpr int kLabelX  = 24;
inline constexpr int kCursorX = 8;

// The four rows above the grid.
inline constexpr int kPresetY = 32;
inline constexpr int kLoadY   = 40;
inline constexpr int kSaveY   = 48;
inline constexpr int kClearY  = 56;

// The preset selector: the left arrow, the value and the right arrow. The widest value is a name,
// shipped or the player's, of seven characters.
inline constexpr int kPresetLeftArrowX     = 80;
inline constexpr int kPresetValueX         = 88;
inline constexpr int kPresetRightArrowX    = 152;
inline constexpr int kPresetValueMaxGlyphs = 7;

// The name screen's title, which is the save's own. The screen is the shared one (render/components/name_entry.h).
inline constexpr std::string_view kNameTitle = "save preset";

// The grid's shape: two columns of five rows.
inline constexpr int kGridColumns = 2;
inline constexpr int kGridRows    = 5;

// The grid's placing: one column to the next, one row to the next, and the first cell's top-left.
inline constexpr int kGridCellPitch = 80;
inline constexpr int kGridRowPitch  = 15;
inline constexpr int kGridFirstX    = 0;
inline constexpr int kGridFirstY    = 68;

// Within a cell, from its left edge: the cursor, the level's digit and the colon.
inline constexpr int kCellCursorDx = 8;
inline constexpr int kCellLevelDx  = 16;
inline constexpr int kCellColonDx  = 24;

// The entered number's left arrow, the number, its widest text (`C04`) and its right arrow.
inline constexpr int kCellLeftArrowDx     = 32;
inline constexpr int kCellNumberDx        = 40;
inline constexpr int kCellNumberMaxGlyphs = 3;
inline constexpr int kCellRightArrowDx    = 64;

// The entered number's up and down arrows, for its ten-steps, centered over and under the number's
// field (cellSelectorLayout, below). They stand where the cells' ink leaves room rather than a whole glyph clear: the rows are
// closer together than a glyph's height above and below a number. A glyph inks rows 0 to 6 of its
// cell. The selector turned up inks rows 3 to 6, and turned down rows 1 to 4. So the up arrow's cell
// starts a glyph above the number and the down arrow's a row short of a glyph below it, and each
// stands one pixel off the number, as the left arrow does.
inline constexpr int kGlyphInkBottom      = 6;
inline constexpr int kUpArrowInkTop       = 3;
inline constexpr int kDownArrowInkBottom  = 4;
inline constexpr int kCellVerticalArrowDx = kCellNumberDx + (kCellNumberMaxGlyphs - 1) * kGlyph / 2;
inline constexpr int kCellUpArrowDy       = -kGlyph;
inline constexpr int kCellDownArrowDy     = kGlyph - 1;

// The swatch under the cell's text: four squares of kCellSquare pixels, from under the level's digit.
inline constexpr int kCellSwatchDx = 16;
inline constexpr int kCellSwatchDy = 8;
inline constexpr int kCellSquare   = 5;

// Which column and row of the grid level `i` stands in.
[[nodiscard]] constexpr int gridColumn(std::size_t level) noexcept {
    return static_cast<int>(level) / kGridRows;
}

[[nodiscard]] constexpr int gridRow(std::size_t level) noexcept {
    return static_cast<int>(level) % kGridRows;
}

// Level `i`'s cell: its top-left, and its swatch's top-left.
[[nodiscard]] constexpr int cellX(std::size_t level) noexcept {
    return kGridFirstX + gridColumn(level) * kGridCellPitch;
}

[[nodiscard]] constexpr int cellY(std::size_t level) noexcept {
    return kGridFirstY + gridRow(level) * kGridRowPitch;
}

[[nodiscard]] constexpr int cellSwatchX(std::size_t level) noexcept {
    return cellX(level) + kCellSwatchDx;
}

[[nodiscard]] constexpr int cellSwatchY(std::size_t level) noexcept {
    return cellY(level) + kCellSwatchDy;
}

// The content draws over the backdrop; the arrows stand above the glyphs inside it. The held preview's
// layer stands at the same depth as the content it replaces.
inline constexpr std::int32_t kContentZ = 10;
inline constexpr std::int32_t kArrowZ   = 30;

inline constexpr std::size_t kLastLevel = kirpich::kRotationLevelCount - 1;

// The top of a row's line above the grid.
[[nodiscard]] constexpr int rowY(kirpich::RotationEditorRow row) noexcept {
    switch (row) {
        case kirpich::RotationEditorRow::LOAD:
            return kLoadY;
        case kirpich::RotationEditorRow::SAVE:
            return kSaveY;
        case kirpich::RotationEditorRow::CLEAR:
            return kClearY;
        default:
            return kPresetY;
    }
}

// The preset selector, the shared selector (render/components/selector.h).
inline constexpr SelectorLayout kPresetLayout{.labelX      = kLabelX,
                                              .leftArrowX  = kPresetLeftArrowX,
                                              .valueX      = kPresetValueX,
                                              .rightArrowX = kPresetRightArrowX,
                                              .y           = kPresetY,
                                              .arrowZ      = kArrowZ};

// ── The mouse ─────────────────────────────────────────────────────────────────────────────────────

// Where the mouse finds the cursor's places. A row above the grid is the screen's whole width and its own line; a
// level's cell is its column's width and the row's pitch, from kCellBandRise above its text, so it holds the text and
// the swatch under it and the cells of a column touch.
inline constexpr int kCellBandRise = 2;

[[nodiscard]] constexpr std::optional<kirpich::RotationEditorSpot> spotAt(int x, int y) noexcept {
    if (x < 0 || x >= kScreenWidth) {
        return std::nullopt;
    }
    for (const auto row : {kirpich::RotationEditorRow::PRESET, kirpich::RotationEditorRow::LOAD,
                           kirpich::RotationEditorRow::SAVE, kirpich::RotationEditorRow::CLEAR}) {
        if (y >= rowY(row) && y < rowY(row) + kGlyph) {
            return kirpich::RotationEditorSpot{.row = row};
        }
    }
    for (std::size_t level = 0; level < kirpich::kRotationLevelCount; ++level) {
        const int top = cellY(level) - kCellBandRise;
        if (x >= cellX(level) && x < cellX(level) + kGridCellPitch && y >= top && y < top + kGridRowPitch) {
            return kirpich::RotationEditorSpot{.row   = kirpich::RotationEditorRow::LEVELS,
                                               .level = static_cast<std::uint8_t>(level)};
        }
    }
    return std::nullopt;
}

// How many stops of the palette walk Up and Down, and the up and down arrows, move an entered number.
inline constexpr int kNumberTenStep = 10;

// Level `level`'s cell while its number is entered, as the shared selector (render/components/selector.h): the
// level's digit and colon its label, the number its option, an arrow either side of the number, and an arrow over
// and under it. The mouse reads its arrows through the same layout (systems/selector.h's selectorClick).
[[nodiscard]] constexpr SelectorLayout cellSelectorLayout(std::size_t level) noexcept {
    const int x = cellX(level);
    const int y = cellY(level);
    return SelectorLayout{
        .labelX      = x + kCellLevelDx,
        .leftArrowX  = x + kCellLeftArrowDx,
        .valueX      = x + kCellNumberDx,
        .rightArrowX = x + kCellRightArrowDx,
        .y           = y,
        .arrowZ      = kArrowZ,
        .upArrow     = SelectorArrowSpot{.x = x + kCellVerticalArrowDx, .y = y + kCellUpArrowDy},
        .downArrow   = SelectorArrowSpot{.x = x + kCellVerticalArrowDx, .y = y + kCellDownArrowDy},
    };
}

// The rows above the grid.
static_assert(kHeadingX >= 0 &&
                  kHeadingX + static_cast<int>(kHeading.size()) * kGlyph <= kAsteriskX,
              "the heading runs into its asterisk");
static_assert(kAsteriskX + kGlyph <= kScreenWidth, "the asterisk runs off the screen");
static_assert(kLabelX + 6 * kGlyph <= kPresetLeftArrowX,
              "the preset label runs into its left arrow");
static_assert(kPresetLeftArrowX + kGlyph <= kPresetValueX,
              "the preset's left arrow runs into its value");
static_assert(kPresetValueX + kPresetValueMaxGlyphs * kGlyph <= kPresetRightArrowX,
              "the widest preset value runs into the right arrow");
static_assert(kPresetRightArrowX + kGlyph <= kScreenWidth, "the preset's right arrow runs off");
static_assert(kPresetValueMaxGlyphs >= static_cast<int>(kirpich::kRotationNameLength),
              "the preset's value has no room for a saved rotation's name");
static_assert(kPresetValueMaxGlyphs >= kRotationPresetNameMaxGlyphs,
              "the preset's value has no room for a shipped rotation's name");

// The grid.
static_assert(kGridColumns * kGridRows == static_cast<int>(kirpich::kRotationLevelCount),
              "the grid holds one cell per level");
static_assert(kGridFirstY >= kClearY + kGlyph, "the grid runs into the clear row");
static_assert(kCellSwatchDy + kCellSquare <= kGridRowPitch,
              "a cell's text and swatch run into the next row");
static_assert(kGlyph <= kCellSwatchDy, "a cell's swatch runs into its text");
static_assert(cellSwatchY(kLastLevel) + kCellSquare <= kScreenHeight,
              "the last cell's swatch runs off the screen");
static_assert(kCellNumberDx + kCellNumberMaxGlyphs * kGlyph <= kCellRightArrowDx,
              "the number's widest text runs into its right arrow");
static_assert(kCellLeftArrowDx + kGlyph <= kCellNumberDx,
              "the number's left arrow runs into the number");
static_assert(kCellColonDx + kGlyph <= kCellLeftArrowDx, "the colon runs into the left arrow");
static_assert(cellX(kLastLevel) + kCellRightArrowDx + kGlyph <= kScreenWidth,
              "the right column's right arrow runs off the screen");
static_assert(kCellRightArrowDx + kGlyph <= kGridCellPitch,
              "a cell's right arrow runs into the next column");
static_assert(kCellSwatchDx + 4 * kCellSquare <= kGridCellPitch, "a swatch is wider than its cell");
static_assert(kGridFirstY + kCellUpArrowDy + kUpArrowInkTop > kClearY + kGlyphInkBottom,
              "the first row's up arrow runs into the clear row");
static_assert(kGridRowPitch + kCellUpArrowDy + kUpArrowInkTop > kGlyphInkBottom,
              "an up arrow runs into the number above it");
static_assert(kCellDownArrowDy + kDownArrowInkBottom < kGridRowPitch,
              "a down arrow runs into the number below it");
static_assert(kCellSwatchDx + 4 * kCellSquare <= kCellVerticalArrowDx,
              "the up and down arrows run into the swatch");
static_assert(cellY(kGridRows - 1) + kCellDownArrowDy + kGlyph <= kScreenHeight,
              "the last row's down arrow runs off the screen");

// The mouse.
static_assert(cellY(0) - kCellBandRise >= kClearY + kGlyph, "the first cells' band reaches the clear row");
static_assert(cellY(kGridRows - 1) - kCellBandRise + kGridRowPitch <= kScreenHeight,
              "the last cells' band runs off the screen");
static_assert(kCellSwatchDy + kCellSquare <= kGridRowPitch - kCellBandRise, "a swatch runs out of its cell's band");
static_assert(spotAt(0, kPresetY) == kirpich::RotationEditorSpot{.row = kirpich::RotationEditorRow::PRESET} &&
                  spotAt(kScreenWidth - 1, kClearY + kGlyph - 1) ==
                      kirpich::RotationEditorSpot{.row = kirpich::RotationEditorRow::CLEAR} &&
                  spotAt(cellX(7), cellSwatchY(7)) ==
                      kirpich::RotationEditorSpot{.row = kirpich::RotationEditorRow::LEVELS, .level = 7} &&
                  spotAt(cellX(5) - 1, cellY(0)) ==
                      kirpich::RotationEditorSpot{.row = kirpich::RotationEditorRow::LEVELS, .level = 0} &&
                  !spotAt(0, kHeadingY) && !spotAt(0, kClearY + kGlyph) && !spotAt(kScreenWidth, kPresetY),
              "the mouse finds each row and cell on its band");
static_assert(selectorClickStep(cellSelectorLayout(3), cellX(3) + kCellLeftArrowDx) == -1 &&
                  selectorClickStep(cellSelectorLayout(3), cellX(3) + kCellRightArrowDx + kGlyph - 1) == +1 &&
                  selectorArrowAt(cellSelectorLayout(3), cellX(3) + kCellVerticalArrowDx, cellY(3) + kCellUpArrowDy) ==
                      +1 &&
                  selectorArrowAt(cellSelectorLayout(3), cellX(3) + kCellVerticalArrowDx,
                                  cellY(3) + kCellDownArrowDy + kGlyph - 1) == -1 &&
                  selectorClickStep(cellSelectorLayout(3), cellX(3) + kCellNumberDx) == 0 &&
                  selectorArrowAt(cellSelectorLayout(3), cellX(3) + kCellNumberDx, cellY(3)) == 0,
              "the mouse finds each of an entered number's arrows on its square");

// The name screen.

// The held preview.
static_assert(kHeadingX >= kPreviewWallLeftX + kPreviewBrickSide,
              "the heading runs into the left wall");
static_assert(kHeadingX + static_cast<int>(kHeading.size()) * kGlyph <= kPreviewWallRightX,
              "the heading runs into the right wall");
static_assert(kPalettePreviewWordFirstY >= kHeadingY + kGlyph,
              "the first preview word runs into the heading");
static_assert(palettePreviewWordsInside(kPreviewWallLeftX + kPreviewBrickSide, kPreviewWallRightX),
              "a preview word runs into a wall");

}  // namespace kirpich::render::rotation_editor
