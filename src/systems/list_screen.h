#pragma once

// A scrollable list: a heading, a window of rows, a cursor that walks them, and a row the player can
// act on. Up and down move the cursor; the window follows it when it would leave; A or Start reports
// the row; B goes back to whatever opened the screen.
//
// It is a general screen machine, beside the carousel (systems/carousel_screen.h), and it exists
// because the carousel cannot do this: a carousel shows one option per screen, and a list of sixty
// combinations or a readout of ten figures needs a window over rows that do not fit.
//
// The machine owns nothing per-instance. How many rows there are, what each one says, and what acting
// on one does all arrive through the wiring, so a second list is a second install rather than a second
// screen. The heading arrives the same way, which is what lets one instance title itself from what the
// player chose on the one before it. The statistics screen is its instance.
//
// This file is the machine's logic: how it opens, what a press or a click does, and the wiring an
// instance is installed with. It writes neither the background map nor the object buffer; its picture
// is ListScreen (render/screens/list/screen.h), drawn from the frame it opens on, which asks the
// instance's wiring for the heading, the count and the words of each row in the window (listWiringFor).
//
// **The screen never holds a row.** It asks for a row's words when it draws it and keeps nothing, so a
// row whose text has to be computed - a duration, a total, a name assembled from two numbers - is
// formatted when it is asked for.
//
// The two end indicators are the shared page arrows, drawn only where there is more list in that
// direction - the range-end law every option row in the game follows.
//
// Which row is selected, which one the window starts at and whether the mouse is over the picture live
// on ScreenUiState: only one list is ever on screen, and each opening starts the first two at zero.

#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>
#include <string_view>

#include <kirpich/game_state.h>

#include "systems/game_context.h"
#include "systems/settings_screen.h"  // the shared heading and page-arrow geometry

namespace kirpich::systems {

class GameStateDispatcher;

// ── Where the drawn parts sit ─────────────────────────────────────────────────────────────────────
//
// On the cell grid the settings screens share. The heading is the row every screen in this family
// uses, which is also what places the up arrow above it. The rows run one to a line so a long list
// shows as much of itself as it can.

inline constexpr std::size_t kListFirstRow = 5;
inline constexpr std::size_t kListLastRow  = 15;
inline constexpr std::size_t kListRows     = kListLastRow - kListFirstRow + 1;

// Where the cursor sits, and the column a row's words start in. Both match the settings screen's, so a
// list reads as a sibling of the screens the player walked to get here.
inline constexpr std::size_t kListCursorCol = 1;
inline constexpr std::size_t kListTextCol   = 3;

static_assert(kListLastRow < kPageDownArrowRow,
              "the rows must stop short of the down arrow's row, or the arrow would sit on a row");

// Which line a visible row is drawn on. `offset` counts from the top of the window, not from the top of
// the list.
[[nodiscard]] constexpr std::size_t listRowLine(std::size_t offset) noexcept {
    return kListFirstRow + offset;
}

// Everything one instance needs from outside the game state.
//
// `title` and `count` are asked each frame, so an instance can name itself from what the player chose
// on the screen before it and can show a list whose length is not fixed. `rowText` is a row's words, from
// kListTextCol rightwards; it is handed the game, because a row can carry a figure read from it. `chose`
// is the row the player acted on. `back` is what B does; a wiring that leaves it unset pops the navigation
// stack, which is what every list in the statistics tree wants.
struct ListWiring {
    std::function<std::string_view()>                             title;
    std::function<std::size_t()>                                  count;
    std::function<std::string(const GameContext&, std::size_t row)> rowText;
    std::function<void(GameContext&, std::size_t row)>            chose;
    std::function<void(GameContext&)>                             back;
};

// How many rows the instance offers, at most 255: the most the selection can count to.
[[nodiscard]] std::size_t listRowCount(const ListWiring& wiring);

// ── Opening ───────────────────────────────────────────────────────────────────────────────────────

// Open the instance whose state is `loop` on its first row, the window at the top: the cursor shown with
// the blink armed, whether the mouse is over the picture noted, and `loop` entered through the navigation
// stack (pushScreen, systems/screen_stack.h), so B comes back to the screen that opened it. The screen is
// drawn from the frame this is called on.
void openListScreen(GameContext& game, GameState loop);

// ── State handler ─────────────────────────────────────────────────────────────────────────────────

// One frame of an instance: blink the cursor, then take the mouse, then the buttons, then bring the
// window to the selection.
//
// The buttons: Up and Down walk the cursor, with an end stop at each end and the menu move; A and
// Start report the row; B goes back through `back`, or pops the stack, with the screen change.
//
// The mouse: the right button or a click on the back arrow goes back as B does; a click on an end
// indicator that is drawn walks the cursor one row that way, and one on an indicator not drawn does
// nothing; moving onto a row puts the cursor there, shown at once; a click on a row reports it as A does.
//
// The window moves by as little as it can - one row when the cursor steps off an edge - so a walk
// scrolls rather than jumping a page at a time, and the rows a player was reading stay where they were.
// A list that has shortened brings the selection and the window inside it.
void listScreen(GameContext& game, const ListWiring& wiring);

// ── Installer ─────────────────────────────────────────────────────────────────────────────────────

// Install one instance into its state `loop`, and record its wiring for the screen function. Installing
// the same state again replaces what was recorded.
void installListHandlers(GameStateDispatcher& dispatcher, GameState loop, ListWiring wiring);

// The wiring recorded for the instance whose state is `loop`. The instance must have been installed; a
// release build answers an empty list for one that was not.
[[nodiscard]] const ListWiring& listWiringFor(GameState loop);

}  // namespace kirpich::systems
