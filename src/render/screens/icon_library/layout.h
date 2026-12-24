#pragma once

// Where the icon library puts things, in viewport pixels, and every word it draws.
//
// Two screens. The sets screen is the `icon library` heading over its two rows, `built-in` and `custom`, standing
// where the edit profile menu stands its rows (render/screens/profile/layout.h), with the menu's cursor before the
// one it is on. The grid is the set's name as its heading over a page of that set's icons, six across and four
// down, filled a row at a time from the left; the corner brackets stand around the icon the cursor is on; an arrow
// pointing up stands just over the icons while a page lies above, and one pointing down just under them while one
// lies below. On both, the shared back arrow stands above the heading at the left, whose place is its own
// (systems/back_button.h). The checks at the bottom keep everything inside the screen and clear of the rest. Shared
// by the screen function, by the logic, which finds what the mouse is over with setRowAt, slotAt and pageArrowAt,
// and by the tests that read it back.
//
// The words are lowercase in the source, as every string the font draws: the font draws capitals.

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>

#include "render/screens/icon_library/icon_library_state.h"  // IconLibraryChoice
#include "render/screens/profile/layout.h"                   // the edit profile menu's rows and cursor
#include "state/player_profile.h"                            // kProfileIconSide
#include "systems/back_button.h"                             // the back arrow's place

namespace kirpich::render::icon_library {

inline constexpr int kScreenWidth  = 160;
inline constexpr int kScreenHeight = 144;

// A glyph's side, and so the distance from one character of a run to the next.
inline constexpr int kGlyph = 8;

// Each screen's heading, centered on the line the profile screens' headings stand on: the sets screen's
// `icon library`, and the grid's the name of its set.
inline constexpr int              kHeadingY    = 16;
inline constexpr std::string_view kHeading     = "icon library";
inline constexpr std::string_view kBuiltInWord = "built-in";
inline constexpr std::string_view kCustomWord  = "custom";

// A set's name, which is its row on the sets screen and its grid's heading.
[[nodiscard]] constexpr std::string_view libraryWord(kirpich::IconLibraryChoice choice) noexcept {
    return choice == kirpich::IconLibraryChoice::CUSTOM ? kCustomWord : kBuiltInWord;
}

// A run of text's left edge, centered across the screen.
[[nodiscard]] constexpr int centeredX(std::string_view text) noexcept {
    return (kScreenWidth - static_cast<int>(text.size()) * kGlyph) / 2;
}

// ── The sets screen ─────────────────────────────────────────────────────────────────────────────

// Its two rows, `built-in` over `custom`, from the edit profile menu's first line and a line apart, at its row
// column, with its cursor at its cursor column.
inline constexpr int              kSetRowX      = profile::kRowX;
inline constexpr int              kSetCursorX   = profile::kCursorX;
inline constexpr std::string_view kSetCursor    = profile::kCursor;
inline constexpr int              kSetFirstRowY = profile::kEditRowFirstY;
inline constexpr int              kSetRowPitch  = profile::kEditRowPitch;

[[nodiscard]] constexpr int setRowY(kirpich::IconLibraryChoice choice) noexcept {
    return kSetFirstRowY + static_cast<int>(choice) * kSetRowPitch;
}

// The set whose row is under a pixel of the screen, or nothing. A row is the screen's whole width and its pitch
// high, so the two have nothing between them, as the edit profile menu's rows are read (profile::editRowAt).
[[nodiscard]] constexpr std::optional<kirpich::IconLibraryChoice> setRowAt(int x, int y) noexcept {
    if (x < 0 || x >= kScreenWidth) {
        return std::nullopt;
    }
    for (int i = 0; i < kirpich::kIconLibraryChoiceCount; ++i) {
        const auto choice = static_cast<kirpich::IconLibraryChoice>(i);
        const int  top    = setRowY(choice) - (kSetRowPitch - kGlyph) / 2;
        if (y >= top && y < top + kSetRowPitch) return choice;
    }
    return std::nullopt;
}

// ── The grid ────────────────────────────────────────────────────────────────────────────────────

// How far outside the icon the cursor is on its brackets stand, as the icon editor's sidebar's do.
inline constexpr int kSelectMargin = 2;

// A slot holds one icon at its own size. The gap between two slots is the one between the icon editor's
// sidebar items. Six across and four down are a page: as many as fit with a margin at each end no narrower than
// that gap, and the page arrows above and below.
inline constexpr int         kSlotSide       = kirpich::kProfileIconSide;
inline constexpr int         kSlotGap        = 8;
inline constexpr int         kSlotPitch      = kSlotSide + kSlotGap;
inline constexpr std::size_t kLibraryColumns = 6;
inline constexpr std::size_t kLibraryRows    = 4;
inline constexpr std::size_t kPageIcons      = kLibraryColumns * kLibraryRows;

// The grid's size, and its top-left corner. It is centered across the screen.
inline constexpr int kGridWidth  = static_cast<int>(kLibraryColumns) * kSlotPitch - kSlotGap;
inline constexpr int kGridHeight = static_cast<int>(kLibraryRows) * kSlotPitch - kSlotGap;
inline constexpr int kGridX      = (kScreenWidth - kGridWidth) / 2;
inline constexpr int kGridY      = 40;

// The page an icon is on, and how many pages `icons` icons take: one at least, so an empty set has a page of none.
[[nodiscard]] constexpr std::size_t pageOf(std::size_t icon) noexcept { return icon / kPageIcons; }
[[nodiscard]] constexpr std::size_t pageCount(std::size_t icons) noexcept {
    return icons == 0 ? 1 : (icons + kPageIcons - 1) / kPageIcons;
}

// A slot's top-left corner. Slots are a page's places, counted from 0 along each row, from the top one down.
[[nodiscard]] constexpr int slotX(std::size_t slot) noexcept {
    return kGridX + static_cast<int>(slot % kLibraryColumns) * kSlotPitch;
}
[[nodiscard]] constexpr int slotY(std::size_t slot) noexcept {
    return kGridY + static_cast<int>(slot / kLibraryColumns) * kSlotPitch;
}

// The slot under a pixel of the screen, or nothing off the grid. Each slot reaches half the gap past its
// icon on every side, so there is no dead space between two of them.
[[nodiscard]] constexpr std::optional<std::size_t> slotAt(int x, int y) noexcept {
    const int fromLeft = x - (kGridX - kSlotGap / 2);
    const int fromTop  = y - (kGridY - kSlotGap / 2);
    if (fromLeft < 0 || fromTop < 0 || fromLeft >= static_cast<int>(kLibraryColumns) * kSlotPitch ||
        fromTop >= static_cast<int>(kLibraryRows) * kSlotPitch) {
        return std::nullopt;
    }
    return static_cast<std::size_t>(fromTop / kSlotPitch) * kLibraryColumns +
           static_cast<std::size_t>(fromLeft / kSlotPitch);
}

// The page arrows: on the grid's middle column, the up arrow kPageArrowGap over the icons' top and the down arrow
// as far under their bottom.
inline constexpr int kPageArrowGap   = 4;
inline constexpr int kPageArrowX     = kGridX + kGridWidth / 2 - kGlyph / 2;
inline constexpr int kPageUpArrowY   = kGridY - kPageArrowGap - kGlyph;
inline constexpr int kPageDownArrowY = kGridY + kGridHeight + kPageArrowGap;

// A click turns the page within kPageArrowReach of an arrow's cell across, and from the edge of the slots' reach to
// kPageArrowReach past the arrow's far side up and down, so it is easier to hit than it is big and never takes a
// pixel a slot reaches. -1 for the up arrow, +1 for the down arrow, 0 elsewhere; drawn or not.
inline constexpr int kPageArrowReach = 2;

[[nodiscard]] constexpr int pageArrowAt(int x, int y) noexcept {
    if (x < kPageArrowX - kPageArrowReach || x >= kPageArrowX + kGlyph + kPageArrowReach) {
        return 0;
    }
    const int slotsTop    = kGridY - kSlotGap / 2;
    const int slotsBottom = slotsTop + static_cast<int>(kLibraryRows) * kSlotPitch;
    if (y >= kPageUpArrowY - kPageArrowReach && y < slotsTop) return -1;
    if (y >= slotsBottom && y < kPageDownArrowY + kGlyph + kPageArrowReach) return +1;
    return 0;
}

// ── The questions ───────────────────────────────────────────────────────────────────────────────

// What the screen asks, under the `icon library` heading, before a pick replaces an icon the player drew, and
// before a kept icon goes. The second question is one line.
inline constexpr std::string_view kReplaceFirstLine  = "replace";
inline constexpr std::string_view kReplaceSecondLine = "your icon";
inline constexpr std::string_view kDeleteFirstLine   = "delete icon?";
inline constexpr std::string_view kDeleteSecondLine  = "";

// The content draws over the backdrop, and the page arrows over the content's text.
inline constexpr std::int32_t kLibraryContentZ = 10;
inline constexpr std::int32_t kPageArrowZ      = 30;

// ── Checks ──────────────────────────────────────────────────────────────────────────────────────

static_assert(systems::kBackButtonHeight <= kHeadingY, "the back arrow's corner reaches the heading");
static_assert(kHeadingY + kGlyph <= kSetFirstRowY, "the heading runs into the sets screen's rows");
static_assert(setRowAt(0, setRowY(kirpich::IconLibraryChoice::BUILT_IN)) == kirpich::IconLibraryChoice::BUILT_IN &&
                  setRowAt(kScreenWidth - 1, setRowY(kirpich::IconLibraryChoice::CUSTOM) + kGlyph - 1) ==
                      kirpich::IconLibraryChoice::CUSTOM &&
                  !setRowAt(kScreenWidth, setRowY(kirpich::IconLibraryChoice::CUSTOM)),
              "a set's row is not where the mouse finds it");
static_assert(kHeadingY + kGlyph <= kPageUpArrowY - kPageArrowReach, "the heading runs into the up arrow's reach");
static_assert(kPageUpArrowY + kGlyph + kPageArrowGap == kGridY, "the up arrow does not stand its gap over the grid");
static_assert(kPageUpArrowY + kGlyph <= kGridY - kSlotGap / 2, "the up arrow is inside the slots' reach");
static_assert(kPageDownArrowY + kGlyph <= kScreenHeight, "the down arrow runs off the screen");
static_assert(kGridX >= kSlotGap && kGridX + kGridWidth + kSlotGap <= kScreenWidth,
              "the grid's margins are narrower than the gap between its slots");
static_assert(2 * kSelectMargin <= kSlotGap, "one slot's brackets run into the next slot's");
static_assert(kSelectMargin < kPageArrowGap, "the top row's brackets run into the up arrow");
static_assert(slotAt(slotX(0), slotY(0)) == std::size_t{0} &&
                  slotAt(slotX(kPageIcons - 1), slotY(kPageIcons - 1)) == kPageIcons - 1,
              "a slot is not where the mouse finds it");
static_assert(pageArrowAt(kPageArrowX, kPageUpArrowY) == -1 && pageArrowAt(kPageArrowX, kPageDownArrowY) == +1 &&
                  !slotAt(kPageArrowX, kPageUpArrowY) && !slotAt(kPageArrowX, kPageDownArrowY),
              "a page arrow is not where the mouse finds it, or a slot reaches it");
static_assert(pageCount(0) == 1 && pageCount(kPageIcons) == 1 && pageCount(kPageIcons + 1) == 2,
              "the pages do not count the icons");

}  // namespace kirpich::render::icon_library
