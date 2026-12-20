#pragma once

// The state the port's own screens keep.
//
// The cartridge has no bytes for any of this, because it has none of these screens: a third item on
// the title menu, a settings screen, and the confirm that guards erasing the top scores. The layout
// fixtures in tests/fixtures/ tile the original's memory byte for byte, so a synthetic field with no
// address cannot go on GameFlowState or EngineState - the same reason DisplayState is its own struct.
//
// Most of it is small. The two large members are a copy of the background map the display was reading
// and a copy of the object buffer, taken when the settings screen or the statistics menu opens and put
// back when it closes (saveCallerScreen, systems/settings_screen.h). That is what lets the settings
// screen be opened from a paused round and leave it exactly as it was - the paused screen, the hidden
// piece objects, all of it - without rebuilding any of it, though the screens its rows open paint over
// both.
//
// It is ordinary port state: a cold boot returns it to the values below, and so does the reset
// chord. The player's actual settings do NOT live here - they outlive a reset and are saved to disk,
// so they live in src/state/settings.h and reach the screen through its wiring.

#include <array>
#include <cstddef>
#include <cstdint>

#include <kirpich/game_state.h>

#include "state/demo_state.h"     // ActiveDemo
#include "state/display_state.h"  // BackgroundMap
#include "state/engine_state.h"   // EngineState::oam
#include "state/stats_state.h"    // StatFilter, StatGhost

namespace kirpich {

// The settings screen's option rows, in the order the cursor walks them.
//
// They span four pages. The first opens the screens that hold the window's settings, the palette and
// the controls, and carries the row that leaves the game; the second holds the ones that change how
// the game is played; the third holds the name-digits row on its own; the last holds the ones that
// erase what has been recorded. The walk itself is continuous - going down past the last row of a page
// turns to the next one, and up past the first row turns back - so a page is where a row is drawn
// rather than a mode the player has to switch between.
//
// The declaration order IS the layout: the rows run in this order, and a page begins at the row
// kSettingsFirstRowOfPage names for it, so moving a row between pages means moving its enumerator or
// a page's first row rather than editing a table somewhere else.
enum class SettingsRow : std::uint8_t {
    DISPLAY      = 0,
    PALETTE      = 1,
    CONTROLS     = 2,
    EXIT_GAME    = 3,
    GHOST_PIECE  = 4,
    NEW_MODES    = 5,
    FIXES        = 6,
    STATS        = 7,
    NAME_DIGITS  = 8,

    // The four resets share the last page. Each clears one kind of saved record and nothing else,
    // because they are kept in separate documents and a player who wants one gone rarely wants all
    // three; the fourth is there so wanting all three is one answer rather than three.
    RESET_SCORES       = 9,
    RESET_STATS        = 10,
    RESET_ACHIEVEMENTS = 11,
    RESET_ALL          = 12,
};

// How many rows that walk covers. Tied to the last enumerator so the two cannot drift.
inline constexpr std::uint8_t kSettingsRowCount =
    static_cast<std::uint8_t>(SettingsRow::RESET_ALL) + 1;

// The row each page begins with, first page first. A page holds every row from its first row up to
// the next page's first row.
inline constexpr std::array kSettingsFirstRowOfPage{SettingsRow::DISPLAY, SettingsRow::GHOST_PIECE,
                                                    SettingsRow::NAME_DIGITS,
                                                    SettingsRow::RESET_SCORES};

// How many pages there are, and the most rows a page holds - every page lays out its rows on the same
// lines, so no page holds more than there are lines.
inline constexpr std::uint8_t kSettingsPageCount =
    static_cast<std::uint8_t>(kSettingsFirstRowOfPage.size());
inline constexpr std::uint8_t kSettingsRowsPerPage = 4;

// Which page a row is drawn on: the last page whose first row is at or before it.
[[nodiscard]] constexpr std::uint8_t settingsPageOf(SettingsRow row) noexcept {
    std::uint8_t page = 0;
    for (std::uint8_t i = 0; i < kSettingsPageCount; ++i) {
        if (kSettingsFirstRowOfPage[i] <= row) page = i;
    }
    return page;
}

// Where a row sits within its page, counted from the page's first row.
[[nodiscard]] constexpr std::uint8_t settingsRowWithinPage(SettingsRow row) noexcept {
    return static_cast<std::uint8_t>(
        static_cast<std::uint8_t>(row) -
        static_cast<std::uint8_t>(kSettingsFirstRowOfPage[settingsPageOf(row)]));
}

static_assert([] {
    if (kSettingsFirstRowOfPage.front() != SettingsRow::DISPLAY) return false;
    for (std::size_t i = 0; i < kSettingsFirstRowOfPage.size(); ++i) {
        const auto first = static_cast<std::size_t>(kSettingsFirstRowOfPage[i]);
        const auto next  = i + 1 < kSettingsFirstRowOfPage.size()
                               ? static_cast<std::size_t>(kSettingsFirstRowOfPage[i + 1])
                               : std::size_t{kSettingsRowCount};
        if (next <= first || next - first > kSettingsRowsPerPage) return false;
    }
    return true;
}(), "the pages begin at DISPLAY, ascend, and none holds more than kSettingsRowsPerPage rows");

// How many screens deep the stacking screens can go before a push is refused.
//
// The deepest path the game has is three - the title screen, the statistics screen it opens, and the
// branch a row of that opens - so six is headroom rather than a limit anything reaches. It is
// declared here because it is the dimension of the array below; systems/screen_stack.h, which pushes
// and pops, reads it from here for the same reason.
inline constexpr std::size_t kScreenStackDepth = 6;

// A statistics picker axis folded away: every starting level, or every start height or rise, rather
// than one of them.
//
// It sits outside the ten levels and the six variants rather than at index 0, because 0 is a level a
// player can actually pick - a picker whose first position meant level 0 could not express "all of
// them", which is the position a mode's own aggregate is read at.
inline constexpr std::uint8_t kStatAxisAll = 0xFF;

// What the confirm screen is currently guarding. Both of its actions are ones a player cannot undo,
// which is why neither happens without it.
enum class ConfirmAction : std::uint8_t {
    ERASE_SCORES       = 0,
    EXIT_GAME          = 1,
    ERASE_STATS        = 2,
    ERASE_ACHIEVEMENTS = 3,
    ERASE_EVERYTHING   = 4,
};

struct ScreenUiState {
    // Whether the title screen's cursor is on the bottom row rather than on the player-count pair.
    // The pair's own choice is MultiplayerState::isMultiplayer, which this does not disturb: moving
    // down to the bottom row and back up leaves the player count where the player left it.
    bool titleSettingsSelected = false;

    // Which of the bottom row's two cells the cursor is on: the stats item when set, the settings
    // item when clear. The row holds two items only while the player has the statistics switched on
    // (Settings::showStats); with one item this is ignored, and moving up and back down leaves it
    // where the player left it, exactly as the player count above it is left.
    bool titleStatsColumn = false;

    // Which option row the settings cursor is on.
    SettingsRow settingsRow = SettingsRow::DISPLAY;

    // The blink phase every screen the port draws itself shares: the settings screen's cursor, the
    // confirm's, and any screen either of them opens. One flag serves all of them because only one is
    // ever on screen, and they all count the same frame timer.
    bool cursorVisible = true;

    // Which of the config screen's third-section choices is current: the right-hand one when set.
    // The section is a port surface with no cartridge byte behind it, so its choice lives here with
    // the rest of the port's own screen state.
    bool modeOptionRight = false;

    // Which option a carousel screen is showing (systems/carousel_screen.h). One field serves every
    // carousel instance for the same reason one blink flag serves every screen: only one is ever on
    // screen, and each instance's init starts it back at the first option.
    std::uint8_t carouselOption = 0;

    // The confirm's choice, and which of the two actions it is currently guarding. It opens on "no"
    // every time, so a player who reaches it by accident leaves it by pressing anything that acts.
    // Which of the confirm screen's two answers the cursor is on. Not "yes": the answers are the
    // caller's to name, and one confirm offers "no"/"yes" while another offers two destinations
    // neither of which is a refusal.
    bool          confirmRight   = false;
    ConfirmAction pendingConfirm = ConfirmAction::ERASE_SCORES;

    // Which row a list screen's cursor is on, the first row its window shows, and how many rows the
    // list held when it was last painted (systems/list_screen.h). Three fields serve every list
    // instance for the same reason one serves every carousel: only one list is ever on screen, and
    // each instance's init starts them at zero.
    //
    // The count is here because the two end indicators are drawn by the render bridge, which has no
    // way to ask an instance how long its list is; the screen records what it drew.
    std::uint8_t listRow   = 0;
    std::uint8_t listTop   = 0;
    std::uint8_t listCount = 0;

    // Which of the statistics screen's six rows the player took, which page of that branch is up,
    // and how many pages it holds (systems/page_screen.h, systems/stats_pages.h).
    //
    // They are NOT the list's three fields above. The statistics screen sits under the page screen on
    // the navigation stack and is returned to without being re-initialised, so its row has to survive
    // the visit; sharing the fields would put the player back on its first row every time they came
    // out of a branch.
    //
    // The count is here for the same reason the list's is: the two page arrows are drawn by the
    // render bridge, which has no way to ask the branch how many pages it has, so the screen records
    // what it drew.
    std::uint8_t statsBranch    = 0;
    std::uint8_t statsPage      = 0;
    std::uint8_t statsPageCount = 0;

    // The picker a branch's pages share, so the figures and the piece counts on them are read for one
    // selection and change together as it moves. Both axes open on kStatAxisAll - the branch's own
    // aggregate - and statsPickerRow is which row the cursor is on, on any branch with a picker.
    //
    // A game type's level axis also carries heart, once heart has been unlocked: positions 0-9 are
    // the cartridge levels and 10-19 the same numbers played in heart mode (totalsForSelection,
    // systems/stats.cpp). The 2p branch reads a start height from statsVariant the same way - 0-5
    // normal, 6-11 heart (twoPlayerTotals) - and leaves statsLevel alone. So neither needs a separate
    // heart field; the 2p branch's second row, the ghost piece, is statsGhost below.
    std::uint8_t statsLevel     = kStatAxisAll;
    std::uint8_t statsVariant   = kStatAxisAll;
    std::uint8_t statsPickerRow = 0;

    // The All Time branch's two picker rows - players and heart - read by the all-time pages and
    // their folds (systems/stats_pages.h). Both open on ALL, the whole game, and the chooser resets
    // them whenever a branch is chosen. The 2p branch and the game types' branches carry heart on
    // their own picker axis instead (statsVariant and statsLevel above), so they never read this.
    StatFilter statsFilter{};

    // The 2p branch's second picker row, the ghost piece: the rounds without it, with it, or both
    // folded together. It opens on ALL, and the chooser resets it with the rest of the picker whenever
    // a branch is chosen. No other branch reads it.
    StatGhost statsGhost = StatGhost::ALL;

    // Where the stacking screens came from, deepest last, and how many of them are on it.
    //
    // The screens the settings screen opens hard-code their parent, which works because each has
    // exactly one. The screens reached from the title screen's stats item are three deep and share
    // their machinery, so each one records where it was entered from and comes back to it -
    // systems/screen_stack.h holds the two calls.
    //
    // An array and a count rather than a BoundedVec: that type is construct-only by design, and a
    // stack has to be pushed and popped.
    std::array<GameState, kScreenStackDepth> screenStack{};
    std::uint8_t                             screenStackDepth = 0;

    // The state to return to when the player leaves: the title screen, or the paused round the
    // screen was opened from.
    GameState settingsReturn = GameState::TITLE_SCREEN;

    // Whether the settings screen is up, or any screen it opens: set by openSettings and cleared by
    // closeSettings (systems/settings_screen.h). What a two-player round reads to know it is covered.
    bool settingsOpen = false;

    // Whether the settings screen shows its back arrow: while the mouse is over the picture
    // (systems/back_button.h).
    bool settingsMouseHere = false;

    // What the caller's frame timer held. The settings cursor blinks on that timer, so it is put
    // back rather than left wherever the blink happened to stop.
    std::uint8_t savedTimer1 = 0;

    // The caller's screen, taken on the way in and put back on the way out (saveCallerScreen,
    // systems/settings_screen.h). The map is whichever one the display was reading - the first at the
    // title screen, the second in a paused round. The settings screen is drawn as layers and reads
    // neither; it saves them for the screens its rows open, which paint over that map and place their
    // arrows in the object buffer, and the statistics screens save them for the same reason.
    BackgroundMap              savedMap{};
    decltype(EngineState::oam) savedOam{};

    // The tile art the caller was drawing through. Saving selects the copyright-and-title set while a
    // port screen is up, because that is the set the game's own selector arrow lives in - the same index
    // is a solid block under the gameplay art - and the screens that place that arrow as an object draw
    // it through the set selected.
    TileSheet savedSheet = TileSheet::COPYRIGHT_TITLE;

    // Which demo the caller had running, taken on the way in and put back on the way out.
    //
    // The sound driver reads this byte and blanks all four cue mailboxes before playing while it is
    // non-zero, so a demo's recorded button presses make no sound (audio.asm:73-80). Nothing clears
    // it when a demo ends - only starting a round does - which is why the cartridge's title music
    // does not come back after an attract demo. That suppression is the cartridge's, and it covers
    // the cartridge's screens. This one is the port's own and is not a demo, so the gate is lifted
    // while it is up: without that, every sound the screen makes is swallowed for the rest of a
    // session in which a demo has played once.
    //
    // Lifting it changes nothing else. The three gameplay paths that read the demo number
    // (systems/piece.cpp, systems/gameplay.cpp) do not run while this screen holds the dispatcher,
    // and the two exits that do not restore it are right not to: leaving the program needs no state,
    // and returning to the title runs a soft reset, which boots the demo state along with the rest.
    ActiveDemo savedActiveDemo = ActiveDemo::NONE;

    // Return every field to its boot value.
    void reset() { *this = ScreenUiState{}; }

    friend bool operator==(const ScreenUiState&, const ScreenUiState&) = default;
};

}  // namespace kirpich
