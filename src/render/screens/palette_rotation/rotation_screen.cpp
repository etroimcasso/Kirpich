#include "render/screens/palette_rotation/rotation_screen.h"

#include <array>
#include <cstdint>
#include <optional>
#include <span>
#include <utility>

#include <kirpich/action.h>
#include <kirpich/game_state.h>

#include "data/sfx.h"       // SquareSfxId
#include "retropp/input.h"  // actionId
#include "render/screens/palette_rotation/layout.h"      // kSelectorLayout, rowAt
#include "render/screens/rotation_editor/rotation_editor.h"  // openRotationEditor
#include "systems/back_button.h"              // mouseGoesBack, mouseHereNow, mouseHereOnOpening
#include "systems/field_row.h"                // pointAtRow
#include "systems/game_state_dispatcher.h"
#include "systems/page_arrows.h"              // pageDownArrowAt
#include "systems/palette_settings_screen.h"  // openPaletteSettings
#include "systems/rotation_walk.h"            // RotationChoice, rotationWalkPlace, rotationChoiceAtPlace
#include "systems/selector.h"                 // changeSelector, selectorClick, selectorPress

namespace kirpich::systems {

namespace {

bool pressed(const GameContext& game, Action action) {
    return game.joypad.pressed.test(retropp::actionId(action));
}

bool held(const GameContext& game, Action action) {
    return game.joypad.held.test(retropp::actionId(action));
}

void cue(GameContext& game, SquareSfxId sound) {
    game.audioCues.square = sound;
}

// ── The menu ──────────────────────────────────────────────────────────────────────────────────────

void leave(GameContext& game) {
    cue(game, SquareSfxId::CHANGE_SCREEN);
    openPaletteSettings(game);
}

// Up on the first row is an end stop; Down past the last row leaves.
void moveRow(GameContext& game, int delta) {
    const int next = static_cast<int>(game.rotationScreen.row) + delta;
    if (next < 0) {
        return;
    }
    if (next >= static_cast<int>(kRotationScreenRowCount)) {
        leave(game);
        return;
    }
    game.rotationScreen.row = static_cast<RotationScreenRow>(next);
    cue(game, SquareSfxId::TINK);
}

// Change the rotation selector (systems/selector.h) by what happened to it: the selector's index is where the
// settings stand on the rotation walk (rotationWalkPlace, src/systems/rotation_walk.h), and the stop it lands on is
// applied.
void changeRotation(GameContext& game, const SettingsWiring& wiring, const RotationWiring& custom,
                    SelectorInput input) {
    RotationScreenState& ui    = game.rotationScreen;
    const WalkPlace      place = rotationWalkPlace(wiring.current(), custom.rotations, ui.place);
    int                  index = place.index;
    if (!changeSelector(game, index, place.count, input)) {
        return;  // an end stop moves nothing and says nothing
    }
    const std::optional<RotationChoice> target = rotationChoiceAtPlace(wiring.current(), custom.rotations, index);
    if (!target) {
        return;
    }
    // The selector keeps the stop it landed on, a slot by its number, whatever else holds the same rotation.
    ui.place = rotationPlaceOf(*target, custom.rotations);

    Settings next = wiring.current();
    if (target->mode == PaletteRotation::CUSTOM) {
        // Only reachable with rotations behind the wiring: a slot is the walk's own answer.
        CustomRotations& rotations = *custom.rotations;
        rotations.working          = rotations.slots[target->slot - 1].progression;
        if (custom.save) {
            custom.save(rotations);
        }
    }
    next.paletteRotation = target->mode;

    // A move between two slots changes no setting; the selector has cued it.
    changeSettings(game, wiring, next);
}

// Left and Right: the rotation on the selector, nothing on the editor item.
void sideways(GameContext& game, const SettingsWiring& wiring, const RotationWiring& custom,
              int delta) {
    if (game.rotationScreen.row == RotationScreenRow::SELECTOR) {
        changeRotation(game, wiring, custom, selectorPress(delta));
    }
}

// A or Start: the editor item opens the rotation editor, with rotations behind the wiring to edit.
// The selector has nothing to choose.
void choose(GameContext& game, const RotationWiring& custom) {
    if (game.rotationScreen.row != RotationScreenRow::EDITOR || custom.rotations == nullptr) {
        return;
    }
    cue(game, SquareSfxId::CHANGE_SCREEN);
    openRotationEditor(game, custom.rotations);
}

// The mouse, ahead of the buttons: the back arrow and the right button leave, as B does; a click on the down arrow
// leaves as Down on the last row does; moving onto a row puts the cursor there; a click on the editor item opens
// the rotation editor, as A does, and a click on the selector is its selector's click - an arrow steps that way,
// the words cycle to the next stop of the walk. Answers whether one of its buttons was the frame's.
bool pointerFrame(GameContext& game, const SettingsWiring& wiring, const RotationWiring& custom) {
    namespace layout          = render::palette_rotation;
    const PointerState& mouse = game.joypad.pointer;
    if (mouseGoesBack(mouse)) {
        leave(game);
        return true;
    }
    if (mouse.onScreen && mouse.clicked && pageDownArrowAt(mouse.cursor.x, mouse.cursor.y)) {
        leave(game);
        return true;
    }
    std::optional<std::uint8_t> pointed;  // nothing on this screen is entered
    if (!pointAtRow(game, game.rotationScreen.row, pointed, layout::rowAt(mouse.cursor.x, mouse.cursor.y), false)) {
        return false;
    }
    if (game.rotationScreen.row == RotationScreenRow::EDITOR) {
        choose(game, custom);
    } else {
        changeRotation(game, wiring, custom, selectorClick(layout::kSelectorLayout, mouse.cursor.x));
    }
    return true;
}

// ── The held preview ──────────────────────────────────────────────────────────────────────────────

// The held preview's `level` item is the shared selector over the ten levels.
void stepLevel(GameContext& game, int delta) {
    int index = game.rotationScreen.previewLevel;
    if (changeSelector(game, index, static_cast<int>(kRotationLevelCount), selectorPress(delta))) {
        game.rotationScreen.previewLevel = static_cast<std::uint8_t>(index);
    }
}

// ── The tables ────────────────────────────────────────────────────────────────────────────────────

using Effect = void (*)(GameContext&, const SettingsWiring&, const RotationWiring&);

struct Bind {
    Action action;
    Effect effect;
};

constexpr std::array kWalkBinds{
    Bind{Action::MenuUp,
         [](GameContext& g, const SettingsWiring&, const RotationWiring&) { moveRow(g, -1); }},
    Bind{Action::MenuDown,
         [](GameContext& g, const SettingsWiring&, const RotationWiring&) { moveRow(g, +1); }},
    Bind{Action::MenuLeft,
         [](GameContext& g, const SettingsWiring& s, const RotationWiring& r) {
             sideways(g, s, r, -1);
         }},
    Bind{Action::MenuRight,
         [](GameContext& g, const SettingsWiring& s, const RotationWiring& r) {
             sideways(g, s, r, +1);
         }},
    Bind{Action::Confirm,
         [](GameContext& g, const SettingsWiring&, const RotationWiring& r) { choose(g, r); }},
    Bind{Action::Start,
         [](GameContext& g, const SettingsWiring&, const RotationWiring& r) { choose(g, r); }},
    Bind{Action::Back,
         [](GameContext& g, const SettingsWiring&, const RotationWiring&) { leave(g); }},
};

// Up and Right are the next level, Down and Left the previous one, so the four arrows the level item
// shows are the four presses that move it.
constexpr std::array kPreviewBinds{
    Bind{Action::MenuUp,
         [](GameContext& g, const SettingsWiring&, const RotationWiring&) { stepLevel(g, +1); }},
    Bind{Action::MenuRight,
         [](GameContext& g, const SettingsWiring&, const RotationWiring&) { stepLevel(g, +1); }},
    Bind{Action::MenuDown,
         [](GameContext& g, const SettingsWiring&, const RotationWiring&) { stepLevel(g, -1); }},
    Bind{Action::MenuLeft,
         [](GameContext& g, const SettingsWiring&, const RotationWiring&) { stepLevel(g, -1); }},
};

void dispatch(GameContext& game, const SettingsWiring& settings, const RotationWiring& rotations,
              std::span<const Bind> binds) {
    for (const Bind& bind : binds) {
        if (pressed(game, bind.action)) {
            bind.effect(game, settings, rotations);
            return;
        }
    }
}

}  // namespace

void openRotationScreen(GameContext& game, RotationScreenRow row) {
    game.rotationScreen.reset();
    game.rotationScreen.row       = row;
    game.rotationScreen.mouseHere = mouseHereOnOpening(game.joypad.pointer);
    game.screens.cursorVisible    = true;
    game.flow.timer1           = kScreenBlinkFrames;
    game.flow.gameState        = GameState::PALETTE_ROTATION;
}

void rotationScreen(GameContext& game, const SettingsWiring& settings,
                    const RotationWiring& rotations) {
    blinkScreenCursor(game);
    game.rotationScreen.previewing = held(game, Action::Select);
    game.rotationScreen.mouseHere  = mouseHereNow(game.rotationScreen.mouseHere, game.joypad.pointer);
    if (game.rotationScreen.previewing) {
        dispatch(game, settings, rotations, kPreviewBinds);
        return;
    }
    if (pointerFrame(game, settings, rotations)) {
        return;
    }
    dispatch(game, settings, rotations, kWalkBinds);
}

void installRotationScreen(GameStateDispatcher& dispatcher, SettingsWiring settings,
                           RotationWiring rotations) {
    dispatcher.setHandler(GameState::PALETTE_ROTATION,
                          [settings = std::move(settings), rotations = std::move(rotations)](
                              GameContext& g) { rotationScreen(g, settings, rotations); });
}

}  // namespace kirpich::systems
