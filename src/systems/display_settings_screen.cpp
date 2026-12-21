#include "systems/display_settings_screen.h"

#include <array>
#include <cstdint>
#include <optional>
#include <span>

#include <kirpich/action.h>
#include <kirpich/game_state.h>

#include "data/sfx.h"                              // SquareSfxId
#include "render/screens/display_settings/layout.h"       // rowAt, selectorLayout
#include "render/screens/display_settings/row_options.h"  // displayRowOptions, withDisplayRowOption
#include "render/screens/dmg_screen/dmg_screen.h"  // openDmgScreen
#include "retropp/input.h"                         // actionId
#include "state/display_settings_state.h"
#include "state/settings.h"
#include "systems/back_button.h"  // mouseGoesBack, mouseHereNow, mouseHereOnOpening
#include "systems/field_row.h"    // pointAtRow
#include "systems/game_state_dispatcher.h"
#include "systems/page_arrows.h"  // pageDownArrowAt
#include "systems/picture.h"      // pictureFor
#include "systems/selector.h"  // changeSelector, selectorClick, selectorPress

namespace kirpich::systems {

namespace {

bool pressed(const GameContext& game, Action action) {
    return game.joypad.pressed.test(retropp::actionId(action));
}

// The DMG screen, below this one.
void openBelow(GameContext& game) {
    game.audioCues.square = SquareSfxId::CHANGE_SCREEN;
    openDmgScreen(game);
}

// One step of the cursor. Up on the first row is an end stop, which moves nothing and says nothing;
// Down past the last row opens the DMG screen. A move cues the menu move.
void moveRow(GameContext& game, int delta) {
    const int next = static_cast<int>(game.displaySettings.row) + delta;
    if (next < 0) {
        return;
    }
    if (next >= static_cast<int>(kDisplaySettingsRowCount)) {
        openBelow(game);
        return;
    }
    game.displaySettings.row = static_cast<DisplaySettingsRow>(next);
    game.audioCues.square    = SquareSfxId::TINK;
}

// Change the row the cursor is on, its selector, by what happened to it (systems/selector.h): Right turns
// fullscreen on, steps the size up, sets the scaling to integer and the aspect to wide, and Left does the
// opposite. A locked row (displayRowOptions) takes no change and cues nothing.
void changeRow(GameContext& game, const SettingsWiring& wiring, SelectorInput input) {
    const Settings           current = wiring.current();
    const DisplaySettingsRow row     = game.displaySettings.row;
    const DisplayRowOptions  options =
        displayRowOptions(current, row, pictureFor(game) == Picture::TWO_PLAYER);
    if (options.locked) {
        return;
    }
    int index = options.index;
    if (changeSelector(game, index, options.count, input)) {
        changeSettings(game, wiring, withDisplayRowOption(current, row, index));
    }
}

// The mouse, ahead of the buttons: the back arrow and the right button go back to the settings screen, as B does;
// a click on the down arrow opens the DMG screen, as Down on the last row does; moving onto a row puts the cursor there; and a click on a row is its
// selector's click - an arrow steps that way, the words cycle to the next option. Answers whether one of its
// buttons was the frame's.
bool pointerFrame(GameContext& game, const SettingsWiring& wiring) {
    namespace layout          = render::display_settings;
    const PointerState& mouse = game.joypad.pointer;
    if (mouseGoesBack(mouse)) {
        returnToSettings(game, wiring);
        return true;
    }
    if (mouse.onScreen && mouse.clicked && pageDownArrowAt(mouse.cursor.x, mouse.cursor.y)) {
        openBelow(game);
        return true;
    }
    std::optional<std::uint8_t> pointed;  // nothing on this screen is entered
    if (!pointAtRow(game, game.displaySettings.row, pointed, layout::rowAt(mouse.cursor.x, mouse.cursor.y), false)) {
        return false;
    }
    changeRow(game, wiring, selectorClick(layout::selectorLayout(game.displaySettings.row), mouse.cursor.x));
    return true;
}

using Effect = void (*)(GameContext&, const SettingsWiring&);

struct Bind {
    Action action;
    Effect effect;
};

constexpr std::array kBinds{
    Bind{Action::MenuUp, [](GameContext& g, const SettingsWiring&) { moveRow(g, -1); }},
    Bind{Action::MenuDown, [](GameContext& g, const SettingsWiring&) { moveRow(g, +1); }},
    Bind{Action::MenuLeft, [](GameContext& g, const SettingsWiring& w) { changeRow(g, w, selectorPress(-1)); }},
    Bind{Action::MenuRight, [](GameContext& g, const SettingsWiring& w) { changeRow(g, w, selectorPress(+1)); }},
    Bind{Action::Back, [](GameContext& g, const SettingsWiring& w) { returnToSettings(g, w); }},
};

void dispatch(GameContext& game, const SettingsWiring& wiring, std::span<const Bind> binds) {
    for (const Bind& bind : binds) {
        if (pressed(game, bind.action)) {
            bind.effect(game, wiring);
            return;
        }
    }
}

}  // namespace

void openDisplaySettings(GameContext& game, DisplaySettingsRow row) {
    game.displaySettings.reset();
    game.displaySettings.row       = row;
    game.displaySettings.mouseHere = mouseHereOnOpening(game.joypad.pointer);
    game.screens.cursorVisible     = true;
    game.flow.timer1           = kScreenBlinkFrames;
    game.flow.gameState        = GameState::DISPLAY_SETTINGS;
}

void displaySettingsScreen(GameContext& game, const SettingsWiring& wiring) {
    blinkScreenCursor(game);
    game.displaySettings.mouseHere = mouseHereNow(game.displaySettings.mouseHere, game.joypad.pointer);
    if (pointerFrame(game, wiring)) {
        return;
    }
    dispatch(game, wiring, kBinds);
}

void installDisplaySettingsScreen(GameStateDispatcher& dispatcher, SettingsWiring wiring) {
    dispatcher.setHandler(GameState::DISPLAY_SETTINGS,
                          [wiring = std::move(wiring)](GameContext& g) {
                              displaySettingsScreen(g, wiring);
                          });
}

}  // namespace kirpich::systems
