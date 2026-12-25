#pragma once

// Where the icon editor puts things, in viewport pixels, and every word it draws.
//
// Every position here is a pixel. While drawing, the heading stands over a canvas that fills the left of the
// screen, and the sidebar's icons stand in the column beside it. The Start menu takes the screen on two pages,
// each a heading over groups of rows laid out as the connection menu's are - three groups on the first, one on the
// second - with an arrow on the heading's line pointing to the other page. So does the controls page, a
// heading over a list of what each button does. The checks at the bottom keep them inside the
// screen and clear of each other. Shared by the logic, which asks what the mouse is over, by the screen
// function and by the tests.
//
// The words are lowercase in the source, as every string the font draws: the font draws capitals.

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>

#include "render/components/warning_notice.h"  // the import notice's column
#include "render/glyph_extras.h"  // the icons' art
#include "render/screens/connect/layout.h"  // the menu's columns and pitch
#include "render/screens/icon_editor/icon_editor_state.h"
#include "render/screens/palette_settings/layout.h"  // kLockedValue
#include "render/screens/profile/layout.h"  // the screen, the glyph, centeredX, the heading line
#include "systems/back_button.h"  // the back arrow's place, which is the menu button's

namespace kirpich::render::icon_editor {

using profile::centeredX;
using profile::kGlyph;
using profile::kScreenHeight;
using profile::kScreenWidth;

// ── The heading ─────────────────────────────────────────────────────────────────────────────────

// The editor's heading, centered, and the asterisk straight after it while the canvas is not saved. The
// heading never moves for the asterisk.
inline constexpr std::string_view kHeading   = "icon editor";
inline constexpr int              kHeadingY  = 4;
inline constexpr int              kHeadingX  = centeredX(kHeading);
inline constexpr int              kAsteriskX = kHeadingX + static_cast<int>(kHeading.size()) * kGlyph;

// The buttons on the heading's line, a glyph a side: the menu's where the open menu's back arrow stands, so the
// spot that opens the menu closes it, and the two arrows over the middle of the sidebar's column, kArrowGap apart.
inline constexpr int kMenuButtonX = systems::kBackButtonX;
inline constexpr int kArrowGap    = 4;
inline constexpr int kUndoArrowX  = 134;
inline constexpr int kRedoArrowX  = kUndoArrowX + kGlyph + kArrowGap;

// ── The canvas ──────────────────────────────────────────────────────────────────────────────────

// A pixel of the icon is kCell pixels a side on the canvas, which is one tile.
inline constexpr int kCell       = 8;
inline constexpr int kCanvasX    = 0;
inline constexpr int kCanvasY    = 16;
inline constexpr int kCanvasSide = kirpich::kProfileIconSide * kCell;

// How strongly the pixel grid's lines are drawn over the canvas.
inline constexpr float kGridAlpha = 0.4f;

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

// The icons down the middle of the column beside the canvas: the tools and the palette kIconGap apart, the
// palette's number under it, and the grid under that.
inline constexpr int kSidebarX     = kCanvasX + kCanvasSide;
inline constexpr int kSidebarWidth = kScreenWidth - kSidebarX;
inline constexpr int kIconSide     = 16;
inline constexpr int kIconX        = kSidebarX + (kSidebarWidth - kIconSide) / 2;
inline constexpr int kIconFirstY   = kCanvasY;
inline constexpr int kIconGap      = 8;
inline constexpr int kIconPitch    = kIconSide + kIconGap;

// The line between the tools and the options under them: two of the underline's tiles side by side, as wide as an
// icon, its one pixel row midway between the bucket's brackets and the palette's.
inline constexpr std::string_view kDividerRun = "  ";
inline constexpr int              kDividerY   = 83;

// Under the palette icon, centered in the column: which palette the canvas is shown under, as the Palette
// screen writes it (paletteChoiceText), three characters at most.
inline constexpr int kStopTextY =
    kIconFirstY + (static_cast<int>(kirpich::SidebarItem::PALETTE) + 1) * kIconPitch;
inline constexpr int kStopTextLength = 3;

// What stands there instead while the DMG look holds the palette: the Palette screen's own word for it.
inline constexpr std::string_view kHeldWord = palette_settings::kLockedValue;
static_assert(static_cast<int>(kHeldWord.size()) <= kStopTextLength, "the held word is wider than a number");

[[nodiscard]] constexpr int stopTextX(std::string_view text) noexcept {
    return kSidebarX + (kSidebarWidth - static_cast<int>(text.size()) * kGlyph) / 2;
}

// The grid's icon stands under the palette's number, clear of it by kGridIconGap.
inline constexpr int kGridIconGap = 4;

[[nodiscard]] constexpr int iconY(kirpich::SidebarItem item) noexcept {
    return item == kirpich::SidebarItem::GRID ? kStopTextY + kGlyph + kGridIconGap
                                              : kIconFirstY + static_cast<int>(item) * kIconPitch;
}

// The sidebar item the mouse is on at a viewport pixel, or nothing left of the sidebar or above its first item.
//
// The column is divided among the items with nothing between them: an item has its full width, from half a gap
// over its icon down to the next item's, so the palette's takes in its number. What the mouse is on is then always
// the item the sidebar's cursor is on.
[[nodiscard]] constexpr std::optional<kirpich::SidebarItem> itemAt(int x, int y) noexcept {
    if (x < kSidebarX || x >= kScreenWidth || y >= kScreenHeight) {
        return std::nullopt;
    }
    for (std::size_t i = kirpich::kSidebarItemCount; i-- > 0;) {
        const auto item = static_cast<kirpich::SidebarItem>(i);
        if (y >= iconY(item) - kIconGap / 2) return item;
    }
    return std::nullopt;
}

// The heading's button under a viewport pixel, or nothing. Each is easier to hit than it is big: the menu's has the
// corner left of the heading, and the arrows halve the column over the sidebar's first item.
[[nodiscard]] constexpr std::optional<kirpich::HeaderButton> headerButtonAt(int x, int y) noexcept {
    if (systems::backButtonAt(x, y)) {
        return kirpich::HeaderButton::MENU;
    }
    if (x >= kSidebarX && x < kScreenWidth && y >= 0 && !itemAt(x, y)) {
        return x < kSidebarX + kSidebarWidth / 2 ? kirpich::HeaderButton::UNDO : kirpich::HeaderButton::REDO;
    }
    return std::nullopt;
}

// The palette icon's four colored dots, each a square kDotSide a side: where each one's top left corner stands
// from the icon's, in the order they are filled, darkest shade to lightest.
struct DotOffset {
    int x = 0;
    int y = 0;
};
inline constexpr int                      kDotSide = 2;
inline constexpr std::array<DotOffset, 4> kPaletteDots{{{3, 6}, {5, 3}, {9, 3}, {11, 7}}};

// What the shade being drawn with colors on the tools: the pencil's tip, what the dropper holds and the paint the
// bucket pours, as rectangles placed from their icon's top left corner.
struct PaintSpan {
    kirpich::SidebarItem item = kirpich::SidebarItem::PENCIL;
    int                  x = 0, y = 0, w = 0, h = 0;
};
inline constexpr std::array<PaintSpan, 10> kPaintSpans{{
    {kirpich::SidebarItem::PENCIL, 3, 11, 4, 1},
    {kirpich::SidebarItem::PENCIL, 3, 12, 3, 1},
    {kirpich::SidebarItem::PENCIL, 3, 13, 1, 1},
    {kirpich::SidebarItem::FILL, 12, 8, 3, 5},
    {kirpich::SidebarItem::FILL, 13, 13, 1, 1},
    {kirpich::SidebarItem::DROPPER, 5, 9, 3, 1},
    {kirpich::SidebarItem::DROPPER, 4, 10, 3, 1},
    {kirpich::SidebarItem::DROPPER, 3, 11, 3, 1},
    {kirpich::SidebarItem::DROPPER, 3, 12, 2, 1},
    {kirpich::SidebarItem::DROPPER, 2, 13, 1, 1},
}};

// The brackets around the item the sidebar's cursor is on stand this far outside its icon.
inline constexpr int kMarkerMargin = 2;

// ── The Start menu ──────────────────────────────────────────────────────────────────────────────

// The editor's own heading on the edit profile menu's line, over the page's groups: on the first page three
// headings, each over its rows, and on the second one. The headings, the rows and the cursor stand in the
// connection menu's columns, its pitch apart; the second page's group stands where the first page's first does.
inline constexpr int              kMenuHeadingY = profile::kHeadingY;
inline constexpr int              kMenuGroupX   = connect::kHeadingX;
inline constexpr int              kMenuRowX     = connect::kMenuRowX;
inline constexpr int              kMenuCursorX  = connect::kMenuCursorX;
inline constexpr std::string_view kMenuCursor   = connect::kCursor;
inline constexpr int              kMenuRowPitch = connect::kMenuRowPitch;

inline constexpr int kEditGroupY    = 32;
inline constexpr int kFileGroupY    = 78;
inline constexpr int kHelpGroupY    = 124;
inline constexpr int kLibraryGroupY = kEditGroupY;

inline constexpr std::string_view kEditWord   = "edit";
inline constexpr std::string_view kUndoWord   = "undo";
inline constexpr std::string_view kRedoWord   = "redo";
inline constexpr std::string_view kClearWord  = "clear";
inline constexpr std::string_view kFileWord   = "file";
inline constexpr std::string_view kSaveWord   = "save";
inline constexpr std::string_view kRevertWord = "revert";
inline constexpr std::string_view kExitWord   = profile::kExitWord;
inline constexpr std::string_view kHelpWord     = "help";
inline constexpr std::string_view kControlsWord = "controls";
inline constexpr std::string_view kLibraryWord       = "library";
inline constexpr std::string_view kSaveToLibraryWord = "save to library";
inline constexpr std::string_view kImportWord        = "import icon";
inline constexpr std::string_view kExportWord        = "export icon";

// The page arrows, on the heading's line: on the first page one pointing right a glyph's space past the asterisk's
// place, on the second one pointing left a glyph's space before the heading. A click turns the page within
// kMenuArrowReach of the arrow's cell, which makes it easier to hit than it is big.
inline constexpr int kMenuRightArrowX = kAsteriskX + 2 * kGlyph;
inline constexpr int kMenuLeftArrowX  = kHeadingX - 2 * kGlyph;
inline constexpr int kMenuArrowReach  = 2;

[[nodiscard]] constexpr int menuRowY(kirpich::IconMenuRow row) noexcept {
    switch (row) {
        case kirpich::IconMenuRow::UNDO:   return kEditGroupY + kMenuRowPitch;
        case kirpich::IconMenuRow::REDO:   return kEditGroupY + 2 * kMenuRowPitch;
        case kirpich::IconMenuRow::CLEAR:  return kEditGroupY + 3 * kMenuRowPitch;
        case kirpich::IconMenuRow::SAVE:   return kFileGroupY + kMenuRowPitch;
        case kirpich::IconMenuRow::REVERT: return kFileGroupY + 2 * kMenuRowPitch;
        case kirpich::IconMenuRow::EXIT:   return kFileGroupY + 3 * kMenuRowPitch;
        case kirpich::IconMenuRow::CONTROLS: return kHelpGroupY + kMenuRowPitch;
        case kirpich::IconMenuRow::SAVE_TO_LIBRARY: return kLibraryGroupY + kMenuRowPitch;
        case kirpich::IconMenuRow::IMPORT:          return kLibraryGroupY + 2 * kMenuRowPitch;
        case kirpich::IconMenuRow::EXPORT:          return kLibraryGroupY + 3 * kMenuRowPitch;
    }
    return kEditGroupY;
}

// The row of `page` under a pixel of the screen, or nothing. A row is the screen's whole width and its pitch high,
// so two rows in a group have nothing between them.
[[nodiscard]] constexpr std::optional<kirpich::IconMenuRow> menuRowAt(int x, int y,
                                                                       kirpich::IconMenuPage page) noexcept {
    if (x < 0 || x >= kScreenWidth) {
        return std::nullopt;
    }
    for (std::size_t i = 0; i < kirpich::kIconMenuRowCount; ++i) {
        const auto row = static_cast<kirpich::IconMenuRow>(i);
        if (kirpich::pageOf(row) != page) {
            continue;
        }
        const int top = menuRowY(row) - (kMenuRowPitch - kGlyph) / 2;
        if (y >= top && y < top + kMenuRowPitch) return row;
    }
    return std::nullopt;
}

// Whether a pixel of the screen turns `page` to the other: within kMenuArrowReach of the page's arrow's cell.
[[nodiscard]] constexpr bool menuPageArrowAt(int x, int y, kirpich::IconMenuPage page) noexcept {
    const int arrowX = page == kirpich::IconMenuPage::FIRST ? kMenuRightArrowX : kMenuLeftArrowX;
    return x >= arrowX - kMenuArrowReach && x < arrowX + kGlyph + kMenuArrowReach &&
           y >= kMenuHeadingY - kMenuArrowReach && y < kMenuHeadingY + kGlyph + kMenuArrowReach;
}

// What the questions ask. Each one's title is the row that raised it: `revert`, `exit` and `import icon` warn that
// the icon is not saved, and `clear` says what it does.
inline constexpr std::string_view kQuestionFirstLine  = "your icon is";
inline constexpr std::string_view kQuestionSecondLine = "not saved";
inline constexpr std::string_view kClearFirstLine     = "erase";
inline constexpr std::string_view kClearSecondLine    = "the canvas";

// The question `import icon` asks of an icon read in: titled with its row, one line, and the two places it can go,
// stacked, named as the edit profile menu names the two screens.
inline constexpr std::string_view kImportWhereLine    = "import where?";
inline constexpr std::string_view kImportToEditorWord  = profile::kIconEditorWord;
inline constexpr std::string_view kImportToLibraryWord = profile::kIconLibraryWord;

// The notice `import icon` shows when the file chosen holds no icon the game can read, beside the warning icon
// (WarningNotice, render/components/warning_notice.h).
inline constexpr std::array<std::string_view, 2> kImportFailedLines{"could not read", "that icon"};

// ── The controls page ───────────────────────────────────────────────────────────────────────────

// A row a button: what it is called at kHelpNameX and what it does at kHelpDoesX, kHelpRowPitch apart. The two
// shoulders are named as they are printed on the player's controller (padButtonName), so their rows hold no name,
// and the palette's row shows the two arrows that step it.
struct HelpRow {
    std::string_view name;
    std::string_view does;
};
inline constexpr std::size_t kHelpArrowsRow = 4;
inline constexpr std::size_t kHelpUndoRow   = 6;
inline constexpr std::size_t kHelpRedoRow   = 7;

inline constexpr std::array<HelpRow, 10> kHelpRows{{
    {"d-pad", "move"},
    {"a", "use tool"},
    {"b", "next shade"},
    {"select", "toolbar"},
    {"", "palette"},
    {"start", "menu"},
    {"", "undo"},
    {"", "redo"},
    {"click", "use tool"},
    {"r-click", "next shade"},
}};

inline constexpr std::string_view kHelpHeading  = kControlsWord;
inline constexpr int              kHelpHeadingY = 4;
inline constexpr int              kHelpNameX    = 8;
inline constexpr int              kHelpDoesX    = 76;
inline constexpr int              kHelpFirstY   = 19;
inline constexpr int              kHelpRowPitch = 11;

// What closes the page, under the list, blinking: A the first time, and B as well from the menu.
inline constexpr std::string_view kHelpFirstTimeWord = "a continue";
inline constexpr std::string_view kHelpFromMenuWord  = "b back";
inline constexpr int              kHelpPressY        = 133;

[[nodiscard]] constexpr int helpRowY(std::size_t row) noexcept {
    return kHelpFirstY + static_cast<int>(row) * kHelpRowPitch;
}

// ── Depths ──────────────────────────────────────────────────────────────────────────────────────

// The canvas draws over the backdrop, its pixel grid over it, and the rest over both.
inline constexpr std::int32_t kCanvasZ  = 5;
inline constexpr std::int32_t kGridZ    = 6;
inline constexpr std::int32_t kContentZ = 10;

// ── Checks ──────────────────────────────────────────────────────────────────────────────────────

static_assert(kHeadingY + kGlyph <= kCanvasY, "the heading runs into the canvas");
static_assert(kAsteriskX + kGlyph <= kScreenWidth, "the asterisk runs off the screen");
static_assert(kCanvasY + kCanvasSide <= kScreenHeight, "the canvas runs off the screen");
static_assert(systems::kBackButtonWidth <= kHeadingX, "the menu button runs into the heading");
static_assert(systems::kBackButtonY == kHeadingY, "the menu button is off the heading's line");
static_assert(systems::kBackButtonHeight <= kCanvasY, "the menu button's corner reaches the canvas");
static_assert(kAsteriskX + kGlyph <= kUndoArrowX, "the asterisk runs into the undo arrow");
static_assert(kRedoArrowX + kGlyph <= kScreenWidth, "the redo arrow runs off the screen");
static_assert(2 * (kUndoArrowX - kSidebarX) + 2 * kGlyph + kArrowGap == kSidebarWidth,
              "the arrows are not centered over the sidebar");
static_assert(kIconSide + 2 * kMarkerMargin <= kSidebarWidth, "the brackets run out of the sidebar");
static_assert(2 * kMarkerMargin <= kIconGap, "one item's brackets run into the next item's");
static_assert(static_cast<int>(kDividerRun.size()) * kGlyph == kIconSide, "the divider is not an icon wide");
static_assert(iconY(kirpich::SidebarItem::FILL) + kIconSide + kMarkerMargin <= kDividerY &&
                  kDividerY < iconY(kirpich::SidebarItem::PALETTE) - kMarkerMargin,
              "the divider touches an item's brackets");
static_assert(kIconFirstY - kMarkerMargin >= kHeadingY + kGlyph, "the brackets run into the heading");
static_assert(iconY(kirpich::SidebarItem::PALETTE) + kIconSide + kMarkerMargin <= kStopTextY,
              "the palette's brackets run into its number");

// Whether a rectangle of a picture holds no ink, so color can fill it without covering any.
[[nodiscard]] constexpr bool blankIn(const PictureArt& art, int x, int y, int w, int h) noexcept {
    for (int row = y; row < y + h; ++row) {
        for (int col = x; col < x + w; ++col) {
            if (art[static_cast<std::size_t>(row)][static_cast<std::size_t>(col)] != '.') return false;
        }
    }
    return true;
}
static_assert([] {
    for (const DotOffset& dot : kPaletteDots) {
        if (!blankIn(kPaletteArt, dot.x, dot.y, kDotSide, kDotSide)) return false;
    }
    for (const PaintSpan& span : kPaintSpans) {
        const PictureArt& art = span.item == kirpich::SidebarItem::PENCIL    ? kPencilArt
                                : span.item == kirpich::SidebarItem::DROPPER ? kDropperArt
                                                                             : kFillArt;
        if (!blankIn(art, span.x, span.y, span.w, span.h)) return false;
    }
    return true;
}(), "a colored part covers some of its icon's ink");
static_assert(itemAt(kIconX, kStopTextY) == kirpich::SidebarItem::PALETTE &&
                  itemAt(kIconX, kStopTextY + kGlyph - 1) == kirpich::SidebarItem::PALETTE,
              "the palette's number is another item's");
static_assert(kStopTextLength * kGlyph <= kSidebarWidth, "the palette's number runs out of the sidebar");
static_assert(kStopTextY + kGlyph <= iconY(kirpich::SidebarItem::GRID) - kMarkerMargin,
              "the palette's number runs into the grid's brackets");
static_assert(iconY(kirpich::SidebarItem::GRID) + kIconSide + kMarkerMargin <= kScreenHeight,
              "the grid's brackets run off the screen");
static_assert(kMenuHeadingY + kGlyph <= kEditGroupY, "the heading runs into the menu");
static_assert(menuRowY(kirpich::IconMenuRow::CLEAR) + kGlyph <= kFileGroupY,
              "the edit rows run into the file heading");
static_assert(menuRowY(kirpich::IconMenuRow::EXIT) + kGlyph <= kHelpGroupY,
              "the file rows run into the help heading");
static_assert([] {
    for (const HelpRow& row : kHelpRows) {
        if (kHelpNameX + (static_cast<int>(row.name.size()) + 1) * kGlyph > kHelpDoesX ||
            kHelpDoesX + static_cast<int>(row.does.size()) * kGlyph > kScreenWidth) {
            return false;
        }
    }
    return true;
}(), "a controls row runs into itself or off the screen");
static_assert(kHelpHeadingY + kGlyph <= kHelpFirstY, "the controls heading runs into the list");
static_assert(helpRowY(kHelpRows.size() - 1) + kGlyph <= kHelpPressY, "the list runs into the way out");
static_assert(kHelpPressY + kGlyph <= kScreenHeight, "the way out runs off the screen");
static_assert(menuRowY(kirpich::IconMenuRow::CONTROLS) + kGlyph <= kScreenHeight,
              "the menu runs off the screen");
static_assert(kMenuRowX + static_cast<int>(kSaveToLibraryWord.size()) * kGlyph <= kScreenWidth,
              "the second page's longest row runs off the screen");
static_assert(menuRowY(kirpich::IconMenuRow::EXPORT) + kGlyph <= kScreenHeight,
              "the second page runs off the screen");
static_assert(kMenuRightArrowX + kGlyph <= kScreenWidth, "the right page arrow runs off the screen");
static_assert(kWarningNoticeTextX + static_cast<int>(kImportFailedLines[0].size()) * kWarningNoticeGlyphPitch <=
                  kScreenWidth,
              "the import notice's first line runs off the screen");
static_assert(kMenuLeftArrowX >= systems::kBackButtonWidth, "the left page arrow stands on the back arrow's corner");
static_assert(kMenuHeadingY + kGlyph + kMenuArrowReach <= menuRowY(kirpich::IconMenuRow::UNDO) -
                                                              (kMenuRowPitch - kGlyph) / 2,
              "a page arrow's reach runs into the first row");
static_assert(kirpich::pageOf(kirpich::IconMenuRow::CONTROLS) == kirpich::IconMenuPage::FIRST &&
                  kirpich::pageOf(kirpich::IconMenuRow::SAVE_TO_LIBRARY) == kirpich::IconMenuPage::SECOND,
              "a row is on the wrong page");

}  // namespace kirpich::render::icon_editor
