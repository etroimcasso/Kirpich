#pragma once

// A settings screen of a mode's own: the screen a settings row opens when a mode needs more than a
// value in a field.
//
// The settings screen's rows hold no value of their own. A mode that wants to explain itself gets a
// row that opens a screen, and this is that screen. It carries a title, one enable row in the settings
// screen's own columns - the shared selector, `off` and `on` - eleven rows of prose, and an optional drawing over them. B goes back
// to the settings screen.
//
// This file is the screen's logic: how it opens, what a press or a click does, and the wiring it is
// installed with. It writes neither the background map nor the object buffer; its picture is ModeScreen
// (render/screens/mode_screen/screen.h), drawn from the frame it opens on, which asks the installed
// wiring what to show (modeScreenWiring).
//
// It owns no state. The flag the enable row toggles belongs to the caller - it is a saved setting,
// which outlives a launch - and reaches the handler through the wiring below. Whether the mouse is over
// the picture is ScreenUiState::modeScreenMouseHere, and the blink is the one every port screen shares
// (ScreenUiState::cursorVisible).
//
// The extra game types use it: `SettingsRow::NEW_MODES` opens it, and the flag it turns on is
// `Settings::newModes`, which the config screen reads to decide whether to offer them.
//
// The screen is generic, so a second mode can have one of its own. What that takes: a row in
// SettingsRow, a label in labelFor, a reach in settingsRowReach (an arrow toward the screen), a case in
// openRowScreen that calls openModeScreen, and a call to installModeScreenHandlers with the mode's own
// content and flag.

#include <cstddef>
#include <cstdint>
#include <functional>
#include <span>
#include <string_view>

#include "render/types.h"  // Sprites
#include "systems/game_context.h"
#include "systems/settings_screen.h"  // SettingsWiring

namespace kirpich::render {
struct TileAtlas;
}

namespace kirpich::systems {

class GameStateDispatcher;

// What the screen says. The title is centered at the top; the body runs down the rows below the enable
// row, one line per row, each centered.
//
// The caller wraps its own text: a line wider than the twenty-cell screen is cut at twenty, and there
// is no word wrapping here. An empty line is a blank row, which is how paragraphs are separated. Lines
// past the bottom of the screen are not drawn.
//
// The font has letters, digits, a period and a hyphen. It has no comma and no apostrophe, so prose
// written for this screen has to do without them.
struct ModeScreenContent {
    std::string_view                  title;
    std::span<const std::string_view> body;
};

// Everything the screen needs from outside the game state.
//
// `enabled` is the flag the enable row turns on and off — the caller owns it, because it is saved.
// `changed` fires on every change, which is where a caller applies and writes it out. `preview` is
// drawn over the body's rows, handed the tile art and the ramp the screen draws in; it is optional, and
// a mode with nothing to show leaves it unset.
struct ModeScreenWiring {
    ModeScreenContent                                                     content{};
    bool*                                                                 enabled = nullptr;
    std::function<void()>                                                 changed;
    std::function<render::Sprites(const render::TileAtlas&, std::uint8_t)> preview;
};

// Where the screen's parts sit, on the cell grid the settings screens share. The heading is on the row
// every screen in this family uses, so the screens a settings row opens read as siblings. The body starts
// below the enable row and runs to the bottom of the screen, so a mode has eleven rows to explain itself
// in. There are no page arrows: this screen has no sibling to move to.
inline constexpr std::size_t kModeScreenTitleRow     = kScreenTitleRow;
inline constexpr std::size_t kModeScreenBodyFirstRow = 7;
inline constexpr std::size_t kModeScreenBodyLastRow  = 17;
inline constexpr std::size_t kModeScreenBodyRows =
    kModeScreenBodyLastRow - kModeScreenBodyFirstRow + 1;

// ── Opening ───────────────────────────────────────────────────────────────────────────────────────

// Open the screen: the cursor shown with the blink armed, whether the mouse is over the picture noted,
// and MODE_SCREEN entered. The screen is drawn from the frame this is called on. It saves nothing: the
// settings screen that opens it holds what the caller needs back.
void openModeScreen(GameContext& game);

// ── State handler ─────────────────────────────────────────────────────────────────────────────────

// MODE_SCREEN — one frame: blink the cursor, then take the mouse, then the buttons.
//
// The buttons: Right and Left are presses of the enable row's selector (changeSelector, systems/selector.h), so
// Right turns the mode on and Left off, a press toward the value already held doing nothing; B returns to
// the settings screen. A change cues the menu move and fires `changed`, the way
// every settings row does.
//
// The mouse: the right button or a click on the back arrow returns as B does; moving onto the enable
// row shows the cursor at once, and a click on it is the selector's click (selectorClick): on an arrow's
// column a step that way, and on its words the mode's other value; a change fires `changed`.
void modeScreen(GameContext& game, const ModeScreenWiring& wiring, const SettingsWiring& settings);

// ── Installer ─────────────────────────────────────────────────────────────────────────────────────

// Install the handler into MODE_SCREEN and record the wiring for the screen function. Installing again
// replaces what was recorded.
void installModeScreenHandlers(GameStateDispatcher& dispatcher, ModeScreenWiring wiring,
                               SettingsWiring settings);

// The wiring recorded by the last install: empty content and no flag before any.
[[nodiscard]] const ModeScreenWiring& modeScreenWiring();

}  // namespace kirpich::systems
