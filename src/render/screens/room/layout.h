#pragma once

// Where a room's three screens put things, in viewport pixels, and every word they draw.
//
// The three are laid out as the connect screens' notices are, and share their places
// (render/screens/connect/layout.h): a heading at the top, centered lines under it, the card in its box near
// the bottom, and the presses on the bottom line.
//
//   the lobby          the heading, `hosting room` on the host's and `room` on a joiner's; the room's mode and
//                      count, and its rules, centered; the roster,
//                      a row a seat - the seat's picture, its name and its won-lost record - with the
//                      standing winner's row marked; the presses
//   the end-of-match   what the match came to for this copy, and the next challenger's card
//   Room Updates       the heading `room updates`, and a passage per player who has left
//
// The checks at the bottom keep everything inside the screen and clear of the rest. Shared by the screen
// function, by the logic, which finds what the mouse is over, and by the tests that read it back.
//
// The words are lowercase in the source, as every string the font draws: the font draws capitals.

#include <cstdint>
#include <optional>
#include <string_view>

#include "render/screens/connect/layout.h"  // the notices' places, the card, centeredX, noticeAnswerAt
#include "systems/back_button.h"           // the back arrow's place

namespace kirpich::render::room {

using connect::centeredX;
using connect::kCardBorder;
using connect::kCardHeight;
using connect::kCardLayout;
using connect::kCardWidth;
using connect::kCardX;
using connect::kCardY;
using connect::kGlyph;
using connect::kNoticePressesY;
using connect::kScreenHeadingY;
using connect::kScreenHeight;
using connect::kScreenWidth;
using connect::noticeAnswerAt;

// ── Words ───────────────────────────────────────────────────────────────────────────────────────

// The lobby's heading: the host's, then a joiner's.
inline constexpr std::string_view kHostingRoomHeading = "hosting room";
inline constexpr std::string_view kRoomHeading        = "room";
inline constexpr std::string_view kUpdatesHeading     = "room updates";

// The lobby's presses: the host's while no match is being played, the host's while one is, and a joiner's.
inline constexpr std::string_view kLobbyHostPresses        = "start begin  b close";
inline constexpr std::string_view kLobbyHostPlayingPresses = "b close";
inline constexpr std::string_view kLobbyJoinerPresses      = "b leave";

// What the lobby asks before a way out takes it, under its own heading: the host's, then a joiner's.
inline constexpr std::string_view kCloseFirstLine = "close";
inline constexpr std::string_view kLeaveFirstLine = "leave";
inline constexpr std::string_view kTheRoomLine    = "the room";

// The end-of-match screen.
inline constexpr std::string_view kYouWon            = "you won!";
inline constexpr std::string_view kYouLost           = "you lost!";
inline constexpr std::string_view kTheNextChallenger = "the next challenger";
inline constexpr std::string_view kNextChallenger    = "next challenger";
inline constexpr std::string_view kBackOfTheQueue    = "you will return to the back of the queue";
inline constexpr std::string_view kHasDefeated       = "has defeated";
inline constexpr std::string_view kHasWon            = "has won!";
inline constexpr std::string_view kStartNextMatch    = "start next match";
inline constexpr std::string_view kPushStart         = "push start";

// A Room Updates passage: the player's name, then this.
inline constexpr std::string_view kHasLeftTheRoom = "has left the room";

// ── The lobby ───────────────────────────────────────────────────────────────────────────────────

// The mode and count line, and the rules line under it.
inline constexpr int kRoomCountLineY = 32;
inline constexpr int kRoomRulesLineY = kRoomCountLineY + kGlyph;

// The roster: a row a seat, kRosterPitch apart from kRosterFirstY, kRosterRows of them on the screen at once.
// A row is the seat's picture, 16 x 16 at kRosterIconX; the name at kRosterNameX; and the won-lost record
// ending at kRosterValueEndX. The picture fills the row's height.
inline constexpr int kRosterFirstY     = 56;
inline constexpr int kRosterPitch      = 16;
inline constexpr int kRosterRows       = 4;
inline constexpr int kRosterIconX      = 8;
inline constexpr int kRosterNameX      = 28;
inline constexpr int kRosterValueEndX  = 152;
inline constexpr int kRosterPictureSide = 16;

// The roster's row `row` counted from the first shown, and where its line stands.
[[nodiscard]] constexpr int rosterRowY(int row) noexcept { return kRosterFirstY + row * kRosterPitch; }

// The standing winner's mark: an arrow pointing at its row, level with the middle of the picture.
inline constexpr int kStandingMarkX     = 0;
inline constexpr int kStandingMarkDrop  = 4;

// The scroll arrows: down under the last row shown while seats lie below it, and up over the first while
// seats lie above it.
inline constexpr int kScrollArrowX     = 76;
inline constexpr int kScrollUpArrowY   = 48;
inline constexpr int kScrollDownArrowY = rosterRowY(kRosterRows);

// The scroll arrow under a pixel, a glyph's square around each: true for down, false for up, nothing off both.
[[nodiscard]] constexpr std::optional<bool> scrollArrowAt(int x, int y) noexcept {
    if (x < kScrollArrowX || x >= kScrollArrowX + kGlyph) {
        return std::nullopt;
    }
    if (y >= kScrollDownArrowY && y < kScrollDownArrowY + kGlyph) return true;
    if (y >= kScrollUpArrowY && y < kScrollUpArrowY + kGlyph) return false;
    return std::nullopt;
}

// ── The end-of-match screen ─────────────────────────────────────────────────────────────────────

// `you won!` or `you lost!`, or who defeated whom wrapped from the same line; `the next challenger` over the
// card; and the loser's fate, wrapped to kFateWidth from kFateWordsY.
inline constexpr int kResultWordsY     = 32;
inline constexpr int kChallengerWordsY = 72;
inline constexpr int kFateWordsY       = 64;
inline constexpr int kResultLineStep   = 8;
inline constexpr int kFateWidth        = 20;

// How many lines the watcher's `<winner> has defeated <loser>!` may wrap to from kResultWordsY and stay clear
// of `next challenger`.
inline constexpr int kResultMaxLines = (kChallengerWordsY - kResultWordsY) / kResultLineStep - 1;

// ── Room Updates ────────────────────────────────────────────────────────────────────────────────

// A passage per departure, wrapped to kUpdatesWidth, from kUpdatesFirstY a line apart with a blank line
// between passages; as many lines as fit above the presses, and no passage begun that would not end there.
inline constexpr int kUpdatesFirstY   = 32;
inline constexpr int kUpdatesWidth    = 20;
inline constexpr int kUpdatesMaxLines = (kNoticePressesY - kUpdatesFirstY) / kResultLineStep;

// ── Depths ──────────────────────────────────────────────────────────────────────────────────────

// The content draws over the backdrop; the arrows stand above the glyphs and the pictures inside it.
inline constexpr std::int32_t kRoomContentZ = 10;
inline constexpr std::int32_t kRoomArrowZ   = 30;

// ── Checks ──────────────────────────────────────────────────────────────────────────────────────

static_assert(systems::kBackButtonHeight <= kScreenHeadingY, "the back arrow's corner reaches the heading");
static_assert(kRoomRulesLineY + kGlyph <= kScrollUpArrowY, "the rules line runs into the up arrow");
static_assert(kScrollUpArrowY + kGlyph <= kRosterFirstY, "the up arrow runs into the first row");
static_assert(kRosterPictureSide <= kRosterPitch, "a row's picture runs into the next row");
static_assert(kRosterIconX + kRosterPictureSide <= kRosterNameX, "a row's picture runs into its name");
static_assert(kRosterNameX + kirpich::kUsernameLength * kGlyph <= kRosterValueEndX - 5 * kGlyph,
              "a full name runs into a five-place record");
static_assert(kScrollDownArrowY + kGlyph <= kNoticePressesY, "the down arrow runs into the presses");
static_assert(kStandingMarkX + kGlyph <= kRosterIconX, "the mark runs into a row's picture");
static_assert(kResultWordsY + kResultMaxLines * kResultLineStep <= kChallengerWordsY - kResultLineStep,
              "the words over the card run into `next challenger`");
static_assert(kChallengerWordsY + kGlyph <= kCardY, "`the next challenger` runs into the card");
static_assert(kCardY + kCardHeight <= kNoticePressesY, "the card runs into the presses");
static_assert(kFateWordsY + 3 * kResultLineStep <= kNoticePressesY, "the loser's fate runs into the presses");
static_assert(kUpdatesFirstY + kUpdatesMaxLines * kResultLineStep <= kNoticePressesY,
              "the departures run into the presses");
static_assert(static_cast<int>(kTheNextChallenger.size()) * kGlyph <= kScreenWidth,
              "`the next challenger` is wider than the screen");
static_assert(static_cast<int>(kLobbyHostPresses.size()) * kGlyph <= kScreenWidth,
              "the host's presses are wider than the screen");

}  // namespace kirpich::render::room
