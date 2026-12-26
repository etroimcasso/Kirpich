#include "render/screens/rotation_editor/rotation_editor.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <initializer_list>
#include <span>
#include <string_view>
#include <utility>

#include <kirpich/action.h>
#include <kirpich/game_state.h>

#include "data/sfx.h"                  // SquareSfxId
#include "render/rotation_presets.h"   // presetRotation, presetRotationName
#include "render/screens/rotation_editor/layout.h"  // the grid's shape and the mouse's places
#include "retropp/input.h"             // actionId
#include "systems/back_button.h"       // mouseGoesBack, mouseHereNow, mouseHereOnOpening
#include "systems/field_row.h"         // showRowCursor
#include "systems/game_state_dispatcher.h"
#include "systems/input.h"             // keyRepeatFire
#include "systems/name_entry.h"
#include "systems/selector.h"          // changeSelector, selectorClick, selectorPress
#include "systems/text_field.h"
#include "systems/yes_no_question.h"

namespace kirpich::systems {

namespace {

namespace layout = render::rotation_editor;

// The shipped rotations the preset selector offers, in PaletteRotation's order: every mode after OFF
// and before CUSTOM.
static_assert(PaletteRotation::OFF < PaletteRotation::HOTTER &&
                  PaletteRotation::RAINBOW < PaletteRotation::CUSTOM,
              "the shipped rotations stand between OFF and CUSTOM");
constexpr auto kFirstShipped =
    static_cast<PaletteRotation>(static_cast<std::uint8_t>(PaletteRotation::OFF) + 1);
constexpr auto kLastShipped =
    static_cast<PaletteRotation>(static_cast<std::uint8_t>(PaletteRotation::CUSTOM) - 1);

// The palettes an entered number reads with no custom palettes behind the screen. With none, the walk
// is the ramps alone, and no ramp's colors are read from here.
const CustomPalettes kNoPalettes{};

bool pressed(const GameContext& game, Action action) {
    return game.joypad.pressed.test(retropp::actionId(action));
}

bool held(const GameContext& game, Action action) {
    return game.joypad.held.test(retropp::actionId(action));
}

void cue(GameContext& game, SquareSfxId sound) {
    game.audioCues.square = sound;
}

[[nodiscard]] bool isSlot(RotationChoice preset) noexcept {
    return preset.mode == PaletteRotation::CUSTOM && preset.slot >= 1 &&
           preset.slot <= kCustomRotationSlotCount;
}

CustomRotationSlot& presetSlot(CustomRotations& rotations, RotationChoice preset) {
    return rotations.slots[preset.slot - 1];
}

void writeDocument(const RotationWiring& wiring) {
    if (wiring.save) {
        wiring.save(*wiring.rotations);
    }
}

// How many shipped rotations the preset selector offers before the slots.
constexpr int kShippedCount =
    static_cast<int>(static_cast<std::uint8_t>(kLastShipped) - static_cast<std::uint8_t>(kFirstShipped)) + 1;

// ── Leaving ───────────────────────────────────────────────────────────────────────────────────────

void leave(GameContext& game) {
    cue(game, SquareSfxId::CHANGE_SCREEN);
    openRotationScreen(game, RotationScreenRow::EDITOR);
}

// ── The walk ──────────────────────────────────────────────────────────────────────────────────────

// Among the four upper rows the cursor steps a row, Up on the first being an end stop, and Down from
// the last enters the grid at the top of the column it was last in. In the grid Up and Down walk the
// column, Up from its top cell returning to the rows above and Down on its bottom cell an end stop.
void moveRow(GameContext& game, int delta) {
    RotationEditorState& ui = game.rotationEditor;

    if (ui.row != RotationEditorRow::LEVELS) {
        if (delta < 0) {
            if (ui.row == RotationEditorRow::PRESET) return;
            ui.row = static_cast<RotationEditorRow>(static_cast<int>(ui.row) - 1);
        } else if (ui.row == RotationEditorRow::CLEAR) {
            ui.row   = RotationEditorRow::LEVELS;
            ui.level = static_cast<std::uint8_t>(layout::gridColumn(ui.level) * layout::kGridRows);
        } else {
            ui.row = static_cast<RotationEditorRow>(static_cast<int>(ui.row) + 1);
        }
        cue(game, SquareSfxId::TINK);
        return;
    }

    const int row = layout::gridRow(ui.level);
    if (delta < 0) {
        if (row == 0) {
            ui.row = RotationEditorRow::CLEAR;
        } else {
            ui.level = static_cast<std::uint8_t>(ui.level - 1);
        }
    } else {
        if (row == layout::kGridRows - 1) return;
        ui.level = static_cast<std::uint8_t>(ui.level + 1);
    }
    cue(game, SquareSfxId::TINK);
}

// Left and Right in the grid: the same row of the other column, an end stop where there is none.
void crossColumn(GameContext& game, int delta) {
    RotationEditorState& ui   = game.rotationEditor;
    const int            next = static_cast<int>(ui.level) + delta * layout::kGridRows;
    if (next < 0 || next >= static_cast<int>(kRotationLevelCount)) {
        return;
    }
    ui.level = static_cast<std::uint8_t>(next);
    cue(game, SquareSfxId::TINK);
}

// Change the preset selector (systems/selector.h) by what happened to it, over its places
// (rotationEditorPresetPlace).
void changePreset(GameContext& game, const RotationWiring& wiring, SelectorInput input) {
    RotationEditorState& ui    = game.rotationEditor;
    const WalkPlace      place = rotationEditorPresetPlace(ui.preset, wiring.rotations);
    int                  index = place.index;
    if (changeSelector(game, index, place.count, input)) {
        ui.preset = rotationEditorPresetAtPlace(index);
    }
}

// Left and Right: the preset on its row, the other column in the grid, nothing on an action row.
void sideways(GameContext& game, const RotationWiring& wiring, int delta) {
    switch (game.rotationEditor.row) {
        case RotationEditorRow::PRESET:
            changePreset(game, wiring, selectorPress(delta));
            return;
        case RotationEditorRow::LEVELS:
            crossColumn(game, delta);
            return;
        default:
            return;
    }
}

void openQuestion(GameContext& game, RotationEditorQuestion question) {
    game.rotationEditor.question = question;
    openYesNoQuestion(game, game.rotationEditor.answerYes);
}

// The name screen, holding the slot's name - or its number where it has none - left-aligned.
void openNaming(GameContext& game, const CustomRotations& rotations) {
    RotationEditorState& ui = game.rotationEditor;
    const std::string    text = rotationPresetText(ui.preset, rotations);

    ui.naming = true;
    openNameEntry(game, ui.name, static_cast<std::uint8_t>(kRotationNameLength), text);
    cue(game, SquareSfxId::CHANGE_SCREEN);
}

// The three writes the actions make, after any question is answered yes. The save's write is the name
// screen's finish (finishName).
void loadPreset(GameContext& game, const RotationWiring& wiring) {
    CustomRotations&     rotations = *wiring.rotations;
    const RotationChoice preset    = game.rotationEditor.preset;
    if (const render::RotationPalettes* table = render::presetRotation(preset.mode)) {
        rotations.working.levels = *table;
    } else {
        rotations.working = presetSlot(rotations, preset).progression;
    }
    writeDocument(wiring);
    cue(game, SquareSfxId::TINK);
}

// Clearing the slot that holds the rotation in use - with no other slot holding it - turns the
// rotation off, so the game goes back to the palette the player chose. The working rotation is left
// as it is.
void clearPreset(GameContext& game, const SettingsWiring& settings, const RotationWiring& wiring) {
    CustomRotations&    rotations = *wiring.rotations;
    CustomRotationSlot& slot      = presetSlot(rotations, game.rotationEditor.preset);
    const bool          heldInUse = slot.progression == rotations.working;

    slot = CustomRotationSlot{};
    writeDocument(wiring);
    cue(game, SquareSfxId::TINK);

    const Settings current = settings.current();
    if (current.paletteRotation == PaletteRotation::CUSTOM && heldInUse &&
        !savedSlotOf(rotations)) {
        Settings next        = current;
        next.paletteRotation = PaletteRotation::OFF;
        changeSettings(game, settings, next);
    }
}

void enterNumber(GameContext& game, const RotationWiring& wiring, const CustomPalettes* palettes) {
    if (wiring.rotations == nullptr) {
        return;
    }
    RotationEditorState&     ui     = game.rotationEditor;
    const render::ShadeRamp& colors = wiring.rotations->working.levels[ui.level];
    ui.entering                     = true;
    ui.pointed.reset();
    ui.entered                      = paletteChoiceOfColors(colors, palettes);
    ui.colorsOnEntry                = colors;
    game.flow.keyRepeatTimer        = 0;
}

// A or Start: an action on its row, entering the number in the grid, nothing on the preset row.
void choose(GameContext& game, const RotationWiring& wiring, const CustomPalettes* palettes) {
    const RotationEditorRow row    = game.rotationEditor.row;
    const RotationChoice    preset = game.rotationEditor.preset;

    if (row == RotationEditorRow::LEVELS) {
        enterNumber(game, wiring, palettes);
        return;
    }
    if (!rotationEditorActionCanAct(row, preset, wiring.rotations)) {
        return;
    }

    CustomRotations& rotations = *wiring.rotations;
    switch (row) {
        case RotationEditorRow::LOAD:
            if (hasUnsavedChanges(rotations)) {
                openQuestion(game, RotationEditorQuestion::LOAD_UNSAVED);
            } else {
                loadPreset(game, wiring);
            }
            return;
        case RotationEditorRow::SAVE: {
            const CustomRotationSlot& slot = presetSlot(rotations, preset);
            if (slot.present && slot.progression != rotations.working) {
                openQuestion(game, RotationEditorQuestion::SAVE_OVER);
            } else {
                openNaming(game, rotations);
            }
            return;
        }
        case RotationEditorRow::CLEAR:
            openQuestion(game, RotationEditorQuestion::CLEAR);
            return;
        default:
            return;
    }
}

// ── An entered number ─────────────────────────────────────────────────────────────────────────────

// How many stops of the palette walk Up and Down move an entered number: the up and down arrows' step.
constexpr int kNumberTenStep = layout::kNumberTenStep;

// The entered number is the shared selector over the palette walk, its index the place where the entered
// number stands (paletteWalkPlaceOf) - never a stop read back off the level's colors, which would put a slot
// holding a ramp's colors back on that ramp and leave every slot after it out of reach. A press steps it,
// clamped as the selector clamps; a click on its words cycles it. On a change the stop it lands on gives the
// level its colors and the rotations are written.
void changeNumber(GameContext& game, const RotationWiring& wiring, const CustomPalettes* palettes,
                  SelectorInput input) {
    RotationEditorState& ui = game.rotationEditor;
    if (wiring.rotations == nullptr) {
        return;
    }
    const PaletteWalkPlace place = paletteWalkPlaceOf(ui.entered, palettes);
    int                    index = place.index;
    if (!changeSelector(game, index, place.count, input)) {
        return;
    }
    // A change always leaves the place it started from, and only that place - the `C` alone - is off the walk, so
    // the selector lands on a stop.
    const std::optional<PaletteChoice> target = paletteChoiceAtPlaceOf(!ui.entered.has_value(), palettes, index);
    if (!target) {
        return;
    }
    ui.entered = target;
    wiring.rotations->working.levels[ui.level] = colorsOf(*target, palettes != nullptr ? *palettes : kNoPalettes);
    writeDocument(wiring);
}

// `delta` stops along the palette walk (negative is back), clamped at its ends.
void stepNumber(GameContext& game, const RotationWiring& wiring, const CustomPalettes* palettes,
                int delta) {
    changeNumber(game, wiring, palettes, selectorPress(delta));
}

void keepNumber(GameContext& game) {
    game.rotationEditor.entering = false;
    game.rotationEditor.entered.reset();
    cue(game, SquareSfxId::TINK);
}

// B: the level goes back to the palette it wore when it was entered, unannounced.
void putBackNumber(GameContext& game, const RotationWiring& wiring) {
    RotationEditorState& ui = game.rotationEditor;
    ui.entering             = false;
    ui.entered.reset();
    if (wiring.rotations == nullptr) {
        return;
    }
    render::ShadeRamp& colors = wiring.rotations->working.levels[ui.level];
    if (colors == ui.colorsOnEntry) {
        return;
    }
    colors = ui.colorsOnEntry;
    writeDocument(wiring);
}

// ── The name screen ───────────────────────────────────────────────────────────────────────────────

// The save itself: the slot takes the working rotation under the name written - or under its own
// number where every place is a space.
void finishName(GameContext& game, const RotationWiring& wiring) {
    RotationEditorState& ui = game.rotationEditor;
    ui.naming               = false;
    game.screens.cursorVisible = true;
    game.flow.timer1           = kScreenBlinkFrames;
    if (wiring.rotations == nullptr) {
        return;
    }

    RotationName name = blankRotationName();
    std::copy_n(ui.name.field.text.begin(), kRotationNameLength, name.begin());
    if (textFieldValue(ui.name.field).empty()) {
        const std::string number = std::to_string(ui.preset.slot);
        std::copy_n(number.begin(), std::min(number.size(), kRotationNameLength), name.begin());
    }

    CustomRotations& rotations   = *wiring.rotations;
    presetSlot(rotations, ui.preset) =
        CustomRotationSlot{.present = true, .name = name, .progression = rotations.working};
    writeDocument(wiring);
    cue(game, SquareSfxId::TINK);
}

// The save is called off and nothing is written.
void cancelName(GameContext& game) {
    game.rotationEditor.naming = false;
    game.screens.cursorVisible = true;
    game.flow.timer1           = kScreenBlinkFrames;
    cue(game, SquareSfxId::CHANGE_SCREEN);
}

// The name screen's frame is the shared name screen's (systems/name_entry.h).
void namingFrame(GameContext& game, const RotationWiring& wiring) {
    switch (nameEntryFrame(game, game.rotationEditor.name)) {
        case NameEntryResult::CONFIRMED:
            finishName(game, wiring);
            return;
        case NameEntryResult::CANCELLED:
            cancelName(game);
            return;
        case NameEntryResult::EDITING:
            return;
    }
}

// ── A question ────────────────────────────────────────────────────────────────────────────────────

void closeQuestion(GameContext& game) {
    game.rotationEditor.question = RotationEditorQuestion::NONE;
    closeYesNoQuestion(game, game.rotationEditor.answerYes);
}

// The question's frame: the answer the cursor is on, and on "yes" the write it guards. B and "no" both
// leave it with nothing changed.
void questionFrame(GameContext& game, const SettingsWiring& settings, const RotationWiring& wiring) {
    const QuestionResult result = yesNoQuestionFrame(game, game.rotationEditor.answerYes);
    if (result == QuestionResult::ASKING) {
        return;
    }
    if (result == QuestionResult::YES && wiring.rotations != nullptr) {
        switch (game.rotationEditor.question) {
            case RotationEditorQuestion::LOAD_UNSAVED:
                loadPreset(game, wiring);
                break;
            case RotationEditorQuestion::CLEAR:
                clearPreset(game, settings, wiring);
                break;
            case RotationEditorQuestion::SAVE_OVER:
                // The question is answered; the name screen takes the screen in its place.
                closeQuestion(game);
                openNaming(game, *wiring.rotations);
                return;
            case RotationEditorQuestion::NONE:
                break;
        }
    }
    closeQuestion(game);
}

// ── The mouse ─────────────────────────────────────────────────────────────────────────────────────

// Put the cursor on `spot`, shown at once.
void putCursor(GameContext& game, RotationEditorSpot spot) {
    RotationEditorState& ui = game.rotationEditor;
    ui.row                  = spot.row;
    if (spot.row == RotationEditorRow::LEVELS) {
        ui.level = spot.level;
    }
    showRowCursor(game);
}

// A click on `spot` with nothing entered: what A does there - the preset row's selector takes the click's own law,
// an action acts, a cell enters its number.
void clickSpot(GameContext& game, const RotationWiring& wiring, const CustomPalettes* palettes,
               RotationEditorSpot spot) {
    putCursor(game, spot);
    if (spot.row == RotationEditorRow::PRESET) {
        changePreset(game, wiring, selectorClick(layout::kPresetLayout, game.joypad.pointer.cursor.x));
        return;
    }
    choose(game, wiring, palettes);
}

// The mouse while a number is entered, the cell being its selector (layout::cellSelectorLayout). The right button
// puts the number back, as B does. A click on one of the number's four arrows steps it that way - one stop left or
// right, ten up or down - and a click anywhere else on its cell cycles it to the next stop, as a click on any
// selector's words does; a click anywhere else keeps the number, as A does, then acts where it landed. Moving leaves
// the number entered and points the cursor where the next click lands. Answers whether one of its buttons was the
// frame's.
bool enteredPointerFrame(GameContext& game, const RotationWiring& wiring, const CustomPalettes* palettes) {
    RotationEditorState&                    ui     = game.rotationEditor;
    const PointerState&                     mouse  = game.joypad.pointer;
    const int                               x      = mouse.cursor.x;
    const int                               y      = mouse.cursor.y;
    const std::optional<RotationEditorSpot> over   = layout::spotAt(x, y);
    const render::SelectorLayout            number = layout::cellSelectorLayout(ui.level);
    const RotationEditorSpot entered{.row = RotationEditorRow::LEVELS, .level = ui.level};
    if (mouse.rightClicked) {
        ui.pointed.reset();
        putBackNumber(game, wiring);
        return true;
    }
    if (mouse.clicked) {
        ui.pointed.reset();
        // An up or a down arrow can stand in the band of the cell above or below, so the arrows are found first.
        if (render::selectorArrowAt(number, x, y) != 0 || over == entered) {
            changeNumber(game, wiring, palettes, selectorClick(number, x, y, layout::kNumberTenStep));
            return true;
        }
        keepNumber(game);
        if (over) {
            clickSpot(game, wiring, palettes, *over);
        }
        return true;
    }
    if (mouse.moved) {
        const bool onArrow = render::selectorArrowAt(number, x, y) != 0;
        ui.pointed         = !over || *over == entered || onArrow ? std::nullopt : over;
        if (ui.pointed) {
            showRowCursor(game);
        }
    }
    return false;
}

// The mouse, ahead of the buttons, in the walk and with a number entered: the back arrow leaves, as B does in the
// walk, and the right button too while nothing is entered; moving onto a row or a cell puts the cursor there; a click
// does what A does where it landed (clickSpot). Answers whether one of its buttons was the frame's.
bool pointerFrame(GameContext& game, const RotationWiring& wiring, const CustomPalettes* palettes) {
    RotationEditorState& ui    = game.rotationEditor;
    const PointerState&  mouse = game.joypad.pointer;
    if (!mouse.onScreen) {
        ui.pointed.reset();
        return false;
    }
    if (backButtonClicked(mouse) || (!ui.entering && mouseGoesBack(mouse))) {
        ui.pointed.reset();
        leave(game);
        return true;
    }
    if (ui.entering) {
        return enteredPointerFrame(game, wiring, palettes);
    }
    const std::optional<RotationEditorSpot> over = layout::spotAt(mouse.cursor.x, mouse.cursor.y);
    if (!over || !(mouse.clicked || mouse.moved)) {
        return mouse.clicked;
    }
    if (!mouse.clicked) {
        putCursor(game, *over);
        return false;
    }
    clickSpot(game, wiring, palettes, *over);
    return true;
}

// ── The held preview ──────────────────────────────────────────────────────────────────────────────

// The held preview's `level` item is the shared selector over the ten levels; the cursor follows it.
void stepPreviewLevel(GameContext& game, int delta) {
    int index = game.rotationEditor.level;
    if (changeSelector(game, index, static_cast<int>(kRotationLevelCount), selectorPress(delta))) {
        game.rotationEditor.level = static_cast<std::uint8_t>(index);
    }
}

// ── The tables ────────────────────────────────────────────────────────────────────────────────────

using Effect = void (*)(GameContext&, const SettingsWiring&, const RotationWiring&,
                        const CustomPalettes*);

struct Bind {
    Action action;
    Effect effect;
};

constexpr std::array kWalkBinds{
    Bind{Action::MenuUp,
         [](GameContext& g, const SettingsWiring&, const RotationWiring&, const CustomPalettes*) {
             moveRow(g, -1);
         }},
    Bind{Action::MenuDown,
         [](GameContext& g, const SettingsWiring&, const RotationWiring&, const CustomPalettes*) {
             moveRow(g, +1);
         }},
    Bind{Action::MenuLeft,
         [](GameContext& g, const SettingsWiring&, const RotationWiring& r, const CustomPalettes*) {
             sideways(g, r, -1);
         }},
    Bind{Action::MenuRight,
         [](GameContext& g, const SettingsWiring&, const RotationWiring& r, const CustomPalettes*) {
             sideways(g, r, +1);
         }},
    Bind{Action::Confirm,
         [](GameContext& g, const SettingsWiring&, const RotationWiring& r,
            const CustomPalettes* p) { choose(g, r, p); }},
    Bind{Action::Start,
         [](GameContext& g, const SettingsWiring&, const RotationWiring& r,
            const CustomPalettes* p) { choose(g, r, p); }},
    Bind{Action::Back,
         [](GameContext& g, const SettingsWiring&, const RotationWiring&, const CustomPalettes*) {
             leave(g);
         }},
};

// The four directions are not here: an entered number reads them as held, on the key repeat, ahead
// of this table (enteringFrame).
constexpr std::array kEnteringBinds{
    Bind{Action::Confirm,
         [](GameContext& g, const SettingsWiring&, const RotationWiring&, const CustomPalettes*) {
             keepNumber(g);
         }},
    Bind{Action::Start,
         [](GameContext& g, const SettingsWiring&, const RotationWiring&, const CustomPalettes*) {
             keepNumber(g);
         }},
    Bind{Action::Back,
         [](GameContext& g, const SettingsWiring&, const RotationWiring& r, const CustomPalettes*) {
             putBackNumber(g, r);
         }},
};

// Up and Right are the next level, Down and Left the previous one.
constexpr std::array kPreviewBinds{
    Bind{Action::MenuUp,
         [](GameContext& g, const SettingsWiring&, const RotationWiring&, const CustomPalettes*) {
             stepPreviewLevel(g, +1);
         }},
    Bind{Action::MenuRight,
         [](GameContext& g, const SettingsWiring&, const RotationWiring&, const CustomPalettes*) {
             stepPreviewLevel(g, +1);
         }},
    Bind{Action::MenuDown,
         [](GameContext& g, const SettingsWiring&, const RotationWiring&, const CustomPalettes*) {
             stepPreviewLevel(g, -1);
         }},
    Bind{Action::MenuLeft,
         [](GameContext& g, const SettingsWiring&, const RotationWiring&, const CustomPalettes*) {
             stepPreviewLevel(g, -1);
         }},
};

void dispatch(GameContext& game, const SettingsWiring& settings, const RotationWiring& rotations,
              const CustomPalettes* palettes, std::span<const Bind> binds) {
    for (const Bind& bind : binds) {
        if (pressed(game, bind.action)) {
            bind.effect(game, settings, rotations, palettes);
            return;
        }
    }
}

// One direction read on the key repeat, and the step it makes.
struct Repeated {
    Action action;
    int    delta;
};

// Directions on the key repeat - a press fires at once, a hold fires again after 23 frames and every
// 9 after that - each read ahead of the ones after it. Returns whether any was down, which makes a
// held direction the whole frame's input.
template <typename Fire>
bool repeatedDirections(GameContext& game, std::initializer_list<Repeated> directions, Fire fire) {
    for (const Repeated& direction : directions) {
        const bool isPressed = pressed(game, direction.action);
        const bool isHeld    = held(game, direction.action);
        if (isPressed || isHeld) {
            if (keyRepeatFire(game.flow.keyRepeatTimer, isPressed, isHeld)) {
                fire(direction.delta);
            }
            return true;
        }
    }
    return false;
}

// An entered number's frame: Left and Right one stop, then Up and Down ten, on the key repeat, and
// only then the table.
void enteringFrame(GameContext& game, const SettingsWiring& settings,
                   const RotationWiring& rotations, const CustomPalettes* palettes) {
    if (repeatedDirections(game,
                           {{Action::MenuLeft, -1},
                            {Action::MenuRight, +1},
                            {Action::MenuUp, +kNumberTenStep},
                            {Action::MenuDown, -kNumberTenStep}},
                           [&](int delta) { stepNumber(game, rotations, palettes, delta); })) {
        return;
    }
    dispatch(game, settings, rotations, palettes, kEnteringBinds);
}

}  // namespace

void openRotationEditor(GameContext& game, const CustomRotations* rotations) {
    game.rotationEditor.reset();
    game.rotationEditor.mouseHere = mouseHereOnOpening(game.joypad.pointer);
    if (rotations != nullptr) {
        game.rotationEditor.preset = RotationChoice{.mode = PaletteRotation::CUSTOM,
                                                    .slot = savedSlotOf(*rotations).value_or(1)};
    }
    game.screens.cursorVisible = true;
    game.flow.timer1           = kScreenBlinkFrames;
    game.flow.gameState        = GameState::ROTATION_EDITOR;
}

WalkPlace rotationEditorPresetPlace(RotationChoice preset, const CustomRotations* rotations) noexcept {
    if (rotations == nullptr) {
        return WalkPlace{.index = 0, .count = 1};
    }
    const int count = kShippedCount + static_cast<int>(kCustomRotationSlotCount);
    if (preset.mode != PaletteRotation::CUSTOM) {
        return WalkPlace{.index = static_cast<int>(static_cast<std::uint8_t>(preset.mode)) -
                                  static_cast<int>(static_cast<std::uint8_t>(kFirstShipped)),
                         .count = count};
    }
    return WalkPlace{.index = kShippedCount + static_cast<int>(preset.slot) - 1, .count = count};
}

RotationChoice rotationEditorPresetAtPlace(int index) noexcept {
    if (index < kShippedCount) {
        return RotationChoice{.mode = static_cast<PaletteRotation>(static_cast<std::uint8_t>(kFirstShipped) + index)};
    }
    return RotationChoice{.mode = PaletteRotation::CUSTOM, .slot = static_cast<std::uint8_t>(index - kShippedCount + 1)};
}

bool rotationEditorActionCanAct(RotationEditorRow action, RotationChoice preset,
                                const CustomRotations* rotations) noexcept {
    if (rotations == nullptr) {
        return false;
    }
    if (const render::RotationPalettes* table = render::presetRotation(preset.mode)) {
        return action == RotationEditorRow::LOAD && *table != rotations->working.levels;
    }
    if (!isSlot(preset)) {
        return false;
    }
    const CustomRotationSlot& slot = rotations->slots[preset.slot - 1];
    switch (action) {
        case RotationEditorRow::LOAD:
            return slot.present && slot.progression != rotations->working;
        case RotationEditorRow::SAVE:
            return true;
        case RotationEditorRow::CLEAR:
            return slot.present;
        default:
            return false;
    }
}

std::string rotationPresetText(RotationChoice preset, const CustomRotations& rotations) {
    if (preset.mode != PaletteRotation::CUSTOM) {
        return std::string{render::presetRotationName(preset.mode)};
    }
    if (!isSlot(preset)) {
        return {};
    }
    std::string name = rotationNameText(rotations.slots[preset.slot - 1].name);
    if (name.empty()) {
        name = std::to_string(preset.slot);
    }
    return name;
}

bool rotationEditorNaming(const GameContext& game) noexcept {
    return game.flow.gameState == GameState::ROTATION_EDITOR && game.rotationEditor.naming &&
           nameEntryTyping(game.rotationEditor.name);
}

std::optional<PaletteChoice> levelPaletteChoice(const RotationEditorState& ui,
                                                const CustomRotations&     rotations,
                                                const CustomPalettes*      palettes,
                                                std::size_t                level) noexcept {
    if (ui.entering && level == ui.level) {
        return ui.entered;
    }
    return paletteChoiceOfColors(rotations.working.levels[level], palettes);
}

void rotationEditor(GameContext& game, const SettingsWiring& settings,
                    const RotationWiring& rotations, const CustomPalettes* palettes) {
    RotationEditorState& ui = game.rotationEditor;
    blinkScreenCursor(game);
    ui.previewing = held(game, Action::Select);
    ui.mouseHere  = mouseHereNow(ui.mouseHere, game.joypad.pointer);
    if (ui.previewing) {
        // Only the walk steps the preview's level. Every other mode keeps its place until release.
        if (!ui.entering && !ui.naming && ui.question == RotationEditorQuestion::NONE) {
            dispatch(game, settings, rotations, palettes, kPreviewBinds);
        }
        return;
    }
    if (ui.naming) {
        namingFrame(game, rotations);
    } else if (ui.question != RotationEditorQuestion::NONE) {
        questionFrame(game, settings, rotations);
    } else if (pointerFrame(game, rotations, palettes)) {
        return;
    } else if (ui.entering) {
        enteringFrame(game, settings, rotations, palettes);
    } else {
        dispatch(game, settings, rotations, palettes, kWalkBinds);
    }
}

void installRotationEditor(GameStateDispatcher& dispatcher, SettingsWiring settings,
                           RotationWiring rotations, const CustomPalettes* palettes) {
    dispatcher.setHandler(GameState::ROTATION_EDITOR,
                          [settings = std::move(settings), rotations = std::move(rotations),
                           palettes](GameContext& g) {
                              rotationEditor(g, settings, rotations, palettes);
                          });
}

}  // namespace kirpich::systems
