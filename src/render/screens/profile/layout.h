#pragma once

// Where the profile screens put things, in viewport pixels, and every word they draw.
//
// Every position here is a pixel. The Profile screen is a heading, the icon centered under it, rows with
// a label at the left and a value ending at the right, and `edit profile`; the edit profile menu is a
// heading over three rows and, under a heading of its own, a fourth; the name screen is a title over the
// username's places. The checks at the bottom keep them inside the screen and clear of each other. Shared
// by the screen function and by the tests that read it back.
//
// The words are lowercase in the source, as every string the font draws: the font draws capitals.

#include <cstdint>
#include <string_view>

#include "render/components/glyphs.h"              // PixelOffset, kUnderlineDrop
#include "render/components/player_card.h"         // kScoreWord
#include "render/components/text_field.h"          // TextFieldLayout, kTextFieldArrowRise, kTextFieldUnderscore
#include "render/screens/profile/profile_state.h"  // EditProfileRow
#include "state/player_profile.h"                  // kProfileIconSide, kUsernameLength

namespace kirpich::render::profile {

inline constexpr int kScreenWidth  = 160;
inline constexpr int kScreenHeight = 144;

// A glyph's side, and so the distance from one character of a run to the next.
inline constexpr int kGlyph = 8;

// ── The headings ────────────────────────────────────────────────────────────────────────────────

// Each screen's heading, centered on the heading line. The name screen's is the row that raised it.
inline constexpr int              kHeadingY           = 16;
inline constexpr std::string_view kProfileHeading     = "profile";
inline constexpr std::string_view kEditProfileHeading = "edit profile";
inline constexpr std::string_view kUsernameTitle      = "username";

[[nodiscard]] constexpr int centeredX(std::string_view text) noexcept {
    return (kScreenWidth - static_cast<int>(text.size()) * kGlyph) / 2;
}

// The rows the cursor stands on - `edit profile` and the menu's three - start at kRowX, with the cursor
// a glyph clear of them at kCursorX, where the connect screens' rows and cursor stand.
inline constexpr std::string_view kCursor  = "-";
inline constexpr int              kCursorX = 8;
inline constexpr int              kRowX    = 24;

// ── The profile ─────────────────────────────────────────────────────────────────────────────────

// The icon's top-left corner, centered.
inline constexpr int kIconX = (kScreenWidth - kirpich::kProfileIconSide) / 2;
inline constexpr int kIconY = 28;

// What the profile shows: a label starts at kLabelX and its value ends at kValueEndX, which is where the
// statistics pages' values end.
inline constexpr int kLabelX    = 16;
inline constexpr int kValueEndX = 152;

[[nodiscard]] constexpr int valueX(std::string_view text) noexcept {
    return kValueEndX - static_cast<int>(text.size()) * kGlyph;
}

// The username, the words the three figures stand under, centered and underlined, the figures, and the one
// row the cursor stands on.
inline constexpr int kUsernameRowY     = 52;
inline constexpr int kGroupLineY       = 68;
inline constexpr int kScoreRowY        = 80;
inline constexpr int kAchievementsRowY = 92;
inline constexpr int kPlayTimeRowY     = 104;
inline constexpr int kEditProfileRowY  = 124;

// The underline of kAllTimeWord stands a pixel clear of the letters, as the title screen's do.
inline constexpr PixelOffset kAllTimeLineOffset{.y = 1};

inline constexpr std::string_view kUsernameLabel     = "username";
inline constexpr std::string_view kAllTimeWord       = "all-time";
inline constexpr std::string_view kScoreLabel        = kScoreWord;
inline constexpr std::string_view kAchievementsLabel = "achievements";
inline constexpr std::string_view kPlayTimeLabel     = "play time";
inline constexpr std::string_view kEditProfileWord   = "edit profile";

// ── The edit profile menu ───────────────────────────────────────────────────────────────────────

// Three rows at kRowX, kEditRowPitch apart, and under them the heading `tools` in the same column over a
// row of its own, indented with the cursor as the connection menu's rows are under their headings.
inline constexpr int kEditRowFirstY = 32;
inline constexpr int kEditRowPitch  = 12;
inline constexpr int kToolsHeadingY = 76;
inline constexpr int kToolsIndent   = 2 * kGlyph;

inline constexpr std::string_view kUsernameWord = "username";
inline constexpr std::string_view kUserIconWord = "user icon";
inline constexpr std::string_view kExitWord     = "exit";
inline constexpr std::string_view kToolsHeading  = "tools";
inline constexpr std::string_view kResetIconWord = "reset icon";

[[nodiscard]] constexpr int editRowY(kirpich::EditProfileRow row) noexcept {
    return row == kirpich::EditProfileRow::RESET_ICON ? kToolsHeadingY + kEditRowPitch
                                                      : kEditRowFirstY + static_cast<int>(row) * kEditRowPitch;
}

// How far a row and its cursor stand right of kRowX and kCursorX.
[[nodiscard]] constexpr int editRowIndent(kirpich::EditProfileRow row) noexcept {
    return row == kirpich::EditProfileRow::RESET_ICON ? kToolsIndent : 0;
}

// What the menu asks before it resets the icon, under the row's own word.
inline constexpr std::string_view kResetFirstLine  = "erase";
inline constexpr std::string_view kResetSecondLine = "your icon";

// ── The name screen ─────────────────────────────────────────────────────────────────────────────

// The username's one line of places, centered, on the line the rotation editor's name stands on. A
// place nothing is written in shows an underscore, so all eight show before anything is typed.
inline constexpr TextFieldLayout kNameField{
    .x = (kScreenWidth - static_cast<int>(kirpich::kUsernameLength) * kGlyph) / 2,
    .y = 64,
    .emptyPlace = kTextFieldUnderscore,
};

// The content draws over the backdrop.
inline constexpr std::int32_t kProfileContentZ = 10;

// ── Checks ──────────────────────────────────────────────────────────────────────────────────────

// Whether a value of `glyphs` characters stands clear of `label` on the line they share.
[[nodiscard]] constexpr bool clears(std::string_view label, int glyphs) noexcept {
    return kLabelX + static_cast<int>(label.size()) * kGlyph <= kValueEndX - glyphs * kGlyph;
}

static_assert(kHeadingY + kGlyph <= kIconY, "the heading runs into the icon");
static_assert(kIconY + kirpich::kProfileIconSide <= kUsernameRowY, "the icon runs into the username");
static_assert(kUsernameRowY + kGlyph <= kGroupLineY, "the username runs into the group line");
static_assert(kGroupLineY + kUnderlineDrop + kAllTimeLineOffset.y + 1 <= kScoreRowY,
              "the group line's underline runs into the score");
static_assert(kScoreRowY + kGlyph <= kAchievementsRowY, "the score runs into the achievements");
static_assert(kAchievementsRowY + kGlyph <= kPlayTimeRowY, "the achievements run into the play time");
static_assert(kPlayTimeRowY + kGlyph <= kEditProfileRowY, "the play time runs into edit profile");
static_assert(kEditProfileRowY + kGlyph <= kScreenHeight, "edit profile runs off the screen");
static_assert(kCursorX + 2 * kGlyph <= kRowX, "the cursor has no space between it and its row");
static_assert(kRowX + static_cast<int>(kEditProfileWord.size()) * kGlyph <= kScreenWidth,
              "the longest row runs off the screen");
static_assert(kValueEndX <= kScreenWidth, "the values run off the screen");

// The widest value of each row: a full username, a 32-bit score's ten digits, a two-digit count, and a
// play time up to `999h 59m`. A longer play time is drawn over the end of its label.
static_assert(clears(kUsernameLabel, static_cast<int>(kirpich::kUsernameLength)),
              "a full username runs into its label");
static_assert(clears(kScoreLabel, 10), "the longest score runs into its label");
static_assert(clears(kAchievementsLabel, 2), "the achievements run into their label");
static_assert(clears(kPlayTimeLabel, 8), "the play time runs into its label");

static_assert(kHeadingY + kGlyph <= kEditRowFirstY, "the heading runs into the menu");
static_assert(kEditRowPitch >= kGlyph, "the menu's rows run into each other");
static_assert(editRowY(kirpich::EditProfileRow::EXIT) + kGlyph <= kToolsHeadingY,
              "the menu runs into the tools heading");
static_assert(editRowY(kirpich::EditProfileRow::RESET_ICON) + kGlyph <= kScreenHeight,
              "the menu runs off the screen");
static_assert(kRowX + kToolsIndent + static_cast<int>(kResetIconWord.size()) * kGlyph <= kScreenWidth,
              "reset icon runs off the screen");
static_assert(kHeadingY + kGlyph <= kNameField.y - kTextFieldArrowRise,
              "the name screen's title runs into the arrow over the name");

}  // namespace kirpich::render::profile
