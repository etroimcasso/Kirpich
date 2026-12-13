#include "render/screens/dmg_screen/dmg_screen.h"

#include <array>
#include <span>
#include <utility>

#include <kirpich/action.h>
#include <kirpich/game_state.h>

#include "data/sfx.h"       // SquareSfxId
#include "retropp/input.h"  // actionId
#include "state/display_settings_state.h"
#include "state/settings.h"
#include "systems/display_settings_screen.h"  // openDisplaySettings
#include "systems/game_state_dispatcher.h"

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

// Step the selection one value along OFF, ALL, CUSTOM - CUSTOM only while it is offered
// (dmgCustomOffered); either end is an end stop.
void stepEnabled(GameContext& game, const SettingsWiring& wiring, int delta) {
    Settings  next = wiring.current();
    const int to   = static_cast<int>(next.dmg.enabled) + delta;
    if (to < 0 || to >= static_cast<int>(kDmgEnabledCount)) {
        return;
    }
    if (static_cast<DmgEnabled>(to) == DmgEnabled::CUSTOM && !dmgCustomOffered(next)) {
        return;
    }
    next.dmg.enabled = static_cast<DmgEnabled>(to);
    changeSettings(game, wiring, next);
}

// Turn the part on the cursor's row off (delta < 0) or on (delta > 0). The custom parts take what the
// rows read, with this one changed, and the selection becomes CUSTOM - or ALL, when that leaves every
// part on. A part already reading the value is an end stop, and while the look is OFF the parts take
// no change.
void setPart(GameContext& game, const SettingsWiring& wiring, int delta) {
    Settings next = wiring.current();
    if (dmgPartsLocked(next)) {
        return;
    }
    DmgParts   parts = dmgPartsSelected(next);
    const bool on    = delta > 0;
    bool&      part  = game.dmgScreen.row == DmgScreenRow::TINT    ? parts.tint
                       : game.dmgScreen.row == DmgScreenRow::GHOST ? parts.ghost
                       : game.dmgScreen.row == DmgScreenRow::SHADOW ? parts.shadow
                       : game.dmgScreen.row == DmgScreenRow::TEXTURE  ? parts.texture
                                                                    : parts.grid;
    if (part == on) {
        return;
    }
    part             = on;
    next.dmg.custom  = parts;
    next.dmg.enabled = parts == DmgParts{} ? DmgEnabled::ALL : DmgEnabled::CUSTOM;
    changeSettings(game, wiring, next);
}

// Step the contrast one along the wheel, 0 to 10; either end is an end stop, and while the look is OFF
// the contrast takes no change. It is no part of the choice between ALL and CUSTOM, so the selection is
// left as it is.
void stepContrast(GameContext& game, const SettingsWiring& wiring, int delta) {
    Settings next = wiring.current();
    if (dmgPartsLocked(next)) {
        return;
    }
    const int to = static_cast<int>(next.dmg.contrast) + delta;
    if (to < static_cast<int>(kDmgContrastMin) || to > static_cast<int>(kDmgContrastMax)) {
        return;
    }
    next.dmg.contrast = static_cast<std::uint8_t>(to);
    changeSettings(game, wiring, next);
}

// Left and Right: the selection on its row, the part on a part row, the contrast on its row.
void sideways(GameContext& game, const SettingsWiring& wiring, int delta) {
    switch (game.dmgScreen.row) {
        case DmgScreenRow::ENABLED:
            stepEnabled(game, wiring, delta);
            return;
        case DmgScreenRow::CONTRAST:
            stepContrast(game, wiring, delta);
            return;
        case DmgScreenRow::TINT:
        case DmgScreenRow::GHOST:
        case DmgScreenRow::GRID:
        case DmgScreenRow::SHADOW:
        case DmgScreenRow::TEXTURE:
            break;
    }
    setPart(game, wiring, delta);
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
    Bind{Action::MenuLeft, [](GameContext& g, const SettingsWiring& w) { sideways(g, w, -1); }},
    Bind{Action::MenuRight, [](GameContext& g, const SettingsWiring& w) { sideways(g, w, +1); }},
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
    dispatch(game, wiring, kBinds);
}

void installDmgScreen(GameStateDispatcher& dispatcher, SettingsWiring wiring) {
    dispatcher.setHandler(GameState::DMG_SCREEN, [wiring = std::move(wiring)](GameContext& g) {
        dmgScreen(g, wiring);
    });
}

}  // namespace kirpich::systems
