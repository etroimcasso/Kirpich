#pragma once

// Where a list puts things, in viewport pixels, and where the mouse finds them.
//
// Every position is derived from the cell grid the settings screens share (systems/settings_screen.h,
// through render/components/cell_grid.h): the heading centered on the heading row, each visible row's
// words from the text column on its own line, the cursor on the cursor column of the selected row's line,
// and the end indicators where every screen in the family stands its page arrows
// (render/components/page_arrows.h, found by systems/page_arrows.h). Shared by the screen function, by
// the handler, and by the tests that read the screen back.

#include <cstddef>
#include <cstdint>
#include <optional>

#include "render/background.h"              // kVisibleCols
#include "render/components/cell_grid.h"   // optionPixels, optionHeadingX, kOptionHeadingY, kOptionCursorX
#include "render/components/page_arrows.h"  // kPageUpArrowY, kPageDownArrowY, kPageArrowCell
#include "systems/list_screen.h"            // kListFirstRow, kListRows, kListTextCol, listRowLine

namespace kirpich::render::list_screen {

inline constexpr int kScreenWidth = optionPixels(kVisibleCols);

// The distance from one character to the next.
inline constexpr int kPitch = kOptionCell;

// The content draws over the backdrop.
inline constexpr std::int32_t kContentZ = 10;

// Where a heading of `length` characters starts: centered on the heading row.
[[nodiscard]] constexpr int titleX(std::size_t length) noexcept { return optionHeadingX(length); }
inline constexpr int kTitleY = kOptionHeadingY;

// Where a row's words start, and the cursor.
inline constexpr int kTextX   = optionPixels(systems::kListTextCol);
inline constexpr int kCursorX = optionPixels(systems::kListCursorCol);

// The top of the line the window's row `offset` stands on.
[[nodiscard]] constexpr int rowY(std::size_t offset) noexcept {
    return optionPixels(systems::listRowLine(offset));
}

// ── The mouse ─────────────────────────────────────────────────────────────────────────────────────

// The window's row under the point (x, y), counted from the window's top: each row its own line, the
// screen's whole width. Nothing above the first line or below the last, or off the screen.
[[nodiscard]] constexpr std::optional<std::size_t> rowAt(int x, int y) noexcept {
    if (x < 0 || x >= kScreenWidth || y < rowY(0) || y >= rowY(systems::kListRows)) {
        return std::nullopt;
    }
    return static_cast<std::size_t>((y - rowY(0)) / kOptionCell);
}

static_assert(kPageUpArrowY + kPageArrowCell <= kTitleY, "the up indicator runs into the heading");
static_assert(kTitleY + kPitch <= rowY(0), "the first row runs into the heading");
static_assert(rowY(systems::kListRows) <= kPageDownArrowY, "the last row runs into the down indicator");
static_assert(rowAt(0, rowY(0)) == 0 && rowAt(kScreenWidth - 1, rowY(1) - 1) == 0 && rowAt(0, rowY(1)) == 1 &&
                  rowAt(0, rowY(systems::kListRows) - 1) == systems::kListRows - 1 &&
                  !rowAt(0, rowY(0) - 1) && !rowAt(0, rowY(systems::kListRows)) && !rowAt(kScreenWidth, rowY(0)),
              "the mouse finds each row on its own line and nowhere else");

}  // namespace kirpich::render::list_screen
