#include "render/screens/first_launch/first_launch.h"

#include <array>
#include <optional>
#include <utility>

#include <kirpich/action.h>
#include <kirpich/game_state.h>

#include "data/sfx.h"                            // SquareSfxId
#include "render/screens/first_launch/layout.h"  // choiceAt
#include "retropp/input.h"                       // actionId
#include "state/settings_preset.h"
#include "systems/game_state_dispatcher.h"

namespace kirpich::systems {

namespace {

bool pressed(const GameContext& game, Action action) {
    return game.joypad.pressed.test(retropp::actionId(action));
}

void cue(GameContext& game, SquareSfxId sound) { game.audioCues.square = sound; }

// The cursor shown and the blink armed, so it is on the moment it moves.
void showCursor(GameContext& game) {
    game.screens.cursorVisible = true;
    game.flow.timer1           = kScreenBlinkFrames;
}

// Up and Down, stopping at either end. A move cues the menu move; an end stop says nothing.
void walkChoices(GameContext& game, int delta) {
    SettingsPreset& choice = game.firstLaunch.choice;
    const int       next   = static_cast<int>(choice) + delta;
    if (next < 0 || next >= kSettingsPresetCount) {
        return;
    }
    choice = static_cast<SettingsPreset>(next);
    cue(game, SquareSfxId::TINK);
    showCursor(game);
}

// A or Start: the choice's preset into the settings, into effect and onto disk, then the copyright screen.
void choose(GameContext& game, const SettingsWiring& wiring) {
    if (wiring.settings != nullptr) {
        applySettingsPreset(*wiring.settings, game.firstLaunch.choice);
        if (wiring.apply) wiring.apply(*wiring.settings);
        if (wiring.save) wiring.save(*wiring.settings);
    }
    cue(game, SquareSfxId::CHANGE_SCREEN);
    game.flow.gameState = GameState::INIT_COPYRIGHT;
}

// The mouse. Moving it onto a choice puts the cursor there, shown at once. Returns whether its left button on
// a choice was the frame's.
bool pointerFrame(GameContext& game, const SettingsWiring& wiring) {
    const PointerState& mouse = game.joypad.pointer;
    if (!mouse.onScreen) {
        return false;
    }
    const std::optional<SettingsPreset> choice =
        render::first_launch::choiceAt(mouse.cursor.x, mouse.cursor.y);
    if (!choice) {
        return false;
    }
    if (mouse.moved || mouse.clicked) {
        game.firstLaunch.choice = *choice;
        showCursor(game);
    }
    if (mouse.clicked) {
        choose(game, wiring);
        return true;
    }
    return false;
}

struct Bind {
    Action action;
    void (*effect)(GameContext&, const SettingsWiring&);
};

constexpr std::array kBinds{
    Bind{Action::MenuUp, [](GameContext& g, const SettingsWiring&) { walkChoices(g, -1); }},
    Bind{Action::MenuDown, [](GameContext& g, const SettingsWiring&) { walkChoices(g, +1); }},
    Bind{Action::Confirm, choose},
    Bind{Action::Start, choose},
};

}  // namespace

bool isFirstLaunch(const retropp::SaveStore& store) {
    return !store.exists("settings") && !store.exists("stats");
}

void openFirstLaunch(GameContext& game) {
    game.firstLaunch.reset();
    showCursor(game);
    game.flow.gameState = GameState::FIRST_LAUNCH;
}

void firstLaunchScreen(GameContext& game, const SettingsWiring& wiring) {
    blinkScreenCursor(game);
    if (pointerFrame(game, wiring)) {
        return;
    }
    // The first press the table answers is the frame's.
    for (const Bind& bind : kBinds) {
        if (pressed(game, bind.action)) {
            bind.effect(game, wiring);
            return;
        }
    }
}

void installFirstLaunch(GameStateDispatcher& dispatcher, SettingsWiring wiring) {
    dispatcher.setHandler(GameState::FIRST_LAUNCH, [wiring = std::move(wiring)](GameContext& g) {
        firstLaunchScreen(g, wiring);
    });
}

}  // namespace kirpich::systems
