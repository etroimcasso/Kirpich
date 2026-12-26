#pragma once

// Where the profile screens put things, in viewport pixels, and every word they draw.
//
// Every position here is a pixel. The Profile screen is a heading, the icon centered under it, rows with
// a label at the left and a value ending at the right, and `edit profile`; the edit profile menu is a
// heading over six rows, three of them under a heading of their own and one with its value on the line under it;
// the notice that a username is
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
#include "render/components/player_card.h"         // kScoreWord, kWonLostWord
#include "render/components/selector.h"            // SelectorLayout
#include "render/components/name_entry.h"          // nameEntryFieldFits
#include "render/components/text_field.h"          // TextFieldLayout, kTextFieldArrowRise, kTextFieldUnderscore
#include "render/screens/profile/profile_state.h"  // EditProfileRow
#include "state/player_profile.h"                  // kProfileIconSide, kUsernameLength
#include "systems/back_button.h"                   // the back arrow's place

namespace kirpich::render::profile {

inline constexpr int kScreenWidth  = 160;
inline constexpr int kScreenHeight = 144;

// A glyph's side, and so the distance from one character of a run to the next.
inline constexpr int kGlyph = 8;

// The content draws over the backdrop; the selectors' arrows stand above the glyphs inside it.
inline constexpr std::int32_t kProfileContentZ = 10;
inline constexpr std::int32_t kProfileArrowZ   = 30;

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

// The username; the page's word, centered and underlined, with an arrow either side where another page lies;
// the page's four figures, kFigureRowPitch apart from kFigureRowFirstY, the last of them kRecordRowY; and the
// one row the cursor stands on.
inline constexpr int kUsernameRowY     = 52;
inline constexpr int kGroupLineY       = 68;
inline constexpr int kFigureRowFirstY  = 80;
inline constexpr int kFigureRowPitch   = 12;
inline constexpr int kFigureRows       = 4;
inline constexpr int kEditProfileRowY  = 128;

[[nodiscard]] constexpr int figureRowY(int row) noexcept { return kFigureRowFirstY + row * kFigureRowPitch; }

inline constexpr int kRecordRowY = figureRowY(kFigureRows - 1);

// The underline of a page's word stands a pixel clear of the letters, as the title screen's do.
inline constexpr PixelOffset kAllTimeLineOffset{.y = 1};

inline constexpr std::string_view kUsernameLabel     = "username";
inline constexpr std::string_view kSinglePlayerWord  = "single player";
inline constexpr std::string_view kAllTimeWord       = "all-time";
inline constexpr std::string_view kMultiplayerWord   = "multiplayer";
inline constexpr std::string_view kEditProfileWord   = "edit profile";

// Each page's four labels, top to bottom. The All-Time page's last row is the card's won-lost record.
inline constexpr std::string_view kRoundsLabel       = "rounds";
inline constexpr std::string_view kScoreLabel        = kScoreWord;
inline constexpr std::string_view kLinesLabel        = "lines";
inline constexpr std::string_view kTetrisesLabel     = "tetrises";
inline constexpr std::string_view kAchievementsLabel = "achievements";
inline constexpr std::string_view kPlayTimeLabel     = "play time";
inline constexpr std::string_view kWonLostLabel      = kWonLostWord;
inline constexpr std::string_view kMatchesLabel      = "matches";
inline constexpr std::string_view kWonLabel          = "won";
inline constexpr std::string_view kLostLabel         = "lost";

// A page's word.
[[nodiscard]] constexpr std::string_view pageWord(kirpich::ProfilePage page) noexcept {
    switch (page) {
        case kirpich::ProfilePage::SINGLE_PLAYER: return kSinglePlayerWord;
        case kirpich::ProfilePage::ALL_TIME:      return kAllTimeWord;
        case kirpich::ProfilePage::MULTIPLAYER:   break;
    }
    return kMultiplayerWord;
}

// Where a page's arrows stand on the word's line: a glyph's space either side of the word.
[[nodiscard]] constexpr int pageLeftArrowX(kirpich::ProfilePage page) noexcept {
    return centeredX(pageWord(page)) - 2 * kGlyph;
}
[[nodiscard]] constexpr int pageRightArrowX(kirpich::ProfilePage page) noexcept {
    return centeredX(pageWord(page)) + static_cast<int>(pageWord(page).size()) * kGlyph + kGlyph;
}

// The page selector for `page`, as the shared selector lays it out (render/components/selector.h): no label, the
// word centered, an arrow a glyph's space either side. A click on an arrow's column steps the page that way, an end
// stop where no arrow is drawn, and a click anywhere else on the word's line cycles to the next page
// (systems/selector.h).
[[nodiscard]] constexpr SelectorLayout pageSelectorLayout(kirpich::ProfilePage page) noexcept {
    return SelectorLayout{.labelX      = centeredX(pageWord(page)),
                          .leftArrowX  = pageLeftArrowX(page),
                          .valueX      = centeredX(pageWord(page)),
                          .rightArrowX = pageRightArrowX(page),
                          .y           = kGroupLineY,
                          .arrowZ      = kProfileArrowZ};
}

// Whether a pixel of the screen is on the page selector's line: the screen's width, from a couple of pixels above
// the word to a couple below it.
[[nodiscard]] constexpr bool pageSelectorAt(int x, int y) noexcept {
    constexpr int kMargin = 2;
    return x >= 0 && x < kScreenWidth && y >= kGroupLineY - kMargin && y < kGroupLineY + kGlyph + kMargin;
}

// Whether a pixel of the screen is `edit profile`'s to click. The row is the screen's whole width and as high as
// a row of the menu it opens.
[[nodiscard]] constexpr bool editProfileAt(int x, int y) noexcept {
    constexpr int kMargin = 2;
    return x >= 0 && x < kScreenWidth && y >= kEditProfileRowY - kMargin && y < kEditProfileRowY + kGlyph + kMargin;
}

// ── The edit profile menu ───────────────────────────────────────────────────────────────────────

// Seven lines kEditRowPitch apart: `username`, the heading `user icon`, the two rows under it, `hide my 1p
// stats` and its value on the line under it, and `exit`. The heading stands in the rows' column, and its rows are
// indented from it with their cursor, as the connection menu's are under their headings.
inline constexpr int kEditRowFirstY    = 32;
inline constexpr int kEditRowPitch     = 12;
inline constexpr int kUserIconHeadingY = kEditRowFirstY + kEditRowPitch;
inline constexpr int kGroupIndent      = 2 * kGlyph;

inline constexpr std::string_view kUsernameWord    = "username";
inline constexpr std::string_view kUserIconHeading = "user icon";
inline constexpr std::string_view kIconEditorWord  = "icon editor";
inline constexpr std::string_view kIconLibraryWord = "icon library";
inline constexpr std::string_view kHideStatsWord   = "hide my 1p stats";
inline constexpr std::string_view kExitWord        = "exit";

// The setting's value, `off` or `on`, and the one arrow on the side it can step to, in the columns the game
// options screen puts a rule's value and arrows in.
inline constexpr std::string_view kOffWord              = "off";
inline constexpr std::string_view kOnWord               = "on";
inline constexpr int              kHideStatsLeftArrowX  = 72;
inline constexpr int              kHideStatsValueX      = 80;
inline constexpr int              kHideStatsRightArrowX = 144;

// The heading of a group with no row in it, so it is not drawn. A row that belongs under it brings it back.
inline constexpr std::string_view kToolsHeading = "tools";

// A row's line. The heading `user icon` takes the line after `username`, and the setting's value the line after
// `hide my 1p stats`, so every row past each is a line further down.
[[nodiscard]] constexpr int editRowY(kirpich::EditProfileRow row) noexcept {
    const int extraLines = (row >= kirpich::EditProfileRow::ICON_EDITOR ? 1 : 0) +
                           (row > kirpich::EditProfileRow::HIDE_STATS ? 1 : 0);
    return kEditRowFirstY + (static_cast<int>(row) + extraLines) * kEditRowPitch;
}

// The line the setting's value stands on, under its row.
inline constexpr int kHideStatsValueY = editRowY(kirpich::EditProfileRow::HIDE_STATS) + kEditRowPitch;

// The setting as the shared selector lays it out (render/components/selector.h): its word on the row's own line,
// its value and the arrows on the line under it, so the one arrow drawn is the one on the side the value can step
// to - right while it reads `off`, left while it reads `on`.
inline constexpr SelectorLayout kHideStatsLayout{.labelX      = kRowX,
                                                 .leftArrowX  = kHideStatsLeftArrowX,
                                                 .valueX      = kHideStatsValueX,
                                                 .rightArrowX = kHideStatsRightArrowX,
                                                 .y           = kHideStatsValueY,
                                                 .arrowZ      = kProfileArrowZ,
                                                 .labelY      = editRowY(kirpich::EditProfileRow::HIDE_STATS)};

// How many lines a row takes: the setting's two, every other row one.
[[nodiscard]] constexpr int editRowLines(kirpich::EditProfileRow row) noexcept {
    return row == kirpich::EditProfileRow::HIDE_STATS ? 2 : 1;
}

// How far a row and its cursor stand right of kRowX and kCursorX.
[[nodiscard]] constexpr int editRowIndent(kirpich::EditProfileRow row) noexcept {
    switch (row) {
        case kirpich::EditProfileRow::ICON_EDITOR:
        case kirpich::EditProfileRow::ICON_LIBRARY:
            return kGroupIndent;
        case kirpich::EditProfileRow::USERNAME:
        case kirpich::EditProfileRow::HIDE_STATS:
        case kirpich::EditProfileRow::EXIT:
            break;
    }
    return 0;
}

// The row under a pixel of the screen, or nothing. A row is the screen's whole width and its pitch high for each
// line it takes, so two rows in a run have nothing between them; the setting's value is its row's. The heading's
// line is no row's.
[[nodiscard]] constexpr std::optional<kirpich::EditProfileRow> editRowAt(int x, int y) noexcept {
    if (x < 0 || x >= kScreenWidth) {
        return std::nullopt;
    }
    for (int i = 0; i < kirpich::kEditProfileRowCount; ++i) {
        const auto row = static_cast<kirpich::EditProfileRow>(i);
        const int  top = editRowY(row) - (kEditRowPitch - kGlyph) / 2;
        if (y >= top && y < top + editRowLines(row) * kEditRowPitch) return row;
    }
    return std::nullopt;
}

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

// Whether a pixel of the screen is `b back`'s: the presses' line, a couple of pixels above and below it, from the
// middle of the space between the two presses to the screen's right edge. Every other pixel is the notice's to
// go on from.
inline constexpr std::string_view kRequiredContinue = "a continue";
inline constexpr int kRequiredPressesSplitX =
    (kScreenWidth - static_cast<int>(kRequiredPresses.size()) * kGlyph) / 2 +
    static_cast<int>(kRequiredContinue.size()) * kGlyph + kGlyph;

[[nodiscard]] constexpr bool requiredBackAt(int x, int y) noexcept {
    constexpr int kMargin = 2;
    return x >= kRequiredPressesSplitX && x < kScreenWidth && y >= kRequiredPressesY - kMargin &&
           y < kRequiredPressesY + kGlyph + kMargin;
}

// ── The name screen ─────────────────────────────────────────────────────────────────────────────

// The name screen is the shared one (render/components/name_entry.h), titled kUsernameTitle.

// ── Checks ──────────────────────────────────────────────────────────────────────────────────────

// Whether a value of `glyphs` characters stands clear of `label` on the line they share.
[[nodiscard]] constexpr bool clears(std::string_view label, int glyphs) noexcept {
    return kLabelX + static_cast<int>(label.size()) * kGlyph <= kValueEndX - glyphs * kGlyph;
}

static_assert(kHeadingY + kGlyph <= kIconY, "the heading runs into the icon");
static_assert(kIconY + kirpich::kProfileIconSide <= kUsernameRowY, "the icon runs into the username");
static_assert(kUsernameRowY + kGlyph <= kGroupLineY, "the username runs into the group line");
static_assert(kGroupLineY + kUnderlineDrop + kAllTimeLineOffset.y + 1 <= kFigureRowFirstY,
              "the group line's underline runs into the score");
static_assert(kFigureRowPitch >= kGlyph, "the figures run into each other");
static_assert(kRecordRowY + kGlyph <= kEditProfileRowY, "the last figure runs into edit profile");
static_assert(kEditProfileRowY + kGlyph <= kScreenHeight, "edit profile runs off the screen");
static_assert(kCursorX + 2 * kGlyph <= kRowX, "the cursor has no space between it and its row");
static_assert(kRowX + static_cast<int>(kEditProfileWord.size()) * kGlyph <= kScreenWidth,
              "the longest row runs off the screen");
static_assert(kValueEndX <= kScreenWidth, "the values run off the screen");

// The widest value of each row: a full username, a 32-bit count's ten digits, the tetrises to eight, a two-digit
// count of achievements, a play time up to `999h 59m`, and a won-lost record of four digits a side. A longer one
// is drawn over the end of its label.
static_assert(clears(kUsernameLabel, static_cast<int>(kirpich::kUsernameLength)),
              "a full username runs into its label");
static_assert(clears(kScoreLabel, 10) && clears(kRoundsLabel, 10) && clears(kLinesLabel, 10) &&
                  clears(kMatchesLabel, 10) && clears(kWonLabel, 10) && clears(kLostLabel, 10),
              "the longest count runs into its label");
static_assert(clears(kTetrisesLabel, 8), "the tetrises, up to eight digits, run into their label");
static_assert(clears(kAchievementsLabel, 2), "the achievements run into their label");
static_assert(clears(kPlayTimeLabel, 8), "the play time runs into its label");
static_assert(clears(kWonLostLabel, 9), "a won-lost record runs into its label");

// The page's word and its arrows inside the screen on every page.
static_assert(pageLeftArrowX(kirpich::ProfilePage::SINGLE_PLAYER) >= 0 &&
                  pageRightArrowX(kirpich::ProfilePage::SINGLE_PLAYER) + kGlyph <= kScreenWidth,
              "the single player page's arrows run off the screen");
static_assert(pageLeftArrowX(kirpich::ProfilePage::MULTIPLAYER) >= 0 &&
                  pageRightArrowX(kirpich::ProfilePage::MULTIPLAYER) + kGlyph <= kScreenWidth,
              "the multiplayer page's arrows run off the screen");

static_assert(kHeadingY + kGlyph <= kEditRowFirstY, "the heading runs into the menu");
static_assert(kEditRowPitch >= kGlyph, "the menu's rows run into each other");
static_assert(editRowY(kirpich::EditProfileRow::USERNAME) + kEditRowPitch == kUserIconHeadingY &&
                  kUserIconHeadingY + kEditRowPitch == editRowY(kirpich::EditProfileRow::ICON_EDITOR),
              "the user icon heading is not on the line between username and its rows");
static_assert(editRowY(kirpich::EditProfileRow::EXIT) + kGlyph <= kScreenHeight,
              "the menu runs off the screen");
static_assert(kRowX + kGroupIndent + static_cast<int>(kIconLibraryWord.size()) * kGlyph <= kScreenWidth,
              "the widest row under user icon runs off the screen");
static_assert(kRowX + static_cast<int>(kHideStatsWord.size()) * kGlyph <= kScreenWidth,
              "hide my 1p stats runs off the screen");
static_assert(kHideStatsValueY + kEditRowPitch == editRowY(kirpich::EditProfileRow::EXIT),
              "the setting's value is not on the line between it and exit");
static_assert(kHideStatsLeftArrowX + kGlyph <= kHideStatsValueX &&
                  kHideStatsValueX + static_cast<int>(kOffWord.size()) * kGlyph <= kHideStatsRightArrowX &&
                  kHideStatsRightArrowX + kGlyph <= kScreenWidth,
              "the setting's value runs into its arrows");
static_assert(kRequiredTextY + (kRequiredMaxLines - 1) * kRequiredLineStep + kGlyph <= kRequiredPressesY,
              "the notice's lines run into its presses");
static_assert(kRequiredPressesY + kGlyph <= kScreenHeight, "the notice's presses run off the screen");
static_assert(kRequiredPresses.starts_with(kRequiredContinue) &&
                  kRequiredPresses.substr(kRequiredContinue.size(), 2) == "  ",
              "the presses' split is not the space between them");
static_assert(static_cast<int>(kRequiredPresses.size()) <= kNoticeWidth,
              "the notice's presses run into its margins");
static_assert(systems::kBackButtonHeight <= kHeadingY, "the back arrow's corner reaches the headings");

}  // namespace kirpich::render::profile
