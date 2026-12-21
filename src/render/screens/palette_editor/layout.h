#pragma once

// Where the palette editor puts things, in viewport pixels.
//
// Every position here is a pixel. The up arrow is the shared page arrow
// (render/components/page_arrows.h) and stands where every screen in the settings family draws its
// own. The held preview is two shared components with their own geometry - PalettePreview's words and
// pieces, and PreviewBackdrop's brick walls, the one part of the screen laid out by cell - and the
// checks at the bottom keep the editor's heading clear of both. Shared by the screen function and by
// the tests that read it back.
//
// The four shade rows stand kEntryPitch apart and each value's digits kGlyph apart; an entered value is
// the shared number entry (render/components/number_entry.h), whose arrows stand over and under its
// picked digit. Changing one of those moves everything derived from it and nothing else. The mouse's
// rows, channels and arrows are read from the same positions, below the drawing ones.

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <utility>
#include <string_view>

#include "render/components/number_entry.h"      // NumberEntryLayout, kNumberEntryArrowRise
#include "render/components/palette_preview.h"   // kPalettePreviewWordFirstY, palettePreviewWordsInside
#include "render/components/preview_backdrop.h"  // kPreviewWallLeftX, kPreviewWallRightX
#include "render/components/selector.h"          // SelectorLayout
#include "render/screens/palette_editor/palette_editor_state.h"  // PaletteEditorRow
#include "state/custom_palettes.h"               // ColorChannel, kShadeCount
#include "systems/back_button.h"                 // kBackButtonHeight

namespace kirpich::render::palette_editor {

inline constexpr int kScreenWidth  = 160;
inline constexpr int kScreenHeight = 144;

// A glyph's side, and so the distance from one character of a run to the next.
inline constexpr int kGlyph = 8;

// The heading, centered as fourteen glyphs, and the asterisk in the cell after it while the working
// palette has unsaved changes. The heading never moves for the asterisk.
inline constexpr std::string_view kHeading  = "custom palette";
inline constexpr int              kHeadingX = 24;
inline constexpr int              kHeadingY = 16;
inline constexpr int kAsteriskX = kHeadingX + static_cast<int>(kHeading.size()) * kGlyph;

// The labels of the four rows above the shades, and the cursor before them.
inline constexpr int kLabelX        = 24;
inline constexpr int kActionCursorX = 8;

// The preset row and its selector: the left arrow, the two digits, the right arrow.
inline constexpr int kPresetY           = 32;
inline constexpr int kPresetLeftArrowX  = 104;
inline constexpr int kPresetValueX      = 120;
inline constexpr int kPresetRightArrowX = 152;

// The three action rows.
inline constexpr int kLoadY  = 40;
inline constexpr int kSaveY  = 48;
inline constexpr int kClearY = 56;

// The shade rows: shade `i` stands at kEntryFirstY + i * kEntryPitch, its number at kEntryNumberX and
// its red, green and blue values kChannelPitch apart from kRedX.
inline constexpr int kEntryFirstY  = 72;
inline constexpr int kEntryPitch   = 16;
inline constexpr int kEntryNumberX = 8;
inline constexpr int kRedX         = 24;
inline constexpr int kChannelPitch = 32;
inline constexpr int kValueDigits  = 3;
inline constexpr int kValueWidth   = kValueDigits * kGlyph;

// The cursor stands kValueCursorGap before a value. An entered value's left arrow stands in the same
// place, a glyph before it, and its up and down arrows kNumberEntryArrowRise above and below the digit
// being stepped.
inline constexpr int kValueCursorGap = 8;
inline constexpr int kArrowRise      = kNumberEntryArrowRise;

static_assert(kValueCursorGap == kNumberEntryGlyph,
              "an entered value's left arrow stands where the cursor stood");

// The band: the four shades of the working palette as rectangles kBandWidth wide and kEntryPitch
// tall, abutting down the right of the shade rows.
inline constexpr int kBandX     = 120;
inline constexpr int kBandWidth = 16;

// The hint, while a value is entered.
inline constexpr std::string_view kHint  = "a confirms b cancels";
inline constexpr int              kHintX = 0;
inline constexpr int              kHintY = 136;

// The content draws over the backdrop; the arrows stand above the glyphs inside it. The held preview's
// layer stands at the same depth as the content it replaces.
inline constexpr std::int32_t kContentZ = 10;
inline constexpr std::int32_t kArrowZ   = 30;

[[nodiscard]] constexpr int entryY(std::size_t shade) noexcept {
    return kEntryFirstY + static_cast<int>(shade) * kEntryPitch;
}

[[nodiscard]] constexpr int valueX(kirpich::ColorChannel channel) noexcept {
    return kRedX + static_cast<int>(channel) * kChannelPitch;
}

inline constexpr int kLastEntryY = entryY(kirpich::kShadeCount - 1);
inline constexpr int kBlueX      = valueX(kirpich::ColorChannel::BLUE);

// Where the entered value of `shade`'s `channel` stands.
[[nodiscard]] constexpr NumberEntryLayout valueLayout(std::size_t shade,
                                                      kirpich::ColorChannel channel) noexcept {
    return NumberEntryLayout{.x = valueX(channel), .y = entryY(shade)};
}

static_assert(kAsteriskX + kGlyph <= kScreenWidth, "the asterisk runs off the screen");
static_assert(kPresetRightArrowX + kGlyph <= kScreenWidth, "the preset's right arrow runs off");
static_assert(kEntryFirstY - kArrowRise >= kClearY + kGlyph,
              "the first shade's up arrow runs into the clear row");
static_assert(kLastEntryY + kArrowRise + kGlyph <= kHintY,
              "the last shade's down arrow runs into the hint");
static_assert(kBlueX + kValueWidth + kGlyph <= kBandX,
              "the blue value's right arrow runs into the band");
static_assert(kBandX + kBandWidth <= kScreenWidth, "the band runs off the screen");
static_assert(kEntryFirstY + static_cast<int>(kirpich::kShadeCount) * kEntryPitch <= kHintY,
              "the band runs into the hint");
static_assert(kHintX + static_cast<int>(kHint.size()) * kGlyph <= kScreenWidth,
              "the hint runs off the screen");
static_assert(kHintY + kGlyph <= kScreenHeight, "the hint runs off the bottom of the screen");

// ── The mouse ─────────────────────────────────────────────────────────────────────────────────────

// A row of the four above the shades is its line, the screen's width across. A shade row is kEntryPitch
// tall, centered on its line, so the four meet with no dead space between them.
inline constexpr int kShadeRowRise = (kEntryPitch - kGlyph) / 2;

[[nodiscard]] constexpr int shadeRowTop(std::size_t shade) noexcept {
    return entryY(shade) - kShadeRowRise;
}

// The row under a pixel of the screen, or nothing off the rows.
[[nodiscard]] constexpr std::optional<kirpich::PaletteEditorRow> paletteEditorRowAt(int x,
                                                                                    int y) noexcept {
    using kirpich::PaletteEditorRow;
    if (x < 0 || x >= kScreenWidth) {
        return std::nullopt;
    }
    constexpr std::array kLines{std::pair{kPresetY, PaletteEditorRow::PRESET},
                                std::pair{kLoadY, PaletteEditorRow::LOAD},
                                std::pair{kSaveY, PaletteEditorRow::SAVE},
                                std::pair{kClearY, PaletteEditorRow::CLEAR}};
    for (const auto& [lineY, row] : kLines) {
        if (y >= lineY && y < lineY + kGlyph) {
            return row;
        }
    }
    for (std::size_t shade = 0; shade < kirpich::kShadeCount; ++shade) {
        if (y >= shadeRowTop(shade) && y < shadeRowTop(shade) + kEntryPitch) {
            return static_cast<PaletteEditorRow>(static_cast<std::size_t>(PaletteEditorRow::SHADE_1) +
                                                 shade);
        }
    }
    return std::nullopt;
}

// The channel whose value is under a pixel's column on a shade row: its three digits and the gap before
// them, where the cursor stands. Nothing left of red or right of blue.
[[nodiscard]] constexpr std::optional<kirpich::ColorChannel> channelAt(int x) noexcept {
    for (std::size_t c = 0; c < kirpich::kColorChannelCount; ++c) {
        const auto channel = static_cast<kirpich::ColorChannel>(c);
        if (x >= valueX(channel) - kValueCursorGap && x < valueX(channel) + kValueWidth) {
            return channel;
        }
    }
    return std::nullopt;
}

// The preset selector, the shared selector (render/components/selector.h): a click on one of its arrows steps
// the preset that way, and a click anywhere else on its row cycles it to the next slot, 99 round to 1.
inline constexpr SelectorLayout kPresetLayout{.labelX      = kLabelX,
                                              .leftArrowX  = kPresetLeftArrowX,
                                              .valueX      = kPresetValueX,
                                              .rightArrowX = kPresetRightArrowX,
                                              .y           = kPresetY,
                                              .arrowZ      = kArrowZ};

static_assert(kPresetY >= systems::kBackButtonHeight, "the preset row reaches the back arrow's corner");
static_assert(kLoadY == kPresetY + kGlyph && kSaveY == kLoadY + kGlyph && kClearY == kSaveY + kGlyph,
              "the four rows above the shades meet with no gap and no overlap");
static_assert(shadeRowTop(0) >= kClearY + kGlyph, "the first shade row reaches the clear row");
static_assert(shadeRowTop(kirpich::kShadeCount - 1) + kEntryPitch <= kHintY,
              "the last shade row reaches the hint");
static_assert(kRedX - kValueCursorGap >= kEntryNumberX + kGlyph,
              "the red value's column reaches the shade's number");
static_assert(kBlueX + kValueWidth <= kBandX, "the blue value's column reaches the band");

// The held preview: the heading and its asterisk where the editor draws them, over PreviewBackdrop's
// walls, then PalettePreview's words and pieces.
static_assert(kPalettePreviewWordFirstY >= kHeadingY + kGlyph,
              "the first preview word runs into the heading");
static_assert(kHeadingX >= kPreviewWallLeftX + kPreviewBrickSide,
              "the heading runs into the left wall");
static_assert(kAsteriskX + kGlyph <= kPreviewWallRightX, "the asterisk runs into the right wall");
static_assert(palettePreviewWordsInside(kPreviewWallLeftX + kPreviewBrickSide, kPreviewWallRightX),
              "a preview word runs into a wall");

}  // namespace kirpich::render::palette_editor
