#pragma once

// Where the profile screens put things, in viewport pixels, and every word they draw.
//
// Every position here is a pixel. The Profile screen is a heading, the icon centered under it, rows with
// a label at the left and a value ending at the right, and `edit profile`; the edit profile menu is a
// heading over five rows, three of them under a heading of their own; the notice that a username is
// required is centered lines over its presses; the name screen is a title over the username's places. The
// checks at the bottom keep them inside the screen and clear of each other. Shared by the screen function,
// by the logic, which finds what is under the mouse with editProfileAt and editRowAt, and by the tests that
// read it back.
//
// The words are lowercase in the source, as every string the font draws: the font draws capitals.

#include <array>
#include <cstdint>
#include <optional>
#include <string_view>

#include "render/components/glyphs.h"              // PixelOffset, kUnderlineDrop
#include "render/components/player_card.h"         // kScoreWord
#include "render/components/text_field.h"          // TextFieldLayout, kTextFieldArrowRise, kTextFieldUnderscore
#include "render/screens/profile/profile_state.h"  // EditProfileRow
#include "state/player_profile.h"                  // kProfileIconSide, kUsernameLength
#include "systems/back_button.h"                   // the back arrow's place

namespace kirpich::render::profile {

inline constexpr int kScreenWidth  = 160;
inline constexpr int kScreenHeight = 144;

// A glyph's side, and so the distance from one character of a run to the next.
inline constexpr int kGlyph = 8;

// ── The headings ────────────────────────────────────────────────────────────────────────────────

// Each screen's heading, centered on the heading line. The name screen's is the row that raised it. The shared
// back arrow stands above the profile's and the name screen's, at the left (systems/back_button.h).
inline constexpr int              kHeadingY           = 16;
inline constexpr std::string_view kProfileHeading     = "profile";
inline constexpr std::string_view kEditProfileHeading = "edit profile";
inline constexpr std::string_view kUsernameTitle      = "username";

[[nodiscard]] constexpr int centeredX(std::string_view text) noexcept {
    return (kScreenWidth - static_cast<int>(text.size()) * kGlyph) / 2;
}

// The rows the cursor stands on - `edit profile` and the menu's - start at kRowX, with the cursor a glyph
// clear of them at kCursorX, where the connect screens' rows and cursor stand.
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

// Whether a pixel of the screen is `edit profile`'s to click. The row is the screen's whole width and as high as
// a row of the menu it opens.
[[nodiscard]] constexpr bool editProfileAt(int x, int y) noexcept {
    constexpr int kMargin = 2;
    return x >= 0 && x < kScreenWidth && y >= kEditProfileRowY - kMargin && y < kEditProfileRowY + kGlyph + kMargin;
}

// ── The edit profile menu ───────────────────────────────────────────────────────────────────────

// Six lines kEditRowPitch apart: `username`, the heading `user icon`, the three rows under it, and `exit`.
// The heading stands in the rows' column, and its rows are indented from it with their cursor, as the
// connection menu's are under their headings.
inline constexpr int kEditRowFirstY    = 32;
inline constexpr int kEditRowPitch     = 12;
inline constexpr int kUserIconHeadingY = kEditRowFirstY + kEditRowPitch;
inline constexpr int kGroupIndent      = 2 * kGlyph;

inline constexpr std::string_view kUsernameWord    = "username";
inline constexpr std::string_view kUserIconHeading = "user icon";
inline constexpr std::string_view kIconEditorWord  = "icon editor";
inline constexpr std::string_view kIconLibraryWord = "icon library";
inline constexpr std::string_view kResetIconWord   = "reset icon";
inline constexpr std::string_view kExitWord        = "exit";

// The heading of a group with no row in it, so it is not drawn. A row that belongs under it brings it back.
inline constexpr std::string_view kToolsHeading = "tools";

// A row's line. The heading `user icon` takes the line after `username`, so every row past it is a line
// further down.
[[nodiscard]] constexpr int editRowY(kirpich::EditProfileRow row) noexcept {
    const int headings = row >= kirpich::EditProfileRow::ICON_EDITOR ? 1 : 0;
    return kEditRowFirstY + (static_cast<int>(row) + headings) * kEditRowPitch;
}

// How far a row and its cursor stand right of kRowX and kCursorX.
[[nodiscard]] constexpr int editRowIndent(kirpich::EditProfileRow row) noexcept {
    switch (row) {
        case kirpich::EditProfileRow::ICON_EDITOR:
        case kirpich::EditProfileRow::ICON_LIBRARY:
        case kirpich::EditProfileRow::RESET_ICON:
            return kGroupIndent;
        case kirpich::EditProfileRow::USERNAME:
        case kirpich::EditProfileRow::EXIT:
            break;
    }
    return 0;
}

// The row under a pixel of the screen, or nothing. A row is the screen's whole width and its pitch high, so two
// rows in a run have nothing between them. The heading's line is no row's.
[[nodiscard]] constexpr std::optional<kirpich::EditProfileRow> editRowAt(int x, int y) noexcept {
    if (x < 0 || x >= kScreenWidth) {
        return std::nullopt;
    }
    for (int i = 0; i < kirpich::kEditProfileRowCount; ++i) {
        const auto row = static_cast<kirpich::EditProfileRow>(i);
        const int  top = editRowY(row) - (kEditRowPitch - kGlyph) / 2;
        if (y >= top && y < top + kEditRowPitch) return row;
    }
    return std::nullopt;
}

// What the menu asks before it resets the icon, under the row's own word.
inline constexpr std::string_view kResetFirstLine  = "erase";
inline constexpr std::string_view kResetSecondLine = "your icon";

// ── The notice that a username is required ───────────────────────────────────────────────────────

// Two sentences, each wrapped to kNoticeWidth characters and centered (NoticeLines,
// render/components/notice_lines.h), kRequiredLineStep from one line to the next, and the presses under
// them. The width leaves a glyph's margin at each side of the longest line. They wrap to kRequiredMaxLines
// lines between them.
inline constexpr std::array<std::string_view, 2> kRequiredPassages{
    "a username is required for online play.",
    "an optional icon can be selected or created in the profile editor",
};
inline constexpr int kNoticeWidth      = kScreenWidth / kGlyph - 2;
inline constexpr int kRequiredTextY    = 28;
inline constexpr int kRequiredLineStep = 12;
inline constexpr int kRequiredMaxLines = 7;

inline constexpr std::string_view kRequiredPresses  = "a continue  b back";
inline constexpr int              kRequiredPressesY = 132;

// The press under a pixel of the presses' line, true for `a continue` and false for `b back`, or nothing off
// it. The line is the screen's whole width and a glyph's margin above and below it; the two presses part in the
// middle of the space between them.
inline constexpr std::string_view kRequiredContinue = "a continue";
inline constexpr int kRequiredPressesSplitX =
    (kScreenWidth - static_cast<int>(kRequiredPresses.size()) * kGlyph) / 2 +
    static_cast<int>(kRequiredContinue.size()) * kGlyph + kGlyph;

[[nodiscard]] constexpr std::optional<bool> requiredPressAt(int x, int y) noexcept {
    constexpr int kMargin = 2;
    if (x < 0 || x >= kScreenWidth || y < kRequiredPressesY - kMargin ||
        y >= kRequiredPressesY + kGlyph + kMargin) {
        return std::nullopt;
    }
    return x < kRequiredPressesSplitX;
}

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
static_assert(editRowY(kirpich::EditProfileRow::USERNAME) + kEditRowPitch == kUserIconHeadingY &&
                  kUserIconHeadingY + kEditRowPitch == editRowY(kirpich::EditProfileRow::ICON_EDITOR),
              "the user icon heading is not on the line between username and its rows");
static_assert(editRowY(kirpich::EditProfileRow::EXIT) + kGlyph <= kScreenHeight,
              "the menu runs off the screen");
static_assert(kRowX + kGroupIndent + static_cast<int>(kIconLibraryWord.size()) * kGlyph <= kScreenWidth,
              "the widest row under user icon runs off the screen");
static_assert(kRequiredTextY + (kRequiredMaxLines - 1) * kRequiredLineStep + kGlyph <= kRequiredPressesY,
              "the notice's lines run into its presses");
static_assert(kRequiredPressesY + kGlyph <= kScreenHeight, "the notice's presses run off the screen");
static_assert(kRequiredPresses.starts_with(kRequiredContinue) &&
                  kRequiredPresses.substr(kRequiredContinue.size(), 2) == "  ",
              "the presses' split is not the space between them");
static_assert(static_cast<int>(kRequiredPresses.size()) <= kNoticeWidth,
              "the notice's presses run into its margins");
static_assert(systems::kBackButtonHeight <= kHeadingY, "the back arrow's corner reaches the headings");
static_assert(kHeadingY + kGlyph <= kNameField.y - kTextFieldArrowRise,
              "the name screen's title runs into the arrow over the name");

}  // namespace kirpich::render::profile
