#pragma once

// A carousel of option screens: one option at a time, each with a screen of its own - a title, an
// enable row - the shared selector, `off` and `on`, on the settings screen's columns - and the room to say what the option means
// before a player decides. Up and down move between options; left and right turn the shown one on
// and off; B goes back to the settings screen.
//
// The machine is general and owns nothing per-instance: the options, the flag each enable row
// toggles, and the state an instance runs in all arrive through the installer, so a second carousel
// is a second install rather than a second screen. The ghost, fixes, name-digits and stats screens are
// its instances, each opened from the settings row of the same name.
//
// This file is the machine's logic: how it opens, what a press or a click does, and the wiring an
// instance is installed with. It writes neither the background map nor the object buffer; its picture
// is CarouselScreen (render/screens/carousel/screen.h), drawn from the frame it opens on, which asks the
// instance's wiring what to show (carouselWiringFor).
//
// The up arrow sits ABOVE the title: the title belongs to the option, so the arrow saying "there is
// another option" has to sit outside what the option owns, or it would read as the description
// scrolling. The down arrow sits below the description for the same reason. An arrow is drawn only
// where there is an option in that direction, the law every option row on the settings screen
// follows; with one option neither is drawn.
//
// It owns no state of its own. Which option is shown and whether the mouse is over the picture live on
// ScreenUiState - one field each serves every instance, because only one carousel is ever on screen -
// and the flags belong to the caller (they are saved settings, which outlive a launch). The blink is
// the one every port screen shares.

#include <cstddef>
#include <cstdint>
#include <functional>
#include <span>
#include <string_view>

#include <kirpich/game_state.h>

#include "systems/game_context.h"
#include "systems/settings_screen.h"  // SettingsWiring, the shared cell grid

namespace kirpich::systems {

class GameStateDispatcher;

// One option: what its screen calls it, the prose under the enable row, and the flag the row
// toggles. The flag is a pointer because the caller owns it - it is a saved setting.
//
// The caller wraps its own text: a line wider than the twenty-cell screen is cut at twenty, and
// there is no word wrapping here. An empty line is a blank row, which is how paragraphs are
// separated. Lines past the body's last row are not drawn. The font has letters, digits, a period and
// a hyphen; it has no comma and no apostrophe, so prose written for this screen has to do without
// them.
struct CarouselOption {
    std::string_view                  title;
    std::span<const std::string_view> body;
    bool*                             enabled = nullptr;
};

// Everything one instance needs from outside the game state: its options, in the order up and down
// walk them, and a seam that fires on every change - which is where the caller applies and writes
// the settings out, the way every settings row does.
struct CarouselWiring {
    std::span<const CarouselOption> options{};
    std::function<void()>           changed;
};

// Where the screen's parts sit, on the cell grid the settings screens share. The heading, enable row
// and body share the mode screen's rows, so the screens a settings row can open read as siblings; the
// enable row is the settings screen's own first row (render/components/enable_row.h), as the mode
// screen's is.
//
// The two arrows are the shared page arrows (kPageUpArrowRow / kPageDownArrowRow, settings_screen.h):
// this screen changes which option is shown, which is the same thing a page arrow says everywhere
// else. The body stops a row short of the mode screen's so the down arrow has a row of its own.
inline constexpr std::size_t kCarouselTitleRow     = kScreenTitleRow;
inline constexpr std::size_t kCarouselBodyFirstRow = 7;
inline constexpr std::size_t kCarouselBodyLastRow  = 15;
inline constexpr std::size_t kCarouselBodyRows = kCarouselBodyLastRow - kCarouselBodyFirstRow + 1;

static_assert(kCarouselBodyLastRow < kPageDownArrowRow,
              "the body must stop short of the down arrow's row, or the arrow would sit on prose");

// The option on show: ScreenUiState::carouselOption, clamped to the instance's options, or none when
// it has none. Clamped rather than trusted because the wiring and the state arrive separately: a stale
// index against a shorter option list reads the last option rather than past the span.
[[nodiscard]] const CarouselOption* shownCarouselOption(std::uint8_t index, const CarouselWiring& wiring) noexcept;

// Whether `option` is on: false for no option, and for one with no flag behind it.
[[nodiscard]] bool carouselOptionEnabled(const CarouselOption* option) noexcept;

// ── Opening ───────────────────────────────────────────────────────────────────────────────────────

// Open the instance whose state is `loop` on its first option: the cursor shown with the blink armed,
// whether the mouse is over the picture noted, and `loop` entered. The screen is drawn from the frame
// this is called on. It saves nothing: the settings screen that opens it holds what the caller needs
// back.
void openCarouselScreen(GameContext& game, GameState loop);

// ── State handler ─────────────────────────────────────────────────────────────────────────────────

// One frame of an instance: blink the cursor, then take the mouse, then the buttons.
//
// The buttons: Up and Down move to the option before or after, with an end stop at each end; Right
// and Left are presses of the enable row's selector (changeSelector, systems/selector.h), so Right turns the
// shown option on and Left off, a press toward the value already held doing nothing; B returns to the settings
// screen. A move cues the menu move; a change cues it and fires `changed`.
//
// The mouse: the right button or a click on the back arrow returns as B does; a click on a page arrow
// that is drawn moves to the option that way, and one on an arrow not drawn does nothing; moving onto
// the enable row shows the cursor at once, and a click on it is the selector's click (selectorClick): on an
// arrow's column a step that way, and on its words the option's other value; a change fires `changed`.
void carouselScreen(GameContext& game, const CarouselWiring& wiring, const SettingsWiring& settings);

// ── Installer ─────────────────────────────────────────────────────────────────────────────────────

// Install one instance into its state `loop`, and record its wiring for the screen function. Installing
// the same state again replaces what was recorded.
void installCarouselHandlers(GameStateDispatcher& dispatcher, GameState loop, CarouselWiring wiring,
                             SettingsWiring settings);

// The wiring recorded for the instance whose state is `loop`. The instance must have been installed; a
// release build answers an instance with no options for one that was not.
[[nodiscard]] const CarouselWiring& carouselWiringFor(GameState loop);

}  // namespace kirpich::systems
