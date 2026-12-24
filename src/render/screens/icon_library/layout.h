#pragma once

// Where the icon library puts things, in viewport pixels, and every word it draws.
//
// The screen is a heading over the selector that chooses the library, `built-in` or `custom`, over a grid of the
// chosen library's icons; the corner brackets stand around the icon the cursor is on, or around the selector's word
// while the cursor is there; and the shared back arrow stands above the heading at the left, whose place is its own
// (systems/back_button.h). The grid fills the screen under the selector, and its icons fill it a row at a time, each
// from the left. The checks at the bottom keep everything inside the screen and clear of the rest. Shared by the
// screen function, by the logic, which finds what the mouse is over with selectorRowAt and slotAt, and by the tests
// that read it back.
//
// The words are lowercase in the source, as every string the font draws: the font draws capitals.

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>

#include "render/components/selector.h"                // SelectorLayout
#include "render/screens/icon_library/icon_library_state.h"  // IconLibraryChoice
#include "state/custom_icons.h"                          // kCustomIconsCapacity
#include "state/player_profile.h"                        // kProfileIconSide
#include "systems/back_button.h"                         // the back arrow's place

namespace kirpich::render::icon_library {

inline constexpr int kScreenWidth  = 160;
inline constexpr int kScreenHeight = 144;

// A glyph's side, and so the distance from one character of a run to the next.
inline constexpr int kGlyph = 8;

// The heading, centered on the line the profile screens' headings stand on.
inline constexpr int              kHeadingY = 16;
inline constexpr std::string_view kHeading  = "icon library";
// A run of text's left edge, centered across the screen.
[[nodiscard]] constexpr int centeredX(std::string_view text) noexcept {
    return (kScreenWidth - static_cast<int>(text.size()) * kGlyph) / 2;
}

inline constexpr int kHeadingX = centeredX(kHeading);

// How far outside what the cursor is on its brackets stand, as the icon editor's sidebar's do.
inline constexpr int kSelectMargin = 2;

// ── The selector ────────────────────────────────────────────────────────────────────────────────

// Under the heading, the library's word, centered, with an arrow a glyph's space before it while `built-in` lies
// that way and one after it while `custom` does, as the profile's page selector stands.
inline constexpr int              kSelectorY   = 28;
inline constexpr std::string_view kBuiltInWord = "built-in";
inline constexpr std::string_view kCustomWord  = "custom";

[[nodiscard]] constexpr std::string_view libraryWord(kirpich::IconLibraryChoice choice) noexcept {
    return choice == kirpich::IconLibraryChoice::CUSTOM ? kCustomWord : kBuiltInWord;
}

// The selector for `choice`, as the shared selector lays it out (render/components/selector.h): no label, the word
// centered, an arrow a glyph's space either side.
[[nodiscard]] constexpr SelectorLayout selectorLayout(kirpich::IconLibraryChoice choice) noexcept {
    const std::string_view word = libraryWord(choice);
    return SelectorLayout{.labelX      = centeredX(word),
                          .leftArrowX  = centeredX(word) - 2 * kGlyph,
                          .valueX      = centeredX(word),
                          .rightArrowX = centeredX(word) + static_cast<int>(word.size()) * kGlyph + kGlyph,
                          .y           = kSelectorY};
}

// Whether a pixel of the screen is on the selector's row: the screen's width, from the top of its brackets to
// their foot.
[[nodiscard]] constexpr bool selectorRowAt(int x, int y) noexcept {
    return x >= 0 && x < kScreenWidth && y >= kSelectorY - kSelectMargin && y < kSelectorY + kGlyph + kSelectMargin;
}

// ── The grid ────────────────────────────────────────────────────────────────────────────────────

// A slot holds one icon at its own size. The gap between two slots is the one between the icon editor's
// sidebar items. Six across and four down are as many as fit with a margin at each end, and at the foot, no
// narrower than that gap.
inline constexpr int         kSlotSide        = kirpich::kProfileIconSide;
inline constexpr int         kSlotGap         = 8;
inline constexpr int         kSlotPitch       = kSlotSide + kSlotGap;
inline constexpr std::size_t kLibraryColumns  = 6;
inline constexpr std::size_t kLibraryRows     = 4;
inline constexpr std::size_t kLibraryCapacity = kLibraryColumns * kLibraryRows;

// The grid's size, and its top-left corner. It is centered across the screen.
inline constexpr int kGridWidth  = static_cast<int>(kLibraryColumns) * kSlotPitch - kSlotGap;
inline constexpr int kGridHeight = static_cast<int>(kLibraryRows) * kSlotPitch - kSlotGap;
inline constexpr int kGridX      = (kScreenWidth - kGridWidth) / 2;
inline constexpr int kGridY      = 44;

// A slot's top-left corner. Slots are counted from 0 along each row, from the top one down.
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

// ── The questions ───────────────────────────────────────────────────────────────────────────────

// What the screen asks, under its own heading, before a pick replaces an icon the player drew, and before a kept
// icon goes. The second question is one line.
inline constexpr std::string_view kReplaceFirstLine  = "replace";
inline constexpr std::string_view kReplaceSecondLine = "your icon";
inline constexpr std::string_view kDeleteFirstLine   = "delete icon?";
inline constexpr std::string_view kDeleteSecondLine  = "";

// The content draws over the backdrop.
inline constexpr std::int32_t kLibraryContentZ = 10;

// ── Checks ──────────────────────────────────────────────────────────────────────────────────────

static_assert(systems::kBackButtonHeight <= kHeadingY, "the back arrow's corner reaches the heading");
static_assert(kHeadingY + kGlyph <= kSelectorY - kSelectMargin, "the heading runs into the selector's brackets");
static_assert(kSelectorY + kGlyph + kSelectMargin <= kGridY - kSelectMargin,
              "the selector's brackets run into the grid's");
static_assert(selectorLayout(kirpich::IconLibraryChoice::CUSTOM).leftArrowX >= 0 &&
                  selectorLayout(kirpich::IconLibraryChoice::BUILT_IN).rightArrowX + kGlyph <= kScreenWidth,
              "a selector's arrow runs off the screen");
static_assert(kLibraryCapacity >= kirpich::kCustomIconsCapacity, "the grid shows fewer icons than a player keeps");
static_assert(kGridX >= kSlotGap && kGridX + kGridWidth + kSlotGap <= kScreenWidth,
              "the grid's margins are narrower than the gap between its slots");
static_assert(kGridY + kGridHeight + kSlotGap <= kScreenHeight,
              "the margin under the grid is narrower than the gap between its slots");
static_assert(2 * kSelectMargin <= kSlotGap, "one slot's brackets run into the next slot's");
static_assert(slotAt(slotX(0), slotY(0)) == std::size_t{0} &&
                  slotAt(slotX(kLibraryCapacity - 1), slotY(kLibraryCapacity - 1)) == kLibraryCapacity - 1,
              "a slot is not where the mouse finds it");

}  // namespace kirpich::render::icon_library
