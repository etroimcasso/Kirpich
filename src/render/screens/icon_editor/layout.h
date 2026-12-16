#pragma once

// Where the icon editor puts things, in viewport pixels, and every word it draws.
//
// Every position here is a pixel. While drawing, the heading stands over a canvas that fills the left of the
// screen, and the sidebar's icons stand in the column beside it. The Start menu is a heading over three rows
// where the edit profile menu's stand, and takes the screen. The checks at the bottom keep them inside the
// screen and clear of each other. Shared by the logic, which asks what the mouse is over, by the screen
// function and by the tests.
//
// The words are lowercase in the source, as every string the font draws: the font draws capitals.

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>

#include "render/glyph_extras.h"  // kPaletteArt
#include "render/screens/icon_editor/icon_editor_state.h"
#include "render/screens/profile/layout.h"  // the screen, the glyph, centeredX, the menu's columns and rows

namespace kirpich::render::icon_editor {

using profile::centeredX;
using profile::kGlyph;
using profile::kScreenHeight;
using profile::kScreenWidth;

// ── The heading ─────────────────────────────────────────────────────────────────────────────────

// The editor's heading, centered, and the asterisk straight after it while the canvas is not saved. The
// heading never moves for the asterisk.
inline constexpr std::string_view kHeading   = "user icon";
inline constexpr int              kHeadingY  = 4;
inline constexpr int              kHeadingX  = centeredX(kHeading);
inline constexpr int              kAsteriskX = kHeadingX + static_cast<int>(kHeading.size()) * kGlyph;

// ── The canvas ──────────────────────────────────────────────────────────────────────────────────

// A pixel of the icon is kCell pixels a side on the canvas, which is one tile.
inline constexpr int kCell       = 8;
inline constexpr int kCanvasX    = 0;
inline constexpr int kCanvasY    = 16;
inline constexpr int kCanvasSide = kirpich::kProfileIconSide * kCell;

[[nodiscard]] constexpr int cellX(kirpich::CanvasCell cell) noexcept { return kCanvasX + cell.x * kCell; }
[[nodiscard]] constexpr int cellY(kirpich::CanvasCell cell) noexcept { return kCanvasY + cell.y * kCell; }

// The canvas pixel under a viewport pixel, or nothing off the canvas.
[[nodiscard]] constexpr std::optional<kirpich::CanvasCell> cellAt(int x, int y) noexcept {
    if (x < kCanvasX || y < kCanvasY || x >= kCanvasX + kCanvasSide || y >= kCanvasY + kCanvasSide) {
        return std::nullopt;
    }
    return kirpich::CanvasCell{.x = static_cast<std::uint8_t>((x - kCanvasX) / kCell),
                               .y = static_cast<std::uint8_t>((y - kCanvasY) / kCell)};
}

// ── The sidebar ─────────────────────────────────────────────────────────────────────────────────

// Four icons down the middle of the column beside the canvas, kIconGap between them.
inline constexpr int kSidebarX     = kCanvasX + kCanvasSide;
inline constexpr int kSidebarWidth = kScreenWidth - kSidebarX;
inline constexpr int kIconSide     = 16;
inline constexpr int kIconX        = kSidebarX + (kSidebarWidth - kIconSide) / 2;
inline constexpr int kIconFirstY   = kCanvasY;
inline constexpr int kIconGap      = 8;
inline constexpr int kIconPitch    = kIconSide + kIconGap;

[[nodiscard]] constexpr int iconY(kirpich::SidebarItem item) noexcept {
    return kIconFirstY + static_cast<int>(item) * kIconPitch;
}

// The sidebar item under a viewport pixel, or nothing off all four.
[[nodiscard]] constexpr std::optional<kirpich::SidebarItem> itemAt(int x, int y) noexcept {
    if (x < kIconX || x >= kIconX + kIconSide || y < kIconFirstY) {
        return std::nullopt;
    }
    const int index = (y - kIconFirstY) / kIconPitch;
    if (index >= static_cast<int>(kirpich::kSidebarItemCount) ||
        (y - kIconFirstY) % kIconPitch >= kIconSide) {
        return std::nullopt;
    }
    return static_cast<kirpich::SidebarItem>(index);
}

// The palette icon's four colored dots, each a square kDotSide a side: where each one's top left corner stands
// from the icon's, in the order they are filled, darkest shade to lightest.
struct DotOffset {
    int x = 0;
    int y = 0;
};
inline constexpr int                      kDotSide = 2;
inline constexpr std::array<DotOffset, 4> kPaletteDots{{{3, 6}, {5, 3}, {9, 3}, {11, 7}}};

// Under the palette icon, centered in the column: which palette the canvas is shown under, as the Palette
// screen writes it (paletteChoiceText), three characters at most.
inline constexpr int kStopTextY      = iconY(kirpich::SidebarItem::PALETTE) + kIconPitch;
inline constexpr int kStopTextLength = 3;

[[nodiscard]] constexpr int stopTextX(std::string_view text) noexcept {
    return kSidebarX + (kSidebarWidth - static_cast<int>(text.size()) * kGlyph) / 2;
}

// The brackets around the item the sidebar's cursor is on stand this far outside its icon.
inline constexpr int kMarkerMargin = 2;

// ── The Start menu ──────────────────────────────────────────────────────────────────────────────

// Three rows where the edit profile menu's three stand, under the editor's heading on that menu's line.
inline constexpr int              kMenuHeadingY = profile::kHeadingY;
inline constexpr int              kMenuRowX     = profile::kRowX;
inline constexpr int              kMenuCursorX  = profile::kCursorX;
inline constexpr std::string_view kMenuCursor   = profile::kCursor;

inline constexpr std::string_view kSaveWord   = "save";
inline constexpr std::string_view kRevertWord = "revert";
inline constexpr std::string_view kExitWord   = profile::kExitWord;

[[nodiscard]] constexpr int menuRowY(kirpich::IconMenuRow row) noexcept {
    return profile::kEditRowFirstY + static_cast<int>(row) * profile::kEditRowPitch;
}

// What the questions ask. Each one's title is the row that raised it.
inline constexpr std::string_view kQuestionFirstLine  = "your icon is";
inline constexpr std::string_view kQuestionSecondLine = "not saved";

// ── Depths ──────────────────────────────────────────────────────────────────────────────────────

// The canvas draws over the backdrop, and the rest over the canvas.
inline constexpr std::int32_t kCanvasZ  = 5;
inline constexpr std::int32_t kContentZ = 10;

// ── Checks ──────────────────────────────────────────────────────────────────────────────────────

static_assert(kHeadingY + kGlyph <= kCanvasY, "the heading runs into the canvas");
static_assert(kAsteriskX + kGlyph <= kScreenWidth, "the asterisk runs off the screen");
static_assert(kCanvasY + kCanvasSide <= kScreenHeight, "the canvas runs off the screen");
static_assert(kIconSide + 2 * kMarkerMargin <= kSidebarWidth, "the brackets run out of the sidebar");
static_assert(2 * kMarkerMargin <= kIconGap, "one item's brackets run into the next item's");
static_assert(kIconFirstY - kMarkerMargin >= kHeadingY + kGlyph, "the brackets run into the heading");
static_assert(iconY(kirpich::SidebarItem::PALETTE) + kIconSide + kMarkerMargin <= kStopTextY,
              "the palette's brackets run into its number");
static_assert([] {
    for (const DotOffset& dot : kPaletteDots) {
        for (int at = 0; at < kDotSide * kDotSide; ++at) {
            const auto row = static_cast<std::size_t>(dot.y + at / kDotSide);
            const auto col = static_cast<std::size_t>(dot.x + at % kDotSide);
            if (kPaletteArt[row][col] != '.') return false;
        }
    }
    return true;
}(), "a colored dot covers some of the palette icon's ink");
static_assert(kStopTextLength * kGlyph <= kSidebarWidth, "the palette's number runs out of the sidebar");
static_assert(kStopTextY + kGlyph <= kScreenHeight, "the palette's number runs off the screen");
static_assert(menuRowY(kirpich::IconMenuRow::EXIT) + kGlyph <= kScreenHeight,
              "the menu runs off the screen");

}  // namespace kirpich::render::icon_editor
