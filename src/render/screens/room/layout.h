#pragma once

// Where a room's seven screens put things, in viewport pixels, and every word they draw.
//
// All but the watched match are laid out as the connect screens' notices are, and share their places
// (render/screens/connect/layout.h): a heading at the top, centered lines under it, the card in its box near
// the bottom, and the presses on the bottom line.
//
//   the lobby          the heading, `hosting room` on the host's and `room` on a joiner's; the room's mode and
//                      count, and its rules, centered; the roster,
//                      a row a seat - the seat's picture, its name and its won-lost record - with the
//                      standing winner's row marked; the presses
//   the end-of-match   what the match came to for this copy, and the next challenger's card
//   Room Updates       the heading `room updates`, and a passage per player who has left
//   the tie-breaker    the lobby's heading; `the series is tied!`; `tie breaker` over the two tied players' rows,
//                      each ending with the player's series wins and losses; the host's presses
//   the choice         the lobby's heading; who won the room; the host's two rows with the cursor before the
//                      chosen one, or a joiner's `waiting for the host`
//   the Room menu      the lobby's heading and count line; two of the seats' cards, each the connect screens'
//                      card in its box, the cursor's corners around one and the standing winner's marked, with an
//                      arrow over or under them where more lie; the presses. On the host, a card's own menu - the
//                      card, then `view profile` and `remove player` - and the host's menu, `end game` and `close
//                      room`, each row at the connect screens' label column with the cursor before it
//   the watched match  the master's relayed screen, with the challenger's portrait in the next-piece box and the
//                      glasses in the bar, placed on the round's own cells
//
// The checks at the bottom keep everything inside the screen and clear of the rest. Shared by the screen
// function, by the logic, which finds what the mouse is over, and by the tests that read it back.
//
// The words are lowercase in the source, as every string the font draws: the font draws capitals.

#include <cstdint>
#include <optional>
#include <string_view>

#include "render/components/page_arrows.h"  // kPageArrowX, kPageUpArrowY
#include "render/screens/connect/layout.h"  // the notices' places, the card, centeredX, noticeAnswerAt
#include "render/two_player_pause.h"       // the next-piece box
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
inline constexpr std::string_view kEliminated        = "you have been eliminated";
inline constexpr std::string_view kHasDefeated       = "has defeated";
inline constexpr std::string_view kHasWon            = "has won!";
inline constexpr std::string_view kStartNextMatch    = "start next match";
inline constexpr std::string_view kPushStart         = "push start";

// A Room Updates passage: the player's name, then this.
inline constexpr std::string_view kHasLeftTheRoom = "has left the room";

// The tie-breaker screen, and the host's presses on it.
inline constexpr std::string_view kSeriesIsTied        = "the series is tied!";
inline constexpr std::string_view kTieBreaker          = "tie breaker";
inline constexpr std::string_view kTieBreakHostPresses = "start begin";

// The choice screen: the winner's name, then the line for the room's mode - an Endless room's is kHasWon, after
// kHostEndedEarly, since only the host ends one; the host's two rows; a joiner's line.
inline constexpr std::string_view kWinsTheSeries     = "wins the series!";
inline constexpr std::string_view kLastOneStanding   = "is the last one standing!";
inline constexpr std::string_view kPlayAgain         = "play again";
inline constexpr std::string_view kCloseRoom         = "close room";
inline constexpr std::string_view kWaitingForTheHost = "waiting for the host";
inline constexpr std::string_view kHostEndedEarly    = "the host has ended the game early";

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

// The host's lobby has a page above its roster, where the room can be reached. The roster's page has the page
// arrow above the heading (PageArrows, render/components/page_arrows.h); the page above has a down arrow in the
// same column at kConnectionDownArrowY, over the presses, where the shared down arrow's row would run into them.
inline constexpr int kConnectionDownArrowY = kScrollDownArrowY;

// The page arrow under a pixel, a glyph's square around each: true for the page above's down arrow, false for the
// roster page's up arrow, nothing off both.
[[nodiscard]] constexpr std::optional<bool> pageArrowAt(int x, int y) noexcept {
    if (x < kPageArrowX || x >= kPageArrowX + kGlyph) {
        return std::nullopt;
    }
    if (y >= kConnectionDownArrowY && y < kConnectionDownArrowY + kGlyph) return true;
    if (y >= kPageUpArrowY && y < kPageUpArrowY + kGlyph) return false;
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

// ── The tie-breaker ─────────────────────────────────────────────────────────────────────────────

// `the series is tied!`, `tie breaker`, and the two tied players' rows, a roster row each, kRosterPitch apart
// from kTieRowsFirstY.
inline constexpr int kTieWordsY        = 32;
inline constexpr int kTieBreakerWordsY = 56;
inline constexpr int kTieRowsFirstY    = 72;
inline constexpr int kTieRows          = 2;

// ── The choice ──────────────────────────────────────────────────────────────────────────────────

// Who won the room, wrapped to kFateWidth from kResultWordsY; the host's `play again` and `close room` at
// connect::kLabelX, kChoiceRowPitch apart from kChoiceFirstRowY, the cursor before the chosen one at
// connect::kCursorX; a joiner's `waiting for the host`, centered on the first row's line.
inline constexpr int kChoiceFirstRowY = 72;
inline constexpr int kChoiceRowPitch  = 16;

[[nodiscard]] constexpr int choiceRowY(bool close) noexcept {
    return close ? kChoiceFirstRowY + kChoiceRowPitch : kChoiceFirstRowY;
}

// The host's row under a pixel - true for `close room`, false for `play again` - its line and connect::kRowMargin
// above and below it, across the screen; nothing off both.
[[nodiscard]] constexpr std::optional<bool> choiceRowAt(int x, int y) noexcept {
    if (x < 0 || x >= kScreenWidth) {
        return std::nullopt;
    }
    const auto line = [y](int rowY) {
        return y >= rowY - connect::kRowMargin && y < rowY + kGlyph + connect::kRowMargin;
    };
    if (line(choiceRowY(false))) return false;
    if (line(choiceRowY(true))) return true;
    return std::nullopt;
}

// ── The watched match ───────────────────────────────────────────────────────────────────────────

// Where a watcher's screen adds to the master's relayed screen, on the Game Boy's screen of the round: the
// challenger's portrait, 16 x 16, centered in the next-piece box's inside (kPreviewBoxCol, kPreviewBoxRow,
// render/two_player_pause.h), and the glasses, 16 x 8, centered across the bar's blank strip - row 7, columns 14
// to 19, where a paused round prints PAUSE.
inline constexpr int kWatchedPictureSide = 16;
inline constexpr int kPortraitX =
    kPreviewBoxCol * kGlyph + (kPreviewBoxWidth * kGlyph - kWatchedPictureSide) / 2;
inline constexpr int kPortraitY =
    kPreviewBoxRow * kGlyph + (kPreviewBoxHeight * kGlyph - kWatchedPictureSide) / 2;

inline constexpr int kBarStripRow      = 7;
inline constexpr int kBarStripFirstCol = 14;
inline constexpr int kBarStripCols     = 6;
inline constexpr int kGlassesWidth     = 16;
inline constexpr int kGlassesX = kBarStripFirstCol * kGlyph + (kBarStripCols * kGlyph - kGlassesWidth) / 2;
inline constexpr int kGlassesY = kBarStripRow * kGlyph;

// ── The Room menu ───────────────────────────────────────────────────────────────────────────────

// The cards' presses: a member's, the host's, and the one press of the host's two menus.
inline constexpr std::string_view kMenuPresses     = "a profile  b back";
inline constexpr std::string_view kMenuHostPresses = "start menu  b back";
inline constexpr std::string_view kBackPress       = "b back";

// The card menu's two rows, and the host's menu's first - kCancelEndGame while the match being played is marked
// the room's last; its second is kCloseRoom.
inline constexpr std::string_view kViewProfile   = "view profile";
inline constexpr std::string_view kRemovePlayer  = "remove player";
inline constexpr std::string_view kEndGame       = "end game";
inline constexpr std::string_view kCancelEndGame = "cancel end game";

// The questions the menu asks under its heading: `remove <name>` / `from the room?`; between matches `end the game?` /
// `<standing winner> has won`, and during a match `end the game` / `after this match?`; and closing the room, which
// asks the lobby's kCloseFirstLine / kTheRoomLine.
inline constexpr std::string_view kRemoveFirstWord = "remove";
inline constexpr std::string_view kFromTheRoomLine = "from the room?";
inline constexpr std::string_view kEndTheGameLine  = "end the game?";
inline constexpr std::string_view kHasWonLine      = "has won";
inline constexpr std::string_view kEndTheGameAfterLine = "end the game";
inline constexpr std::string_view kAfterThisMatchLine  = "after this match?";

// The cards: the lobby's heading and count line over kMenuCards of them, from kMenuCardFirstY kMenuCardPitch
// apart, each the connect screens' card in its box at kCardX, kCardWidth by kCardHeight. The cursor is the icon
// library's corners, kMenuSelectMargin outside the cursor's card's box. The scroll arrows stand at kScrollArrowX,
// up over the first card and down under the second.
inline constexpr int kMenuCards        = 2;
inline constexpr int kMenuCardFirstY   = 52;
inline constexpr int kMenuCardPitch    = 36;
inline constexpr int kMenuSelectMargin = 2;
inline constexpr int kMenuUpArrowY     = 44;
inline constexpr int kMenuDownArrowY   = 124;

// The top of the card shown `shown` from the first, 0 or 1.
[[nodiscard]] constexpr int menuCardY(int shown) noexcept { return kMenuCardFirstY + shown * kMenuCardPitch; }

// The standing winner's mark: an arrow at kStandingMarkX pointing at its card, level with the card's score row.
inline constexpr int kMenuMarkDrop = 12;

// The connect screens' card laid out with its box's top at `top` in place of kCardY.
[[nodiscard]] constexpr PlayerCardLayout menuCardLayout(int top) noexcept {
    const int drop = top - kCardY;
    return {.iconX     = kCardLayout.iconX,
            .iconY     = kCardLayout.iconY + drop,
            .textX     = kCardLayout.textX,
            .nameY     = kCardLayout.nameY + drop,
            .scoreY    = kCardLayout.scoreY + drop,
            .recordY   = kCardLayout.recordY + drop,
            .valueEndX = kCardLayout.valueEndX};
}

// The shown card under a pixel - 0 for the first, 1 for the second - its box and its corners' margin around it;
// nothing off both.
[[nodiscard]] constexpr std::optional<int> menuCardAt(int x, int y) noexcept {
    if (x < kCardX - kMenuSelectMargin || x >= kCardX + kCardWidth + kMenuSelectMargin) {
        return std::nullopt;
    }
    for (int shown = 0; shown < kMenuCards; ++shown) {
        const int top = menuCardY(shown);
        if (y >= top - kMenuSelectMargin && y < top + kCardHeight + kMenuSelectMargin) return shown;
    }
    return std::nullopt;
}

// The cards' scroll arrow under a pixel, a glyph's square around each: true for down, false for up, nothing off
// both.
[[nodiscard]] constexpr std::optional<bool> menuScrollArrowAt(int x, int y) noexcept {
    if (x < kScrollArrowX || x >= kScrollArrowX + kGlyph) {
        return std::nullopt;
    }
    if (y >= kMenuDownArrowY && y < kMenuDownArrowY + kGlyph) return true;
    if (y >= kMenuUpArrowY && y < kMenuUpArrowY + kGlyph) return false;
    return std::nullopt;
}

// The card menu: the card's box at kCardMenuCardY, and its rows at connect::kLabelX, kMenuRowPitch apart from
// kCardMenuFirstRowY. The host's menu: its rows the same, from kHostMenuFirstRowY. The cursor stands before the
// row it is on at connect::kCursorX.
inline constexpr int kCardMenuCardY     = 32;
inline constexpr int kCardMenuFirstRowY = 76;
inline constexpr int kHostMenuFirstRowY = 72;
inline constexpr int kMenuRowPitch      = 16;

// The line of row `row` of a menu whose first row stands at `firstY`.
[[nodiscard]] constexpr int menuRowY(int firstY, int row) noexcept { return firstY + row * kMenuRowPitch; }

// The row of a menu of `rows` rows from `firstY` under a pixel: its line and connect::kRowMargin above and below
// it, across the screen; nothing off them.
[[nodiscard]] constexpr std::optional<int> menuRowAt(int firstY, int rows, int x, int y) noexcept {
    if (x < 0 || x >= kScreenWidth) {
        return std::nullopt;
    }
    for (int row = 0; row < rows; ++row) {
        const int line = menuRowY(firstY, row);
        if (y >= line - connect::kRowMargin && y < line + kGlyph + connect::kRowMargin) return row;
    }
    return std::nullopt;
}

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
static_assert(kTieWordsY + kGlyph <= kTieBreakerWordsY, "`the series is tied!` runs into `tie breaker`");
static_assert(kTieBreakerWordsY + kGlyph <= kTieRowsFirstY, "`tie breaker` runs into the first tied player");
static_assert(kTieRowsFirstY + kTieRows * kRosterPitch <= kNoticePressesY, "the tied players run into the presses");
static_assert(static_cast<int>(kSeriesIsTied.size()) * kGlyph <= kScreenWidth,
              "`the series is tied!` is wider than the screen");
static_assert(kResultWordsY + kResultMaxLines * kResultLineStep <= kChoiceFirstRowY - kResultLineStep,
              "who won the room runs into the host's rows");
static_assert(choiceRowY(true) + kGlyph <= kNoticePressesY, "`close room` runs into the presses");
static_assert(choiceRowY(false) + kGlyph + connect::kRowMargin <= choiceRowY(true) - connect::kRowMargin,
              "the host's two rows' lines overlap");
static_assert(connect::kLabelX + static_cast<int>(kPlayAgain.size()) * kGlyph <= kScreenWidth,
              "`play again` runs off the screen");
static_assert(static_cast<int>(kWaitingForTheHost.size()) * kGlyph <= kScreenWidth,
              "`waiting for the host` is wider than the screen");
static_assert(choiceRowAt(connect::kLabelX, choiceRowY(false)) == false &&
                  choiceRowAt(connect::kLabelX, choiceRowY(true)) == true &&
                  !choiceRowAt(connect::kLabelX, kResultWordsY),
              "the host's rows are found on their lines alone");
static_assert(static_cast<int>(kTheNextChallenger.size()) * kGlyph <= kScreenWidth,
              "`the next challenger` is wider than the screen");
static_assert(static_cast<int>(kLobbyHostPresses.size()) * kGlyph <= kScreenWidth,
              "the host's presses are wider than the screen");
static_assert(kPortraitX == 128 && kPortraitY == 112, "the portrait stands where the approved picture has it");
static_assert(kPortraitX >= kPreviewBoxCol * kGlyph &&
                  kPortraitX + kWatchedPictureSide <= (kPreviewBoxCol + kPreviewBoxWidth) * kGlyph &&
                  kPortraitY >= kPreviewBoxRow * kGlyph &&
                  kPortraitY + kWatchedPictureSide <= (kPreviewBoxRow + kPreviewBoxHeight) * kGlyph,
              "the portrait runs out of the next-piece box");
static_assert(kGlassesX == 128 && kGlassesY == 56, "the glasses stand where the approved picture has them");
static_assert(kGlassesX >= kBarStripFirstCol * kGlyph &&
                  kGlassesX + kGlassesWidth <= (kBarStripFirstCol + kBarStripCols) * kGlyph,
              "the glasses run out of the bar's strip");
static_assert((kBarStripFirstCol + kBarStripCols) * kGlyph <= kScreenWidth, "the bar's strip runs off the screen");
static_assert(kRoomCountLineY + kGlyph <= kMenuUpArrowY, "the count line runs into the cards' up arrow");
static_assert(kMenuUpArrowY + kGlyph <= kMenuCardFirstY, "the cards' up arrow runs into the first card");
static_assert(menuCardY(0) + kCardHeight + kMenuSelectMargin <= menuCardY(1) - kMenuSelectMargin,
              "the first card's corners run into the second card's");
static_assert(menuCardY(kMenuCards - 1) + kCardHeight + kMenuSelectMargin <= kMenuDownArrowY,
              "the last card's corners run into the down arrow");
static_assert(kMenuDownArrowY + kGlyph <= kNoticePressesY, "the down arrow runs into the presses");
static_assert(kCardX - kMenuSelectMargin >= 0 && kCardX + kCardWidth + kMenuSelectMargin <= kScreenWidth,
              "a card's corners run off the screen");
static_assert(menuCardLayout(kCardY).nameY == kCardLayout.nameY &&
                  menuCardLayout(kCardY).recordY == kCardLayout.recordY,
              "a card at the connect screens' top is their card");
static_assert(menuCardLayout(kMenuCardFirstY).iconY == 56 && menuCardLayout(kMenuCardFirstY).textX == 28,
              "the first card stands where the approved picture has it");
static_assert(kMenuCardFirstY + kMenuMarkDrop + kGlyph <= kMenuCardFirstY + kCardHeight,
              "the standing winner's mark runs past its card");
static_assert(menuCardAt(kCardX, menuCardY(0)) == 0 && menuCardAt(kCardX, menuCardY(1) + kCardHeight - 1) == 1 &&
                  !menuCardAt(kCardX, kMenuDownArrowY + 1) && !menuCardAt(kCardX, kRoomCountLineY),
              "the cards are found in their boxes alone");
static_assert(static_cast<int>(kMenuHostPresses.size()) * kGlyph <= kScreenWidth,
              "the host's presses are wider than the screen");
static_assert(kCardMenuCardY >= kScreenHeadingY + kGlyph, "the card menu's card runs into the heading");
static_assert(kCardMenuCardY + kCardHeight + connect::kRowMargin <= kCardMenuFirstRowY - connect::kRowMargin,
              "the card menu's card runs into its first row");
static_assert(menuRowY(kCardMenuFirstRowY, 1) + kGlyph + connect::kRowMargin <= kNoticePressesY - connect::kRowMargin,
              "the card menu's last row runs into the presses");
static_assert(menuRowY(kHostMenuFirstRowY, 1) + kGlyph + connect::kRowMargin <= kNoticePressesY - connect::kRowMargin,
              "the host's menu's last row runs into the presses");
static_assert(kMenuRowPitch >= kGlyph + 2 * connect::kRowMargin, "two rows' lines overlap");
static_assert(connect::kLabelX + static_cast<int>(kRemovePlayer.size()) * kGlyph <= kScreenWidth,
              "`remove player` runs off the screen");
static_assert(static_cast<int>(kRemoveFirstWord.size() + 1 + kirpich::kUsernameLength) * kGlyph <= kScreenWidth,
              "`remove` and a full name are wider than the screen");
static_assert(static_cast<int>(kirpich::kUsernameLength + 1 + kHasWonLine.size()) * kGlyph <= kScreenWidth,
              "a full name and `has won` are wider than the screen");
static_assert(menuRowAt(kHostMenuFirstRowY, 2, connect::kLabelX, menuRowY(kHostMenuFirstRowY, 1)) == 1 &&
                  !menuRowAt(kHostMenuFirstRowY, 2, connect::kLabelX, kNoticePressesY),
              "a menu's rows are found on their lines alone");

static_assert(connect::kLabelX + static_cast<int>(kCancelEndGame.size()) * kGlyph <= kScreenWidth,
              "cancel end game fits beside the cursor");
static_assert(static_cast<int>(kAfterThisMatchLine.size()) * kGlyph <= kScreenWidth,
              "the question's second line fits the screen");
// The early-end line wraps to two lines at kFateWidth and `<longest name> has won!` takes one more, from
// kResultWordsY; a line to spare, they stand clear of the host's first row.
static_assert(kirpich::kUsernameLength + 1 + kHasWon.size() <= kFateWidth,
              "the winner's line is one line at its longest name");
static_assert(kResultWordsY + 4 * kResultLineStep <= kChoiceFirstRowY - kResultLineStep,
              "the early-end line and the winner stand above the host's rows");

}  // namespace kirpich::render::room
