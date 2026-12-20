#pragma once

// Where the countdown before a two-player round puts its words inside a field, in pixels, and the words it
// draws.
//
// The words stack as the one-player pause message does: `get` over a dotted rule, `ready` over a dotted rule,
// and the count's digit under them. Each word, and the digit, is centered across the field's ten columns, and each rule is one tile under each of its word's glyphs. A field is named by its
// first pixel; the round's own field and the other player's, in the two-player picture, are the two below.
// Shared by the component and by the tests that read it back.
//
// The words are lowercase in the source, as every string the font draws: the font draws capitals.

#include <cstddef>
#include <cstdint>
#include <string_view>

#include "render/opponent_field.h"       // kOpponentFieldX, kFieldFrameLeftCol
#include "state/playing_field_state.h"   // kPlayingFieldCols, kPlayingFieldOriginCol

namespace kirpich::render::get_ready {

inline constexpr int kGlyph = 8;

// The field's width: ten columns.
inline constexpr int kFieldWidth = static_cast<int>(kirpich::kPlayingFieldCols) * kGlyph;

// The first pixel of the round's own field, and of the other player's beside it.
inline constexpr int kOwnFieldX   = static_cast<int>(kirpich::kPlayingFieldOriginCol) * kGlyph;
inline constexpr int kOtherFieldX = kOpponentFieldX + kGlyph;

inline constexpr std::string_view kGetWord   = "get";
inline constexpr std::string_view kReadyWord = "ready";

inline constexpr int kGetWordY   = 24;
inline constexpr int kReadyWordY = 40;
inline constexpr int kCountY     = 72;

// How far under its word's top a rule stands: on the next row.
inline constexpr int kRuleDrop = 8;

// The dotted rule the pause message draws under each of its words.
inline constexpr std::uint8_t kRuleTile = 0x29;

// The x at which `word` stands centered across the field whose first pixel is `fieldX`.
[[nodiscard]] constexpr int fieldWordX(int fieldX, std::string_view word) noexcept {
    return fieldX + (kFieldWidth - static_cast<int>(word.size()) * kGlyph) / 2;
}

// The top of the field's bottom row, which the floor takes once the round is revealed.
inline constexpr int kFieldBottomRowY = 17 * kGlyph;

static_assert(static_cast<int>(kReadyWord.size()) * kGlyph <= kFieldWidth, "`ready` is wider than a field");
static_assert(kGetWordY + kRuleDrop + kGlyph <= kReadyWordY, "`get`'s rule runs into `ready`");
static_assert(kReadyWordY + kRuleDrop + kGlyph <= kCountY, "`ready`'s rule runs into the count");
static_assert(kCountY + kGlyph <= kFieldBottomRowY, "the count runs into the field's bottom row");
static_assert(kOwnFieldX == 16 && kOtherFieldX == 168, "the two fields are the round's own");
static_assert(kOtherFieldX == kOpponentFieldX + (static_cast<int>(kirpich::kPlayingFieldOriginCol) -
                                                 kFieldFrameLeftCol) * kGlyph,
              "the other field starts one column into its frame");

}  // namespace kirpich::render::get_ready
