#pragma once

// Where the DMG screen puts things, in viewport pixels.
//
// Every position here is a pixel. The up arrow is the shared page arrow
// (render/components/page_arrows.h) and stands where every screen in the settings family draws its
// own. The preview is two shared components with their own geometry - PiecePreview's seven pieces and
// PreviewBackdrop's brick walls, the one part of the screen laid out by cell - and the checks at the
// bottom keep the heading, the rows, the band and the sliding piece clear of them and of each other.
// Shared by the screen function and by the tests that read it back.
//
// The seven rows stand kRowPitch apart from kFirstRowY, directly under the heading, each a label and a
// selector - the left arrow, the value, the right arrow - in the same columns on every row; the band
// is the walls' interior below them; the sliding piece runs along the band's bottom edge.

#include <cstdint>
#include <optional>
#include <string_view>

#include <kirpich/piece_kind.h>

#include "render/components/piece_preview.h"     // kPiecePreviewFirstRowY, kPiecePreviewSecondRowY
#include "render/components/preview_backdrop.h"  // kPreviewWallLeftX, kPreviewWallRightX
#include "render/components/selector.h"         // SelectorLayout
#include "render/screens/dmg_screen/dmg_screen_state.h"
#include "systems/settings_screen.h"  // kPageArrowCol, kPageUpArrowRow

namespace kirpich::render::dmg_screen {

inline constexpr int kScreenWidth  = 160;
inline constexpr int kScreenHeight = 144;

// A glyph's side, and so the distance from one character of a run to the next.
inline constexpr int kGlyph = 8;

// The heading, centered as eight glyphs on the palette editor's heading line.
inline constexpr std::string_view kHeading  = "dmg mode";
inline constexpr int              kHeadingX = 48;
inline constexpr int              kHeadingY = 16;

// The rows' words: the selection row's label and its three values, the five parts' labels and their
// two values, and the contrast row's label; the contrast reads its number, 0 to 10.
inline constexpr std::string_view kEnabledLabel  = "enabled";
inline constexpr std::string_view kOffValue      = "off";
inline constexpr std::string_view kAllValue      = "all";
inline constexpr std::string_view kCustomValue   = "custom";
inline constexpr std::string_view kTintLabel     = "tint";
inline constexpr std::string_view kGhostLabel    = "ghost";
inline constexpr std::string_view kGridLabel     = "grid";
inline constexpr std::string_view kShadowLabel   = "shadow";
inline constexpr std::string_view kTextureLabel  = "texture";
inline constexpr std::string_view kContrastLabel = "contrast";
inline constexpr std::string_view kOnValue       = "on";

// The rows: a label from kLabelX, the cursor before it, and the selector, placed so the right arrow
// ends at the right wall and the longest value, `custom`, fills the space between the arrows.
inline constexpr int kLabelX      = 24;
inline constexpr int kCursorX     = 8;
inline constexpr int kFirstRowY   = 24;
inline constexpr int kRowPitch    = 8;
inline constexpr int kLeftArrowX  = 88;
inline constexpr int kValueX      = 96;
inline constexpr int kRightArrowX = 144;

// The preview band: the walls' interior from under the rows to above the screen's bottom row. The
// pieces and the sliding piece stand inside it.
inline constexpr int kBandLeft   = kPreviewWallLeftX + kPreviewBrickSide;
inline constexpr int kBandRight  = kPreviewWallRightX;
inline constexpr int kBandTop    = 80;
inline constexpr int kBandBottom = 136;

// The sliding piece (render/components/sliding_piece.h): the square along the band's bottom edge, its
// track starting at kSlidingPieceTrackX and running kDmgSlideSpan to kSlidingPieceMaxX.
inline constexpr kirpich::PieceKind kSlidingPieceKind   = kirpich::PieceKind::O;
inline constexpr int                kSlidingPieceSide   = 16;
inline constexpr int                kSlidingPieceY      = kBandBottom - kSlidingPieceSide;
inline constexpr int                kSlidingPieceTrackX = kBandLeft;
inline constexpr int                kSlidingPieceMaxX   = kSlidingPieceTrackX + kirpich::kDmgSlideSpan;

// The content draws over the walls; the arrows stand above the glyphs inside it.
inline constexpr std::int32_t kContentZ = 10;
inline constexpr std::int32_t kArrowZ   = 30;

[[nodiscard]] constexpr int rowY(kirpich::DmgScreenRow row) noexcept {
    return kFirstRowY + static_cast<int>(row) * kRowPitch;
}

// The row under the point (x, y), for the mouse: each the screen's whole width and its own line, the lines
// touching one another; nothing above the first or below the last.
[[nodiscard]] constexpr std::optional<kirpich::DmgScreenRow> rowAt(int x, int y) noexcept {
    if (x < 0 || x >= kScreenWidth || y < kFirstRowY) {
        return std::nullopt;
    }
    const int line = (y - kFirstRowY) / kRowPitch;
    if (line >= static_cast<int>(kirpich::kDmgScreenRowCount)) {
        return std::nullopt;
    }
    return static_cast<kirpich::DmgScreenRow>(line);
}

// The up page arrow (render/components/page_arrows.h), for the mouse: its glyph above the heading.
inline constexpr int kUpArrowX = static_cast<int>(kirpich::systems::kPageArrowCol) * kGlyph;
inline constexpr int kUpArrowY = static_cast<int>(kirpich::systems::kPageUpArrowRow) * kGlyph;
[[nodiscard]] constexpr bool upArrowAt(int x, int y) noexcept {
    return x >= kUpArrowX && x < kUpArrowX + kGlyph && y >= kUpArrowY && y < kUpArrowY + kGlyph;
}

// A row's selector (render/components/selector.h), in the columns every row shares.
[[nodiscard]] constexpr SelectorLayout selectorLayout(kirpich::DmgScreenRow row) noexcept {
    return {.labelX      = kLabelX,
            .leftArrowX  = kLeftArrowX,
            .valueX      = kValueX,
            .rightArrowX = kRightArrowX,
            .y           = rowY(row),
            .arrowZ      = kArrowZ};
}

static_assert(kHeadingX >= kBandLeft, "the heading runs into the left wall");
static_assert(kHeadingX + static_cast<int>(kHeading.size()) * kGlyph <= kBandRight,
              "the heading runs into the right wall");
static_assert(kLabelX >= kBandLeft, "a label runs into the left wall");
static_assert(kRightArrowX + kGlyph <= kPreviewWallRightX, "the right arrow stands on the wall");
static_assert(kLabelX + static_cast<int>(kContrastLabel.size()) * kGlyph <= kLeftArrowX,
              "the longest label runs into the left arrow");
static_assert(kEnabledLabel.size() <= kContrastLabel.size(), "contrast is the longest label");
static_assert(kTextureLabel.size() <= kContrastLabel.size(), "contrast is the longest label");
static_assert(kShadowLabel.size() <= kContrastLabel.size(), "contrast is the longest label");
static_assert(kHeadingY + kGlyph <= kFirstRowY, "the first row runs into the heading");
static_assert(kLeftArrowX + kGlyph <= kValueX, "the left arrow runs into the value");
static_assert(kValueX + static_cast<int>(kCustomValue.size()) * kGlyph <= kRightArrowX,
              "the longest value runs into the right arrow");
static_assert(rowY(kirpich::DmgScreenRow::CONTRAST) + kGlyph <= kBandTop,
              "the last row runs into the band");
static_assert(kPiecePreviewFirstRowY >= kBandTop, "the pieces stand above the band");
static_assert(kPiecePreviewSecondRowY + kPiecePreviewShapeSpan <= kSlidingPieceY,
              "the pieces run into the sliding piece");
static_assert(kSlidingPieceMaxX + kSlidingPieceSide <= kBandRight,
              "the sliding piece runs into the right wall");
static_assert(kBandBottom <= kScreenHeight, "the band runs off the bottom of the screen");
static_assert(kUpArrowY + kGlyph <= kHeadingY, "the up arrow runs into the heading");
static_assert(rowAt(kLabelX, rowY(kirpich::DmgScreenRow::ENABLED)) == kirpich::DmgScreenRow::ENABLED &&
                  rowAt(kRightArrowX, rowY(kirpich::DmgScreenRow::CONTRAST) + kGlyph - 1) ==
                      kirpich::DmgScreenRow::CONTRAST &&
                  !rowAt(kLabelX, rowY(kirpich::DmgScreenRow::CONTRAST) + kGlyph) && !rowAt(kLabelX, kHeadingY),
              "the mouse finds each row on its line");

}  // namespace kirpich::render::dmg_screen
