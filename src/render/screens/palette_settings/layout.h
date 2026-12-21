#pragma once

// Where the Palette settings screen puts things, in viewport pixels.
//
// The heading, the palette row and the cursor are derived from the settings screens' shared cell grid
// (systems/settings_screen.h, through render/components/cell_grid.h), so they sit where the settings screen puts
// its own. The swatch is this screen's own, and its numbers are here. Shared by the components that
// draw it, by the screen's handler, which asks it where the mouse is, and by the tests that read them back.

#include <cstddef>
#include <cstdint>
#include <string_view>

#include "render/background.h"  // kVisibleCols, kVisibleRows
#include "render/components/cell_grid.h"
#include "render/components/selector.h"  // SelectorLayout
#include "render/components/piece_preview.h"  // kPiecePreviewFirstRowY
#include "systems/settings_screen.h"

namespace kirpich::render::palette_settings {

inline constexpr std::string_view kHeading = "palette";

inline constexpr int kHeadingX = optionHeadingX(kHeading.size());
inline constexpr int kHeadingY = kOptionHeadingY;
inline constexpr int kPitch    = kOptionCell;
inline constexpr int kCursorX  = kOptionCursorX;

// The palette row, the shared selector (render/components/selector.h): its label, and the first line a
// settings page lays a row on.
inline constexpr std::string_view kPaletteLabel = "palette";
inline constexpr std::size_t      kPaletteLine  = systems::kSettingsFirstRow;
inline constexpr int         kCursorY     = optionPixels(kPaletteLine);

// What the palette row reads while the DMG look holds the palette (paletteLocked, state/settings.h).
inline constexpr std::string_view kLockedValue = "dmg";
static_assert(kLockedValue.size() <= systems::kOptionValueWidth,
              "the locked value runs past the value field");

inline constexpr int kScreenWidth  = optionPixels(kVisibleCols);
inline constexpr int kScreenHeight = optionPixels(kVisibleRows);

// The swatch: four squares a cell across, abutting, on the line under the palette row and centered.
inline constexpr int kSwatchSquare  = kOptionCell;
inline constexpr int kSwatchSquares = 4;
inline constexpr int kSwatchWidth   = kSwatchSquare * kSwatchSquares;
inline constexpr int kSwatchX       = (kScreenWidth - kSwatchWidth) / 2;
inline constexpr int kSwatchY       = optionPixels(kPaletteLine + 1);

// The piece preview stands at its own fixed place (render/components/piece_preview.h), under the
// swatch.
static_assert(kPiecePreviewFirstRowY >= kSwatchY + kSwatchSquare,
              "the piece preview runs into the swatch above it");

// The content draws over the backdrop.
inline constexpr std::int32_t kContentZ = 10;

// ── The mouse ─────────────────────────────────────────────────────────────────────────────────────

// The palette row's selector, and whether the pixel (x, y) is in the row's band (optionRowAt): the line above the
// row's, its own and the swatch's below. The up and down page arrows are found where every screen's are
// (systems/page_arrows.h).
inline constexpr SelectorLayout kPaletteRowLayout = optionRowLayout(kPaletteLine);

[[nodiscard]] constexpr bool paletteRowAt(int x, int y) noexcept {
    return optionRowAt(kPaletteLine, x, y);
}

static_assert(optionPixels(kPaletteLine - 1) >= kHeadingY + kPitch, "the palette row's band reaches the heading");
static_assert(paletteRowAt(0, kCursorY) && paletteRowAt(kScreenWidth - 1, kSwatchY) &&
                  !paletteRowAt(0, kPiecePreviewFirstRowY) && !paletteRowAt(0, kHeadingY),
              "the mouse finds the palette row on its band and nowhere else");

}  // namespace kirpich::render::palette_settings
