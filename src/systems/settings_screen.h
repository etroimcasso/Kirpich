#pragma once

// The settings screen and the confirm that guards erasing a record or ending the game.
//
// Two screens, two game states: SETTINGS and RESET_CONFIRM, each a handler that reads input once a frame. Neither
// writes the background map or the object buffer. Each is drawn as layers by the render layer from the state kept
// here: the settings screen by SettingsScreen (render/screens/settings/screen.h), the confirm, which is the shared
// two-answer question (systems/yes_no_question.h), by ResetConfirm (render/screens/settings/reset_confirm.h). The
// handlers are free functions on GameContext, the same shape as the menu, title and gameplay handlers, and they own
// no state of their own: the cursor and the caller's saved screen live on GameContext (state/screen_ui_state.h), and
// the player's settings live outside it and reach these functions through the wiring below.
//
// The settings screen is opened from three places - the title screen's settings item, A in a paused round, and
// Start while a room's match is watched - and returns to whichever one it came from. Opening it enters SETTINGS at
// once, so it is drawn from the frame it opens on. It also saves the caller's whole screen (saveCallerScreen below),
// and leaving puts that screen back: a paused round comes back with its paused screen, its hidden piece objects and
// its music exactly as they were.
//
// The font has no colon, no slash and no question mark, which is why a page heading reads "settings 1" and every
// question is asked without one.

#include <cstddef>
#include <cstdint>
#include <functional>
#include <string_view>

#include "state/achievement_state.h"
#include "state/high_score_state.h"
#include "state/settings.h"
#include "state/stats_state.h"
#include "systems/game_context.h"

namespace kirpich::systems {

class GameStateDispatcher;

// ── Where the parts of the screen sit ─────────────────────────────────────────────────────────────
//
// The settings screen, the screens its rows open and the render components that draw those screens
// all read their geometry from here, so a row on one of them lines up with a row on any other.
//
// Cells, not pixels: (row, column) of the screen's grid of eight-pixel cells, the grid the background map is laid
// out on. A component that places sprites multiplies by the cell's eight pixels (src/render/components/option_row.h).

// An option row's place on its page. Every page lays its rows out the same way, and so does every
// screen the page opens.
inline constexpr std::size_t kSettingsFirstRow  = 5;
inline constexpr std::size_t kSettingsRowStride = 3;

[[nodiscard]] constexpr std::size_t settingsRowLine(SettingsRow row) noexcept {
    return kSettingsFirstRow + kSettingsRowStride * settingsRowWithinPage(row);
}

// The label starts on column 3, and the cursor stands on column 1, two cells to its left.
inline constexpr std::size_t kLabelCol  = 3;
inline constexpr std::size_t kCursorCol = 1;

// Every row that holds a choice is a scroller: an arrow, the value, an arrow. One geometry for all of
// them, so the arrows line up down the screen instead of each row placing its own.
//
// The value starts at the field's first cell and runs right, so every value begins in the same column
// and the rows read as one list - "off", "on", "4x" and a palette number all start where "off" starts.
// A value shorter than the field leaves the cells after it empty.
//
// The arrows sit at fixed columns rather than beside the text, so they stay put as a value changes
// width. A row whose value cannot go further that way simply has no arrow on that side. The left arrow
// clears the longest label a scroller row carries: "fullscreen" is ten cells from column 3 and so ends
// on column 12.
inline constexpr std::size_t kOptionLeftArrowCol  = 13;
inline constexpr std::size_t kOptionValueCol      = 15;
inline constexpr std::size_t kOptionValueWidth    = 3;  // "off" is the widest value a row carries
inline constexpr std::size_t kOptionRightArrowCol = 19;

// The last cell of the value field. A value never runs past it.
inline constexpr std::size_t kOptionValueEnd = kOptionValueCol + kOptionValueWidth - 1;

// A row whose values are longer than the field above takes the rotation editor's selector shape: a
// label of at most seven letters from column 3, the left arrow on column 10, the value from column
// 11, up to eight cells, and the right arrow on the same column as every other row's. A value of all
// eight ends on the cell beside that arrow.
inline constexpr std::size_t kWideOptionLeftArrowCol = 10;
inline constexpr std::size_t kWideOptionValueCol     = 11;
inline constexpr std::size_t kWideOptionValueWidth   = 8;
inline constexpr std::size_t kWideOptionLabelWidth   = kWideOptionLeftArrowCol - kLabelCol;  // 7
static_assert(kWideOptionValueCol + kWideOptionValueWidth <= kOptionRightArrowCol,
              "a wide row's value ends before the right arrow's column");

// Every screen the settings screen owns or opens puts its heading on the same row, and the screens
// that open from it match, so they read as siblings.
inline constexpr std::size_t kScreenTitleRow = 2;

// The arrows that say there is another screen in a direction: one above the heading, one below the
// body. Centred, so they belong to the screen rather than to a row.
//
// The up arrow sits ABOVE the heading, and that is the whole point of it. An arrow drawn over a
// screen's text says the TEXT moves; an arrow above the heading says the SCREEN does. It is derived
// from the heading's row rather than written as a number of its own, so a screen cannot end up
// drawing one under its heading without moving the heading itself.
inline constexpr std::size_t kPageArrowCol     = 10;
inline constexpr std::size_t kPageUpArrowRow   = kScreenTitleRow - 1;
inline constexpr std::size_t kPageDownArrowRow = 16;

// A confirm: the question that guards a row whose effect cannot be taken back. Its title stands on the
// heading row, its question on two lines below - two because the font has no question mark and
// "erase all high scores" is one cell wider than the screen - and its two answers on one line, each
// with a cursor two cells before it. Every confirm in the family is laid out from these, so every
// question reads the same.
inline constexpr std::size_t kConfirmQuestionFirstRow  = 5;
inline constexpr std::size_t kConfirmQuestionSecondRow = 7;
inline constexpr std::size_t kConfirmChoiceRow         = 11;
inline constexpr std::size_t kConfirmCursorGap         = 2;  // cursor to the word it points at
inline constexpr std::size_t kConfirmChoiceGap         = 2;  // one answer to the next one's cursor
inline constexpr std::size_t kConfirmScreenCols        = 20;

// Where a confirm's two answers start.
struct ConfirmChoiceColumns {
    std::size_t left;
    std::size_t right;
};

// The pair is centered as a block - cursor, word, gap, cursor, word - rather than nailed to fixed
// columns, so a pair of long answers still fits the screen. For "no" and "yes" it lands on columns 6
// and 12; each answer's cursor stands kConfirmCursorGap cells before it.
[[nodiscard]] constexpr ConfirmChoiceColumns confirmChoiceColumns(std::size_t leftLength,
                                                                  std::size_t rightLength) noexcept {
    const std::size_t block =
        kConfirmCursorGap + leftLength + kConfirmChoiceGap + kConfirmCursorGap + rightLength;
    const std::size_t start = block >= kConfirmScreenCols ? 0 : (kConfirmScreenCols - block) / 2;
    const std::size_t left  = start + kConfirmCursorGap;
    return {left, left + leftLength + kConfirmChoiceGap + kConfirmCursorGap};
}

// Everything the settings screens need from outside the game state.
//
// `settings` is the live value the screen edits — the host owns it, because it outlives a reset and
// is saved to disk. `apply` puts a change into effect on the window, and `save` writes it out; both
// fire on every change, so a player who changes something and quits comes back to it. `saveScores`
// persists the cleared tables when the confirm is answered yes. Every seam defaults to inert, so a
// build that installs only the screens still runs.
struct SettingsWiring {
    Settings*                                  settings = nullptr;
    std::function<void(const Settings&)>       apply;
    std::function<void(const Settings&)>       save;
    std::function<void(const HighScoreState&)> saveScores;

    // The other two records a reset row can clear. Each is persisted in its own document, so clearing
    // one writes only that one and leaves the others as they are - which is the whole reason the rows
    // are separate.
    std::function<void(const StatsState&)>       saveStats;
    std::function<void(const AchievementState&)> saveAchievements;

    // Closes out the round being left for the title screen. The exit confirm calls it on the "title"
    // answer, before the machine is reset: the host ends the round's recording and, in a two-player
    // game, closes the link, which is how the other copy learns this one has gone. Unset, the answer
    // only resets the machine.
    std::function<void()> leaveRound;

    // Ends the run. The confirm calls it once the player has answered yes; what ending the run means
    // is the host's business, and a build without one simply has an Exit row that does nothing.
    std::function<void()> exit;

    // The settings as they stand, or the defaults when the host installed none. Every screen reads
    // them through this, so a build with no settings behind it draws the defaults rather than
    // needing a null check of its own.
    [[nodiscard]] Settings current() const {
        return settings != nullptr ? *settings : Settings{};
    }
};

// ── Shared with the screens the settings screen opens ─────────────────────────────────────────────

// Place one scroller row's two arrows into object entries `entry` and `entry + 1`, at the map row
// `line`: the left arrow on kOptionLeftArrowCol, the right on kOptionRightArrowCol. An arrow is placed
// only where the value can still move that way; the other entry is emptied, so the ends of a range
// are visible rather than something a player finds by pressing.
void placeScrollerArrows(GameContext& game, std::size_t entry, std::size_t line, bool left,
                         bool right);

// The same for a wide row: the left arrow on kWideOptionLeftArrowCol, the right on
// kOptionRightArrowCol, with the same two entries and the same end-of-range rule.
void placeWideScrollerArrows(GameContext& game, std::size_t entry, std::size_t line, bool left,
                             bool right);

// The interval the cursor holds for between toggles, in frames - the one the game's own selection
// screens blink on. A screen arms the frame timer with it as it opens.
inline constexpr std::uint8_t kScreenBlinkFrames = 16;

// Hold the cursor while the frame timer counts, then toggle it and reload kScreenBlinkFrames. The
// dispatcher decrements the timer after the handler runs.
//
// One blink for every screen the port draws itself, because they all count the same timer and only
// one of them is ever on screen (see ScreenUiState::cursorVisible).
void blinkScreenCursor(GameContext& game);

// Put a changed set of settings into effect: store it in `*wiring.settings`, cue the menu move, then
// fire `apply` and `save` in that order. A change that lands on the settings already held is an end
// stop - nothing is written, nothing is cued, and neither seam fires - and so is a wiring with no
// settings behind it. Returns whether anything changed.
bool changeSettings(GameContext& game, const SettingsWiring& wiring, const Settings& next);

// Hand control back to the settings screen, the cursor still on the row that opened the screen being left, shown at
// once with the blink armed, and the back arrow shown if the mouse is over the picture. Cues the screen change. Used
// by the screens it opens - the confirm, the Display, Palette and Controls screens, the carousels and the mode
// screen. It saves nothing: the caller's screen was saved when the settings screen opened, and opening it again would
// save the screen being left as the caller's.
void returnToSettings(GameContext& game, const SettingsWiring& wiring);

// Take the caller's whole screen, and put it back.
//
// Saving copies the background map the display is reading, the object buffer, the frame timer and the tile sheet
// into ScreenUiState, then does what every port screen needs before it draws: it empties the object buffer, selects
// the copyright-and-title art (the set the game's own selector arrow is a tile of), and lifts the sound driver's demo
// gate for as long as the screen is up (see ScreenUiState::savedActiveDemo for why). Restoring puts every one of them
// back and forgets every object's past position (GameContext::oamSources), so nothing on screen eases in from where
// it stood before. It does not choose a state to hand control to - that is the caller's, because the screens that
// use this leave in different directions.
//
// Two screens call the pair: the settings screen and the statistics menu (systems/stats_screens.h). The settings
// screen is drawn as layers and reads none of what it saves except the timer, which its cursor blinks on, and the
// demo gate. It saves the rest because the screens its rows open - the ghost, new-modes, fixes, stats and
// name-digits screens - paint the background map and place their arrows as objects against the copyright-and-title
// sheet, and the caller's screen has to be whole again when the settings screen closes. The statistics screens do
// the same for themselves.
//
// One saved screen serves every port screen, because only one of them is ever up. A screen opened on top of another
// does NOT save again: what it covers belongs to the screen it was opened from, and saving it would store that
// screen as the one the player returns to.
void saveCallerScreen(GameContext& game);
void restoreCallerScreen(GameContext& game);

// ── Opening ───────────────────────────────────────────────────────────────────────────────────────

// Open the settings screen from whatever is up: remember the current state as the one to return to, save the
// caller's screen (saveCallerScreen), put the cursor on the display row, shown with the blink armed, note whether
// the mouse is over the picture, cue the screen change, and enter SETTINGS. The screen is drawn from the frame this
// is called on. Called by the title screen's settings item, by A in a paused round, and by Start while a room's
// match is watched.
void openSettings(GameContext& game);

// Take the settings screen down, or whichever screen it has opened, with no press: the caller's screen put back
// (restoreCallerScreen) and the caller's state dispatched next. Changes already made stay made. Leaving with B comes
// through here; so do a two-player round resuming underneath (twoPlayerPauseBeat, systems/two_player_round.h), the
// other copy leaving (peerLeft, systems/link_notice.h) and a watched match ending. Call it only while
// ScreenUiState::settingsOpen is set.
void closeSettings(GameContext& game);

// ── State handlers ────────────────────────────────────────────────────────────────────────────────

// SETTINGS - one frame of the screen: blink the cursor, then take the mouse, then the buttons.
//
// The buttons: Up and Down walk the cursor through the rows across the pages, stopping at both ends; Right, Confirm
// and Start open the screen a row points into; Confirm and Start on a row that erases something or ends the game
// open the confirm (openResetConfirm); B leaves.
//
// The mouse: the right button or a click on the back arrow leaves, as B does; a click on a page arrow turns to that
// page with the cursor on its first row; moving onto a row puts the cursor there, shown at once; a click on a row
// does what Confirm does on it. Where each part stands for the mouse is in render/screens/settings/layout.h.
//
// No row holds a value of its own; the values live on the screens the rows open. A locked row (settingsRowLocked)
// stays in the walk and under the mouse, its label is drawn dimmed, it carries no arrow, and a press or a click on it
// opens nothing and cues nothing.
void settingsScreen(GameContext& game, const SettingsWiring& wiring);

// Whether a row of the settings screen is locked, because what it opens cannot act. The palette row is
// while the DMG look holds the palette (paletteLocked, state/settings.h). The ghost row is while the
// screen is over a two-player round (settingsOverTwoPlayerRound, systems/picture.h), where the game's
// own rule decides the shadow (GameRules::ghost, state/game_rules.h). No other row locks.
[[nodiscard]] bool settingsRowLocked(SettingsRow row, const Settings& settings,
                                     bool overTwoPlayerRound) noexcept;

// Which arrows a row of the settings screen carries. No row holds a value, so a row never has a left arrow; a row
// that opens a screen has the right one, saying there is a screen through it, unless it is locked. An action row -
// the exit and the four resets - has neither.
struct SettingsRowReach {
    bool left  = false;
    bool right = false;
};
[[nodiscard]] SettingsRowReach settingsRowReach(SettingsRow row, const Settings& settings,
                                                bool overTwoPlayerRound) noexcept;

// The label a row reads on the settings screen.
[[nodiscard]] std::string_view settingsRowLabel(SettingsRow row);

// A page's heading: "settings 1" for the first page, then "enhancements 1" to "enhancements 3". Each family counts
// from one, and a space stands where a slash would. Empty for a page past the last.
[[nodiscard]] std::string_view settingsPageTitle(std::uint8_t page);

// What the confirm says: a heading, two lines of question, the second of which may be empty, and its two answers.
struct ConfirmContent {
    std::string_view title;
    std::string_view first;
    std::string_view second;
    std::string_view leftChoice;
    std::string_view rightChoice;
};

// The words of the confirm that is up, by the action it guards and, for the exit, where the settings screen was
// opened from. The render layer draws them (ResetConfirm, render/screens/settings/reset_confirm.h); the confirm
// writes nothing into the map.
[[nodiscard]] ConfirmContent resetConfirmContent(const ScreenUiState& ui);

// Open the confirm guarding `action`, on its left answer: "no" for a row that erases something and for the exit
// asked from the title screen, "title" for the exit asked from a round. The cursor is shown with the blink armed and
// the screen change cued; enters RESET_CONFIRM, which is drawn from the frame this is called on.
void openResetConfirm(GameContext& game, ConfirmAction action);

// RESET_CONFIRM — one frame of the confirm: blink the cursor, and act on the answer given. It is the shared
// two-answer question, so the buttons and the mouse do here what they do on every other (twoChoiceFrame,
// systems/yes_no_question.h).
//
// For a row that erases something, "yes" clears what the row names and writes it out, and both answers
// return to the settings screen. For the exit, the right answer calls SettingsWiring::exit and the
// confirm stays up until the run ends. The left one is "no" when the settings screen was opened from
// the title screen, and returns to it; from a round it is "title", which calls
// SettingsWiring::leaveRound, resets the machine (softReset, systems/boot.h) and goes to
// INIT_TITLE_SCREEN. Going back returns to the settings screen from every question.
void resetConfirmScreen(GameContext& game, const SettingsWiring& wiring);

// ── Installer ─────────────────────────────────────────────────────────────────────────────────────

// Install the two handlers, SETTINGS and RESET_CONFIRM, into their dispatch slots.
void installSettingsHandlers(GameStateDispatcher& dispatcher, SettingsWiring wiring);

}  // namespace kirpich::systems
