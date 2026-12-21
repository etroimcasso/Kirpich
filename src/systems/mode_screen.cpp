#include "systems/mode_screen.h"

#include <array>
#include <cstdint>
#include <optional>
#include <utility>

#include <kirpich/action.h>
#include <kirpich/game_state.h>

#include "render/components/enable_row.h"  // enableRowAt, enableIndex, kEnableOptionCount, kEnableRowLayout
#include "retropp/input.h"                 // actionId
#include "systems/back_button.h"           // mouseGoesBack, mouseHereNow, mouseHereOnOpening
#include "systems/field_row.h"             // pointAtRow
#include "systems/game_state_dispatcher.h"
#include "systems/selector.h"              // changeSelector, selectorPress, selectorClick

namespace kirpich::systems {

namespace {

// The installed wiring: the handler reads it here, and so does the screen function through
// modeScreenWiring.
ModeScreenWiring& installedWiring() {
    static ModeScreenWiring installed;
    return installed;
}

bool pressed(const GameContext& game, Action action) {
    return game.joypad.pressed.test(retropp::actionId(action));
}

// Change the mode's enable row, the selector of `off` and `on`, by what happened to it (systems/selector.h);
// a change writes the flag back and fires `changed`.
void changeEnabled(GameContext& game, const ModeScreenWiring& wiring, SelectorInput input) {
    if (wiring.enabled == nullptr) {
        return;
    }
    int index = render::enableIndex(*wiring.enabled);
    if (!changeSelector(game, index, render::kEnableOptionCount, input)) {
        return;
    }
    *wiring.enabled = index == render::enableIndex(true);
    if (wiring.changed) {
        wiring.changed();
    }
}

// The mouse, ahead of the buttons. Answers whether one of its buttons was the frame's.
bool pointerFrame(GameContext& game, const ModeScreenWiring& wiring, const SettingsWiring& settings) {
    const PointerState& mouse = game.joypad.pointer;
    if (mouseGoesBack(mouse)) {
        returnToSettings(game, settings);
        return true;
    }
    // The enable row is the screen's one row, so the cursor is always on it; the mouse moving onto it
    // shows the cursor at once, and a click on it is the selector's click.
    std::uint8_t                row = 0;
    std::optional<std::uint8_t> pointed;  // nothing on this screen is entered
    const std::optional<std::uint8_t> over =
        render::enableRowAt(mouse.cursor.x, mouse.cursor.y) ? std::optional<std::uint8_t>{0} : std::nullopt;
    if (!pointAtRow(game, row, pointed, over, false)) {
        return false;
    }
    changeEnabled(game, wiring, selectorClick(render::kEnableRowLayout, mouse.cursor.x));
    return true;
}

using Effect = void (*)(GameContext&, const ModeScreenWiring&, const SettingsWiring&);

struct Bind {
    Action action;
    Effect effect;
};

// The first of these pressed this frame is the frame's.
constexpr std::array kBinds{
    Bind{Action::Back, [](GameContext& g, const ModeScreenWiring&, const SettingsWiring& s) { returnToSettings(g, s); }},
    Bind{Action::MenuRight, [](GameContext& g, const ModeScreenWiring& w, const SettingsWiring&) { changeEnabled(g, w, selectorPress(+1)); }},
    Bind{Action::MenuLeft, [](GameContext& g, const ModeScreenWiring& w, const SettingsWiring&) { changeEnabled(g, w, selectorPress(-1)); }},
};

}  // namespace

void openModeScreen(GameContext& game) {
    game.screens.cursorVisible       = true;
    game.screens.modeScreenMouseHere = mouseHereOnOpening(game.joypad.pointer);
    game.flow.timer1                 = kScreenBlinkFrames;
    game.flow.gameState              = GameState::MODE_SCREEN;
}

void modeScreen(GameContext& game, const ModeScreenWiring& wiring, const SettingsWiring& settings) {
    blinkScreenCursor(game);
    game.screens.modeScreenMouseHere = mouseHereNow(game.screens.modeScreenMouseHere, game.joypad.pointer);
    if (pointerFrame(game, wiring, settings)) {
        return;
    }
    for (const Bind& bind : kBinds) {
        if (pressed(game, bind.action)) {
            bind.effect(game, wiring, settings);
            return;
        }
    }
}

void installModeScreenHandlers(GameStateDispatcher& dispatcher, ModeScreenWiring wiring,
                               SettingsWiring settings) {
    installedWiring() = std::move(wiring);
    dispatcher.setHandler(GameState::MODE_SCREEN, [settings = std::move(settings)](GameContext& g) {
        modeScreen(g, modeScreenWiring(), settings);
    });
}

const ModeScreenWiring& modeScreenWiring() {
    return installedWiring();
}

}  // namespace kirpich::systems
