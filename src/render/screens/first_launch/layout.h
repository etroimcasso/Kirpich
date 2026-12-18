#pragma once

// Where the first-launch screen puts its words and its three choices, in viewport pixels, and which choice
// a pixel of the screen belongs to.
//
// The statement and the question are centered lines kLineStep apart, as a notice's are
// (render/components/notice_lines.h), with kQuestionGap between the two. The choices stand under them in a
// column kChoicePitch apart, with the cursor kCursorGap to the left of the one it is on, as the connection
// menu's rows stand. Shared by the screen function, by the logic, which finds the choice under the mouse with
// choiceAt, and by the tests that read it back.
//
// The words are lowercase in the source, as every string the font draws: the font draws capitals.

#include <array>
#include <optional>
#include <string_view>

#include "state/settings_preset.h"  // SettingsPreset, kSettingsPresetCount

namespace kirpich::render::first_launch {

inline constexpr int kScreenWidth  = 160;
inline constexpr int kScreenHeight = 144;
inline constexpr int kGlyph        = 8;

// The words.
inline constexpr std::string_view kStatement =
    "kirpich provides the original game boy tetris experience with optional enhancements.";
inline constexpr std::string_view kQuestion = "how do you prefer your game?";

// The choices' words, in SettingsPreset's order.
inline constexpr std::array<std::string_view, kirpich::kSettingsPresetCount> kChoiceWords{
    "purist", "original", "enhanced"};

inline constexpr std::string_view kCursor = "-";

// The statement and the question: as many characters to a line as the screen holds, a line kLineStep under
// the last. The statement wraps to kStatementLines lines from kStatementY, and the question to two from
// kQuestionY.
inline constexpr int kLineWidth      = kScreenWidth / kGlyph;
inline constexpr int kLineStep       = 8;
inline constexpr int kStatementY     = 16;
inline constexpr int kStatementLines = 5;
inline constexpr int kQuestionGap    = 12;
inline constexpr int kQuestionY      = kStatementY + kStatementLines * kLineStep + kQuestionGap;
inline constexpr int kQuestionLines  = 2;

// The choices: their words left-aligned at kChoiceX, which centers the longest, the first at kChoiceY and each
// kChoicePitch under the last. The cursor stands kCursorGap to the left of the words.
inline constexpr int kChoiceX     = 48;
inline constexpr int kChoiceY     = 100;
inline constexpr int kChoicePitch = 11;
inline constexpr int kCursorGap   = 2 * kGlyph;
inline constexpr int kCursorX     = kChoiceX - kCursorGap;

// Where a choice's words stand.
[[nodiscard]] constexpr int choiceY(kirpich::SettingsPreset choice) noexcept {
    return kChoiceY + static_cast<int>(choice) * kChoicePitch;
}

// The choice under a pixel of the screen, or nothing. A choice is the screen's whole width and its pitch
// high, so the three have nothing between them.
[[nodiscard]] constexpr std::optional<kirpich::SettingsPreset> choiceAt(int x, int y) noexcept {
    if (x < 0 || x >= kScreenWidth) {
        return std::nullopt;
    }
    for (int i = 0; i < kirpich::kSettingsPresetCount; ++i) {
        const auto choice = static_cast<kirpich::SettingsPreset>(i);
        const int  top    = choiceY(choice) - (kChoicePitch - kGlyph) / 2;
        if (y >= top && y < top + kChoicePitch) return choice;
    }
    return std::nullopt;
}

static_assert(kQuestionY + kQuestionLines * kLineStep <= kChoiceY - kChoicePitch,
              "the question runs into the choices");
static_assert(choiceY(kirpich::SettingsPreset::ENHANCED) + kGlyph <= kScreenHeight,
              "the choices run off the screen");
static_assert(kCursorX >= 0, "the cursor runs off the screen");
static_assert([] {
    for (const std::string_view word : kChoiceWords) {
        if (kChoiceX + static_cast<int>(word.size()) * kGlyph > kScreenWidth) return false;
    }
    return true;
}(), "a choice runs off the screen");
static_assert(kChoicePitch > kGlyph, "the choices run into each other");

}  // namespace kirpich::render::first_launch
