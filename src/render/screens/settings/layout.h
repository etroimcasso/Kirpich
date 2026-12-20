#pragma once

// Where the settings screen puts things, in viewport pixels, and where the mouse finds them.
//
// Every position is derived from the cell grid the settings screens share (systems/settings_screen.h, through
// render/components/option_row.h): the heading centered on the heading row, each row's label from the label column
// on its line, the cursor on the cursor column, the right arrow on the column every row shares, the page arrows where
// every screen in the family stands them (render/components/page_arrows.h). Shared by the screen function, by the
// settings screen's handler, which asks it where the mouse is, and by the tests that read the screen back.

#include <cstddef>
#include <cstdint>
#include <optional>

#include "render/background.h"             // kVisibleCols, kVisibleRows
#include "render/components/option_row.h"  // optionPixels, optionHeadingX, kOptionCursorX
#include "render/components/page_arrows.h" // kPageArrowX, kPageUpArrowY, kPageDownArrowY, kPageArrowCell
#include "state/screen_ui_state.h"         // SettingsRow, settingsPageOf
#include "systems/settings_screen.h"       // settingsRowLine, settingsPageTitle, kLabelCol

namespace kirpich::render::settings_screen {

inline constexpr int kScreenWidth  = optionPixels(kVisibleCols);
inline constexpr int kScreenHeight = optionPixels(kVisibleRows);

// The distance from one character to the next, and the cursor's column.
inline constexpr int kPitch   = kOptionCell;
inline constexpr int kCursorX = kOptionCursorX;

// The content draws over the backdrop.
inline constexpr std::int32_t kContentZ = 10;

// Where page `page`'s heading starts: centered on the heading row.
[[nodiscard]] inline int titleX(std::uint8_t page) {
    return optionHeadingX(systems::settingsPageTitle(page).size());
}
inline constexpr int kTitleY = kOptionHeadingY;

// The top of a row's line: its label, its cursor and its arrow all stand on it.
[[nodiscard]] constexpr int rowY(kirpich::SettingsRow row) noexcept {
    return optionPixels(systems::settingsRowLine(row));
}
inline constexpr int kLabelX = optionPixels(systems::kLabelCol);

// The notes, each from the label column on the empty line under its row: the DMG note under the display row, and
// under the palette row the rotation note or, while the DMG tint holds the palette, the DMG tint note in its place.
// The palette row's label and its arrow leave nine cells between them and a note takes ten, so a note stands on the
// next line rather than beside the label.
inline constexpr int kDmgNoteX     = kLabelX;
inline constexpr int kDmgNoteY     = optionPixels(systems::settingsRowLine(kirpich::SettingsRow::DISPLAY) + 1);
inline constexpr int kPaletteNoteX = kLabelX;
inline constexpr int kPaletteNoteY = optionPixels(systems::settingsRowLine(kirpich::SettingsRow::PALETTE) + 1);

// ── The mouse ─────────────────────────────────────────────────────────────────────────────────────

// The row of page `page` under the point (x, y). A row holds the screen's whole width and its whole pitch, centered
// on its line - the line above it, its own and the one below - so the rows of a page touch one another and the mouse
// never falls between two of them; the notes under the display and palette rows fall in those rows. Nothing above
// the first row's band, below the last row's, or off the screen.
[[nodiscard]] constexpr std::optional<kirpich::SettingsRow> rowAt(std::uint8_t page, int x, int y) noexcept {
    if (x < 0 || x >= kScreenWidth) {
        return std::nullopt;
    }
    for (std::uint8_t i = 0; i < kirpich::kSettingsRowCount; ++i) {
        const auto row = static_cast<kirpich::SettingsRow>(i);
        if (kirpich::settingsPageOf(row) != page) {
            continue;
        }
        const std::size_t line = systems::settingsRowLine(row);
        if (y >= optionPixels(line - 1) && y < optionPixels(line + 2)) {
            return row;
        }
    }
    return std::nullopt;
}

// The page arrows (render/components/page_arrows.h), for the mouse: each its own eight-pixel square.
[[nodiscard]] constexpr bool upArrowAt(int x, int y) noexcept {
    return x >= kPageArrowX && x < kPageArrowX + kPageArrowCell && y >= kPageUpArrowY &&
           y < kPageUpArrowY + kPageArrowCell;
}
[[nodiscard]] constexpr bool downArrowAt(int x, int y) noexcept {
    return x >= kPageArrowX && x < kPageArrowX + kPageArrowCell && y >= kPageDownArrowY &&
           y < kPageDownArrowY + kPageArrowCell;
}

static_assert(optionPixels(systems::settingsRowLine(kirpich::SettingsRow::DISPLAY) - 1) >=
                  kTitleY + kPitch,
              "the first row's band reaches the heading");
static_assert(kPageUpArrowY + kPageArrowCell <= kTitleY, "the up arrow runs into the heading");
static_assert(optionPixels(systems::settingsRowLine(kirpich::SettingsRow::EXIT_GAME) + 2) <= kPageDownArrowY,
              "the last row's band reaches the down arrow");
static_assert(rowAt(0, 0, optionPixels(systems::settingsRowLine(kirpich::SettingsRow::DISPLAY) - 1)) ==
                      kirpich::SettingsRow::DISPLAY &&
                  rowAt(0, kScreenWidth - 1, kDmgNoteY) == kirpich::SettingsRow::DISPLAY &&
                  rowAt(0, 0, rowY(kirpich::SettingsRow::PALETTE) - 1) == kirpich::SettingsRow::PALETTE &&
                  rowAt(0, 0, optionPixels(systems::settingsRowLine(kirpich::SettingsRow::EXIT_GAME) + 2) - 1) ==
                      kirpich::SettingsRow::EXIT_GAME &&
                  !rowAt(0, 0, kTitleY + kPitch) && !rowAt(0, 0, kPageDownArrowY) &&
                  !rowAt(0, kScreenWidth, rowY(kirpich::SettingsRow::DISPLAY)) &&
                  rowAt(2, 0, rowY(kirpich::SettingsRow::NAME_DIGITS)) == kirpich::SettingsRow::NAME_DIGITS &&
                  !rowAt(2, 0, rowY(kirpich::SettingsRow::PALETTE)),
              "the mouse finds each row on its band, and only on its page");
static_assert(upArrowAt(kPageArrowX, kPageUpArrowY) && !upArrowAt(kPageArrowX + kPageArrowCell, kPageUpArrowY) &&
                  downArrowAt(kPageArrowX, kPageDownArrowY) && !downArrowAt(kPageArrowX, kPageUpArrowY),
              "the mouse finds each page arrow on its own square");

}  // namespace kirpich::render::settings_screen
