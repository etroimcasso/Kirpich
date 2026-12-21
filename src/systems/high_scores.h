#pragma once

// Top-score recording: comparing a finished round's score against the stored table, inserting it,
// staging the three ranked rows for display, flushing them to the background map, and running the
// name-entry screen where the player spells a name for a score that made the table.
//
// The flow. Each difficulty screen refreshes its table by calling one of the two slice walks
// (updateTypeATopScores / updateTypeBTopScores), which pick the (level) or (level, height) group of
// three ranked entries, compare the round's score against them, insert it if it beat one, re-stage
// all three rows, and ask for a redraw. An insert also seeds a blank name and sets the new-top-score
// flag, which routes the difficulty screen into name entry instead of level selection. enterTopScore
// runs that screen: a blinking cursor over the six name cells, a letter wheel on up and down, A and B
// to move across the columns, and Start to submit; the keyboard types into it and the mouse picks a
// cell and turns its letter. Submitting hands the finished table to the save seam and returns to the
// level picker.
//
// Two grids, written differently. The three staged rows live in the board (PlayingFieldState), which
// is the game's own copy of the background; drawTopScoresToVram copies them into the displayed map on
// the frame a redraw was asked for. Name entry does not go through the board at all - it writes the
// cursor glyph straight into the map, so the board keeps whatever the staged row last held for that
// cell. Both destinations, and why they differ, are tabulated in docs/contracts/screen.md section 5.
//
// Scores are decimal here, as they are everywhere in the port; the packed-decimal wire form belongs
// to the persistence codec. The full behaviour - slice geometry, the rank inversion, the display
// quirks preserved verbatim, and the letter wheel's exact domain - is in
// docs/contracts/high-score-state.md.

#include <cstddef>
#include <cstdint>
#include <functional>

#include "state/high_score_state.h"
#include "state/settings.h"
#include "systems/game_context.h"

namespace kirpich::systems {

class GameStateDispatcher;

// ── Where the three ranked rows sit ─────────────────────────────────────────────────────────────
//
// The staged rows occupy the same coordinates in the board and in the map: three rows from row 13,
// each fourteen cells wide from column 4 - a six-cell name, a two-cell gap, then a six-digit score.
// The board and map addresses the original uses ($C9A4 and $99A4) are one $3000 offset apart, the
// same fixed relation every other board-to-map carry uses.

inline constexpr std::size_t kTopScoreRowCount   = 3;   // three ranked entries per slice
inline constexpr std::size_t kTopScoreTopRow     = 13;  // $C9A4 / $99A4
inline constexpr std::size_t kTopScoreNameCol    = 4;
inline constexpr std::size_t kTopScoreNameLength = 6;   // six name glyphs
inline constexpr std::size_t kTopScoreScoreCol   = 12;  // $C9AC / $99AC - after a two-cell gap
inline constexpr std::size_t kTopScoreDigits     = 6;   // three packed-decimal pairs
inline constexpr std::size_t kTopScoreFieldWidth = 14;  // name + gap + score

// The map row a name is entered on, for the rank it was inserted at (HighScoreState::newScoreRank,
// the inverted counter): rank 3, the best entry, is the top of the three rows.
[[nodiscard]] constexpr std::size_t topScoreNameRow(std::uint8_t rank) noexcept {
    return kTopScoreTopRow + (kTopScoreRowCount - rank);
}

// The frame interval the name-entry cursor blinks on, and the reload the wheel's key repeat shares
// with the piece shift (systems/input.h owns the repeat constants themselves).
inline constexpr std::uint8_t kNameEntryBlinkInterval = 7;

// ── The save seam ───────────────────────────────────────────────────────────────────────────────
//
// Called with the finished table when a name is submitted. The port persists top scores across
// launches, which the original cannot do; keeping it a seam is what leaves this layer free of the
// engine's save types. The default is empty, so a build with no save store still runs name entry.
using TopScoreSaved = std::function<void(const HighScoreState&)>;

// ── The routines ────────────────────────────────────────────────────────────────────────────────

// Fill all three staged rows with the empty-cell glyph. Both slice walks begin with this, so a rank
// whose score prints nothing leaves the ellipses showing.
void clearTopScoreFields(GameContext& game);

// Refresh the Type A table for the chosen level: clear the staged rows, compare and possibly insert
// the round's score, re-stage all three rows, clear the score and statistics, and ask for a redraw.
void updateTypeATopScores(GameContext& game);

// The Type B equivalent, for the chosen level and starting height.
void updateTypeBTopScores(GameContext& game);

// The same, for Type C's table: the slice for the level its own difficulty screen has chosen.
void updateTypeCTopScores(GameContext& game);

// Copy the staged names and scores from the board into the displayed map, then clear the redraw
// request. The two-cell gap between each name and its score is stepped over, not copied, so whatever
// the screen's backdrop put there survives. Does nothing unless a redraw was asked for. The frame
// loop calls this on every tick as part of the frame's last beat, where the original runs it.
void drawTopScoresToVram(GameContext& game);

// The name-entry screen, run once per frame while it is the current state. Blinks the cursor, walks
// the letter wheel on up and down, moves across the six columns on A and B, and submits on Start -
// which cues the menu music, clears the new-top-score flag, hands the table to `saved`, and returns
// to the level picker for the game type just played.
//
// The wheel is the cartridge's: `a` to `z`, the period, the hyphen and the multiplication sign - with
// a heart after it in heart mode - then the space, and round to `a`. While `settings` has
// Settings::nameDigits on, the digits `0` to `9` follow those symbols, ahead of the space, so up from
// the last symbol is `0`, up from `9` is the space, and `a` still follows the space. A null `settings`
// reads as off.
//
// A cell nothing has been entered into holds the empty-cell glyph (CharTile::ELLIPSIS). A moves the
// cursor on and starts such a cell at `a`; Up and Down turn one as they turn the space.
//
// Beside the cartridge's buttons, each frame takes, in this order:
//
//   - Typed text (JoypadState::typed), as a text field takes it (systems/text_field.h). A character on
//     the wheel - a capital written as its small letter, `×` and in heart mode `♥` as those glyphs -
//     lands in the picked cell and moves the cursor on, settling the cell it leaves; on the last cell it
//     replaces that cell and the cursor stays. A character off the wheel is dropped. A Backspace empties
//     the picked cell when something is in it, and otherwise empties the cell before and moves back to
//     it; on an empty first cell it does nothing. Typing cues nothing, and never submits.
//   - The mouse (JoypadState::pointer). The up and down arrows over and under the picked cell are there
//     while the mouse is over the picture (SelectionScreensState::mouseHere, kept with mouseHereNow); a
//     click on one turns the cell once as Up or Down does, with TINK. A click on the picked cell is A. A
//     click on another cell settles the picked one and picks it - past the end of the name, the first
//     cell after it - starting it at `a` if nothing is in it. The right button is B.
//   - Left and Right, on the key repeat: they move the cursor a cell, settling the one it leaves, and
//     stop at the first and the last cell. They cue nothing and change no cell.
//
// The mouse's clicks and the presses are each the whole frame's input once one acts, as the
// cartridge's directions are; typed text is written before either is read.
void enterTopScore(GameContext& game, const TopScoreSaved& saved = {},
                   const Settings* settings = nullptr);

// Whether a name is being entered, and so whether the host declares text input for the tick
// (textFieldFocused, systems/text_input.h): while it is, the keys that type - X, Z and Backspace with
// the default controls - type rather than act as A, B and Select.
[[nodiscard]] bool topScoreNaming(const GameContext& game) noexcept;

// Install the name-entry handler into its dispatch slot, binding the save seam and the settings the
// wheel reads its digits flag from. `settings` must outlive the dispatcher; null reads as off.
void installHighScoreHandlers(GameStateDispatcher& dispatcher, const TopScoreSaved& saved = {},
                              const Settings* settings = nullptr);

}  // namespace kirpich::systems
