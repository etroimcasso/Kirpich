#include "render/screens/dmg_screen/dmg_screen.h"

#include <array>
#include <cstdint>
#include <optional>
#include <span>
#include <utility>

#include <kirpich/action.h>
#include <kirpich/game_state.h>

#include "data/sfx.h"       // SquareSfxId
#include "retropp/input.h"  // actionId
#include "state/display_settings_state.h"
#include "state/settings.h"
#include "render/screens/dmg_screen/layout.h"       // rowAt, upArrowAt
#include "render/screens/dmg_screen/row_options.h"
#include "systems/display_settings_screen.h"  // openDisplaySettings
#include "systems/field_row.h"                // pointAtRow
#include "systems/game_state_dispatcher.h"
#include "systems/selector.h"

namespace kirpich::systems {

namespace {

bool pressed(const GameContext& game, Action action) {
    return game.joypad.pressed.test(retropp::actionId(action));
}

// Back to the Display screen, its cursor on the row that opened this one.
void leave(GameContext& game) {
    game.audioCues.square = SquareSfxId::CHANGE_SCREEN;
    openDisplaySettings(game, DisplaySettingsRow::ASPECT);
}

// Up past the first row leaves; Down at the last row is an end stop. A move cues the menu move; an
// end stop moves nothing and says nothing.
void moveRow(GameContext& game, int delta) {
    const int next = static_cast<int>(game.dmgScreen.row) + delta;
    if (next < 0) {
        leave(game);
        return;
    }
    if (next >= static_cast<int>(kDmgScreenRowCount)) {
        return;
    }
    game.dmgScreen.row    = static_cast<DmgScreenRow>(next);
    game.audioCues.square = SquareSfxId::TINK;
}

// Change the row the cursor is on (systems/selector.h): a `step` of -1 or +1 steps it, as Left and Right do, and
// 0 cycles it, as a click on its row does. A locked row takes no change and cues nothing, and an end stop does
// nothing.
void changeRow(GameContext& game, const SettingsWiring& wiring, int step) {
    const Settings      current = wiring.current();
    const DmgScreenRow  row     = game.dmgScreen.row;
    const DmgRowOptions options = dmgRowOptions(current, row);
    if (options.locked) {
        return;
    }
    int index = options.index;
    if (step == 0) {
        cycleSelector(game, index, options.count);
    } else if (!stepSelector(game, index, options.count, step)) {
        return;
    }
    changeSettings(game, wiring, withDmgRowOption(current, row, index));
}

// The mouse, ahead of the buttons: the right button leaves, as B does, a click on the up arrow leaves as Up on the
// first row does, moving onto a row puts the cursor there, and a click on a row changes it to its next option.
// Answers whether one of its buttons was the frame's.
bool pointerFrame(GameContext& game, const SettingsWiring& wiring) {
    DmgScreenState&     ui    = game.dmgScreen;
    const PointerState& mouse = game.joypad.pointer;
    if (mouse.onScreen && mouse.rightClicked) {
        leave(game);
        return true;
    }
    if (mouse.onScreen && mouse.clicked && render::dmg_screen::upArrowAt(mouse.cursor.x, mouse.cursor.y)) {
        leave(game);
        return true;
    }
    std::optional<std::uint8_t> pointed;  // nothing on this screen is entered
    if (!pointAtRow(game, ui.row, pointed, render::dmg_screen::rowAt(mouse.cursor.x, mouse.cursor.y), false)) {
        return false;
    }
    changeRow(game, wiring, 0);
    return true;
}

// One pixel along the sliding piece's track. At either end the direction turns, so the next frame
// moves back.
void advanceSlide(GameContext& game) {
    DmgScreenState& ui = game.dmgScreen;
    if (ui.slideRightward) {
        ++ui.slideOffset;
        ui.slideRightward = ui.slideOffset < kDmgSlideSpan;
    } else {
        --ui.slideOffset;
        ui.slideRightward = ui.slideOffset == 0;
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
    Bind{Action::MenuLeft, [](GameContext& g, const SettingsWiring& w) { changeRow(g, w, -1); }},
    Bind{Action::MenuRight, [](GameContext& g, const SettingsWiring& w) { changeRow(g, w, +1); }},
    Bind{Action::Back, [](GameContext& g, const SettingsWiring&) { leave(g); }},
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

void openDmgScreen(GameContext& game) {
    game.dmgScreen.reset();
    game.screens.cursorVisible = true;
    game.flow.timer1           = kScreenBlinkFrames;
    game.flow.gameState        = GameState::DMG_SCREEN;
}

void dmgScreen(GameContext& game, const SettingsWiring& wiring) {
    blinkScreenCursor(game);
    advanceSlide(game);
    if (pointerFrame(game, wiring)) {
        return;
    }
    dispatch(game, wiring, kBinds);
}

void installDmgScreen(GameStateDispatcher& dispatcher, SettingsWiring wiring) {
    dispatcher.setHandler(GameState::DMG_SCREEN, [wiring = std::move(wiring)](GameContext& g) {
        dmgScreen(g, wiring);
    });
}

}  // namespace kirpich::systems
