#include "systems/display_settings_screen.h"

#include <array>
#include <span>

#include <kirpich/action.h>
#include <kirpich/game_state.h>

#include "data/sfx.h"                              // SquareSfxId
#include "render/screens/display_settings/row_options.h"  // displayRowOptions, withDisplayRowOption
#include "render/screens/dmg_screen/dmg_screen.h"  // openDmgScreen
#include "retropp/input.h"                         // actionId
#include "state/display_settings_state.h"
#include "state/settings.h"
#include "systems/game_state_dispatcher.h"
#include "systems/picture.h"  // pictureFor
#include "systems/selector.h"  // changeSelector, selectorPress

namespace kirpich::systems {

namespace {

bool pressed(const GameContext& game, Action action) {
    return game.joypad.pressed.test(retropp::actionId(action));
}

// One step of the cursor. Up on the first row is an end stop, which moves nothing and says nothing;
// Down past the last row opens the DMG screen. A move cues the menu move.
void moveRow(GameContext& game, int delta) {
    const int next = static_cast<int>(game.displaySettings.row) + delta;
    if (next < 0) {
        return;
    }
    if (next >= static_cast<int>(kDisplaySettingsRowCount)) {
        game.audioCues.square = SquareSfxId::CHANGE_SCREEN;
        openDmgScreen(game);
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
    game.displaySettings.row   = row;
    game.screens.cursorVisible = true;
    game.flow.timer1           = kScreenBlinkFrames;
    game.flow.gameState        = GameState::DISPLAY_SETTINGS;
}

void displaySettingsScreen(GameContext& game, const SettingsWiring& wiring) {
    blinkScreenCursor(game);
    dispatch(game, wiring, kBinds);
}

void installDisplaySettingsScreen(GameStateDispatcher& dispatcher, SettingsWiring wiring) {
    dispatcher.setHandler(GameState::DISPLAY_SETTINGS,
                          [wiring = std::move(wiring)](GameContext& g) {
                              displaySettingsScreen(g, wiring);
                          });
}

}  // namespace kirpich::systems
