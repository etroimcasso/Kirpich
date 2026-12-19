#pragma once

// Where the countdown before a two-player round puts its words, in viewport pixels, and the words it draws.
//
// `get ready` stands centered with the count's digit centered on the line under it; `go!` stands alone,
// centered between the two lines. The screen is the Game Boy's 160 x 144, centered in the two-player picture.
// Shared by the screen function and by the tests that read it back.
//
// The words are lowercase in the source, as every string the font draws: the font draws capitals.

#include <cstdint>
#include <string_view>

namespace kirpich::render::get_ready {

inline constexpr int kScreenWidth  = 160;
inline constexpr int kScreenHeight = 144;
inline constexpr int kGlyph        = 8;

inline constexpr std::string_view kGetReadyWord = "get ready";
inline constexpr std::string_view kGoWord       = "go!";

inline constexpr int kGetReadyY = 60;
inline constexpr int kCountY    = 76;
inline constexpr int kGoY       = 68;

// The x at which `text` stands centered on the screen.
[[nodiscard]] constexpr int centeredX(std::string_view text) noexcept {
    return (kScreenWidth - static_cast<int>(text.size()) * kGlyph) / 2;
}

// The words draw over the backdrop.
inline constexpr std::int32_t kGetReadyContentZ = 10;

static_assert(kGetReadyY + kGlyph <= kCountY, "`get ready` runs into the count");
static_assert(kCountY + kGlyph <= kScreenHeight, "the count runs off the screen");
static_assert(kGetReadyY < kGoY && kGoY + kGlyph <= kCountY + kGlyph, "`go!` stands between the two lines");
static_assert(static_cast<int>(kGetReadyWord.size()) * kGlyph <= kScreenWidth, "`get ready` is wider than the screen");

}  // namespace kirpich::render::get_ready
