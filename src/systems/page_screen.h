#pragma once

// A paged readout: a heading that names the page, a body the instance fills, and up and down to turn
// between pages. B goes back to whatever opened the screen.
//
// It is a general screen machine, beside the carousel (systems/carousel_screen.h) and the list
// (systems/list_screen.h), and it exists because neither of those turns pages of computed figures. The
// carousel turns whole screens of static prose; the list walks a cursor within one screen rather than
// moving between screens. This is the carousel's motion over pages the instance works out as they are
// drawn. The statistics pages are its instance (render/screens/stats_pages/stats_pages.h).
//
// This file is the machine's logic: how it opens, what a press or a click does, and the wiring an
// instance is installed with. It writes neither the background map nor the object buffer. Its picture is
// in two parts: the frame every instance shares - the heading, the page arrows and the back arrow
// (PageFrame, render/screens/page/page_frame.h) - and the instance's own screen function, which draws the
// frame and the page under it.
//
// The machine draws no cursor of its own, because a readout has no selectable row - a page that does
// carry one (a picker) draws it as part of its own body. The blink still runs, so the shared frame timer
// keeps its cadence for whatever the player returns to.
//
// A page that owns rows of its own takes the vertical walk first, through `walk`: it moves its cursor
// and says it consumed the step, and only a step it did not consume turns the page. That is what makes a
// picker and the page turn one continuous motion rather than two modes to switch between. Up is never a
// way out: at the top of the first page it is an end stop, and B is what leaves.
//
// Which page is up and whether the mouse is over the picture live on ScreenUiState: only one of these
// screens is ever on display.

#include <cstddef>
#include <functional>
#include <string_view>

#include <kirpich/game_state.h>

#include "systems/game_context.h"
#include "systems/settings_screen.h"  // the shared heading and page-arrow geometry

namespace kirpich::systems {

class GameStateDispatcher;

// Everything one instance needs from outside the game state.
//
// `count` and `title` are asked each frame and are handed the context, so an instance can name itself
// from what the player chose on the screen before it and can offer a different number of pages per
// branch.
//
// `back` is what B does; a wiring that leaves it unset pops the navigation stack, which is what every
// screen in the statistics tree wants. `walk` is offered each vertical step before the page turns and
// returns true when it took it. `adjust` is left and right, which the machine has no meaning for at all
// - a page with nothing to change leaves it unset. `point` is the page's own mouse, offered after the
// page arrows: it returns true when it took the frame's click.
struct PageWiring {
    std::function<std::size_t(const GameContext&)>                        count;
    std::function<std::string_view(const GameContext&, std::size_t page)> title;
    std::function<void(GameContext&)>                                     back;
    std::function<bool(GameContext&, std::size_t page, int delta)>        walk;
    std::function<void(GameContext&, std::size_t page, int delta)>        adjust;
    std::function<bool(GameContext&)>                                     point;
};

// How many pages the instance offers, at most 255: the most the page number can count to.
[[nodiscard]] std::size_t pageCountOf(const GameContext& game, const PageWiring& wiring);

// ── Opening ───────────────────────────────────────────────────────────────────────────────────────

// Open the instance whose state is `loop` on its first page: the blink armed, whether the mouse is over
// the picture noted, and `loop` entered through the navigation stack (pushScreen,
// systems/screen_stack.h), so B comes back to the screen that opened it. The screen is drawn from the
// frame this is called on.
void openPageScreen(GameContext& game, GameState loop);

// ── State handler ─────────────────────────────────────────────────────────────────────────────────

// One frame of an instance: bring the page inside the instance's count, blink the cursor, then take the
// mouse, then the buttons.
//
// The buttons: Up and Down are offered to `walk` first, then turn the page, with an end stop at each end
// and the menu move; Left and Right go to `adjust`; B goes back through `back`, or pops the stack, with
// the screen change.
//
// The mouse: the right button or a click on the back arrow goes back as B does; a click on a page arrow
// that is drawn turns the page that way, as the machine's own turn - `walk` is not consulted, so a page's
// rows are left where they are - and one on an arrow not drawn does nothing; then `point` is offered the
// frame.
void pageScreen(GameContext& game, const PageWiring& wiring);

// ── Installer ─────────────────────────────────────────────────────────────────────────────────────

// Install one instance into its state `loop`, and record its wiring. Installing the same state again
// replaces what was recorded.
void installPageHandlers(GameStateDispatcher& dispatcher, GameState loop, PageWiring wiring);

// The wiring recorded for the instance whose state is `loop`. The instance must have been installed; a
// release build answers an instance with no pages for one that was not.
[[nodiscard]] const PageWiring& pageWiringFor(GameState loop);

}  // namespace kirpich::systems
