#include "render/screens/palette_editor/palette_editor.h"

#include <array>
#include <optional>
#include <span>
#include <utility>

#include <kirpich/action.h>
#include <kirpich/game_state.h>

#include "data/sfx.h"                              // SquareSfxId
#include "render/components/number_entry.h"        // numberEntryHit
#include "render/palettes.h"                       // freshCustomPalette
#include "render/screens/palette_editor/layout.h"  // the mouse's rows, channels and arrows
#include "retropp/input.h"                         // actionId
#include "systems/back_button.h"
#include "systems/field_row.h"                     // pointAtRow
#include "systems/game_state_dispatcher.h"
#include "systems/page_arrows.h"                   // pageUpArrowAt
#include "systems/selector.h"                      // changeSelector, selectorPress, selectorClick
#include "systems/number_entry.h"
#include "systems/yes_no_question.h"

namespace kirpich::systems {

namespace {

bool pressed(const GameContext& game, Action action) {
    return game.joypad.pressed.test(retropp::actionId(action));
}

namespace layout = render::palette_editor;

bool held(const GameContext& game, Action action) {
    return game.joypad.held.test(retropp::actionId(action));
}

void cue(GameContext& game, SquareSfxId sound) {
    game.audioCues.square = sound;
}

// The slot the preset names.
CustomPaletteSlot& presetSlot(CustomPalettes& palettes, std::uint8_t preset) {
    return palettes.slots[preset - 1];
}

// Put the working palette's new colors into effect and write them out, in that order.
void commitWorking(const CustomPaletteWiring& wiring) {
    if (wiring.apply) {
        wiring.apply(wiring.palettes->working);
    }
    if (wiring.save) {
        wiring.save(*wiring.palettes);
    }
}

void writeDocument(const CustomPaletteWiring& wiring) {
    if (wiring.save) {
        wiring.save(*wiring.palettes);
    }
}

// ── Leaving ───────────────────────────────────────────────────────────────────────────────────────

void leave(GameContext& game) {
    cue(game, SquareSfxId::CHANGE_SCREEN);
    openPaletteSettings(game);
}

// ── The walk ──────────────────────────────────────────────────────────────────────────────────────

// Up past the first row leaves; Down at the last row is an end stop.
void moveRow(GameContext& game, int delta) {
    const int next = static_cast<int>(game.paletteEditor.row) + delta;
    if (next < 0) {
        leave(game);
        return;
    }
    if (next >= static_cast<int>(kPaletteEditorRowCount)) {
        return;
    }
    game.paletteEditor.row = static_cast<PaletteEditorRow>(next);
    cue(game, SquareSfxId::TINK);
}

// The preset selector changed by `input`: one of the 99 slots, held as the slot's number, which the shared selector
// steps with end stops and cycles round (systems/selector.h). With no palettes behind the wiring it does nothing.
void changePreset(GameContext& game, const CustomPaletteWiring& wiring, SelectorInput input) {
    if (wiring.palettes == nullptr) {
        return;
    }
    PaletteEditorState& ui    = game.paletteEditor;
    int                 index = static_cast<int>(ui.preset) - 1;
    if (changeSelector(game, index, static_cast<int>(kCustomPaletteSlotCount), input)) {
        ui.preset = static_cast<std::uint8_t>(index + 1);
    }
}

void moveChannel(GameContext& game, int delta) {
    const int next = static_cast<int>(game.paletteEditor.channel) + delta;
    if (next < 0 || next >= static_cast<int>(kColorChannelCount)) {
        return;
    }
    game.paletteEditor.channel = static_cast<ColorChannel>(next);
    cue(game, SquareSfxId::TINK);
}

// Left and Right: the preset on its row, the channel on a shade row, nothing on an action row.
void sideways(GameContext& game, const CustomPaletteWiring& wiring, int delta) {
    const PaletteEditorRow row = game.paletteEditor.row;
    if (row == PaletteEditorRow::PRESET) {
        changePreset(game, wiring, selectorPress(delta));
    } else if (shadeOf(row)) {
        moveChannel(game, delta);
    }
}

void openQuestion(GameContext& game, PaletteEditorQuestion question) {
    game.paletteEditor.question = question;
    openYesNoQuestion(game, game.paletteEditor.answerYes);
}

// The three writes the actions make, after any question is answered yes.
void loadPreset(GameContext& game, const CustomPaletteWiring& wiring) {
    CustomPalettes& palettes = *wiring.palettes;
    palettes.working         = presetSlot(palettes, game.paletteEditor.preset).shades;
    commitWorking(wiring);
    cue(game, SquareSfxId::TINK);
}

void savePreset(GameContext& game, const CustomPaletteWiring& wiring) {
    CustomPalettes& palettes = *wiring.palettes;
    presetSlot(palettes, game.paletteEditor.preset) =
        CustomPaletteSlot{.present = true, .shades = palettes.working};
    writeDocument(wiring);
    cue(game, SquareSfxId::TINK);
}

// Clearing the slot that holds the palette in use - with no other slot holding it - puts the game back
// on the built-in ramp underneath, the one stepping off the slots on the Palette screen returns to.
// The working palette is left as it is.
void clearPreset(GameContext& game, const SettingsWiring& settings,
                 const CustomPaletteWiring& wiring) {
    CustomPalettes&    palettes = *wiring.palettes;
    CustomPaletteSlot& slot     = presetSlot(palettes, game.paletteEditor.preset);
    const bool         heldInUse = slot.shades == palettes.working;

    slot = CustomPaletteSlot{};
    writeDocument(wiring);
    cue(game, SquareSfxId::TINK);

    const Settings current = settings.current();
    if (current.customPalette && heldInUse && !savedSlotOf(palettes)) {
        Settings next      = current;
        next.customPalette = false;
        changeSettings(game, settings, next);
    }
}

// A channel's value is entered in three places, 000-255.
constexpr std::uint8_t kChannelPlaces = 3;

void enterValue(GameContext& game, const CustomPaletteWiring& wiring) {
    PaletteEditorState&              ui    = game.paletteEditor;
    const std::optional<std::size_t> shade = shadeOf(ui.row);
    if (!shade || wiring.palettes == nullptr) {
        return;
    }
    ui.entering.emplace();
    openNumberEntry(*ui.entering, channelValue(wiring.palettes->working, *shade, ui.channel), 0, 255,
                    kChannelPlaces);
    game.flow.keyRepeatTimer = 0;
}

// A or Start: an action on its row, entering the value on a shade row, nothing on the preset row.
void choose(GameContext& game, const CustomPaletteWiring& wiring) {
    const PaletteEditorRow row    = game.paletteEditor.row;
    const std::uint8_t     preset = game.paletteEditor.preset;

    if (shadeOf(row)) {
        enterValue(game, wiring);
        return;
    }
    if (!paletteEditorActionCanAct(row, preset, wiring.palettes)) {
        return;
    }

    switch (row) {
        case PaletteEditorRow::LOAD:
            if (hasUnsavedChanges(*wiring.palettes)) {
                openQuestion(game, PaletteEditorQuestion::LOAD_UNSAVED);
            } else {
                loadPreset(game, wiring);
            }
            return;
        case PaletteEditorRow::SAVE:
            if (presetSlot(*wiring.palettes, preset).present) {
                openQuestion(game, PaletteEditorQuestion::SAVE_OVER);
            } else {
                savePreset(game, wiring);
            }
            return;
        case PaletteEditorRow::CLEAR:
            openQuestion(game, PaletteEditorQuestion::CLEAR);
            return;
        default:
            return;
    }
}

// ── An entered value ──────────────────────────────────────────────────────────────────────────────

// The entered value into the working palette, put into effect and written, when the entry holds another
// value than the channel. Every step, typed digit and click that changes the entry passes through here.
void writeEntered(GameContext& game, const CustomPaletteWiring& wiring) {
    const PaletteEditorState&        ui    = game.paletteEditor;
    const std::optional<std::size_t> shade = shadeOf(ui.row);
    if (!ui.entering || !shade || wiring.palettes == nullptr) {
        return;
    }
    const auto value = static_cast<std::uint8_t>(ui.entering->value);
    if (channelValue(wiring.palettes->working, *shade, ui.channel) == value) {
        return;
    }
    setChannelValue(wiring.palettes->working, *shade, ui.channel, value);
    commitWorking(wiring);
}

void keepValue(GameContext& game) {
    game.paletteEditor.entering.reset();
    game.paletteEditor.pointedRow.reset();
    cue(game, SquareSfxId::TINK);
}

// B: the value goes back to what it was when it was entered, unannounced.
void cancelValue(GameContext& game, const CustomPaletteWiring& wiring) {
    PaletteEditorState& ui = game.paletteEditor;
    if (!ui.entering) {
        return;
    }
    ui.entering->value = ui.entering->valueOnEntry;
    writeEntered(game, wiring);
    ui.entering.reset();
    ui.pointedRow.reset();
}

// ── A question ────────────────────────────────────────────────────────────────────────────────────

// The question's frame: the answer the cursor is on, and on "yes" the write it guards. B and "no" both
// leave it with nothing changed.
void questionFrame(GameContext& game, const SettingsWiring& settings,
                   const CustomPaletteWiring& wiring) {
    PaletteEditorState&  ui     = game.paletteEditor;
    const QuestionResult result = yesNoQuestionFrame(game, ui.answerYes);
    if (result == QuestionResult::ASKING) {
        return;
    }
    if (result == QuestionResult::YES && wiring.palettes != nullptr) {
        switch (ui.question) {
            case PaletteEditorQuestion::LOAD_UNSAVED:
                loadPreset(game, wiring);
                break;
            case PaletteEditorQuestion::SAVE_OVER:
                savePreset(game, wiring);
                break;
            case PaletteEditorQuestion::CLEAR:
                clearPreset(game, settings, wiring);
                break;
            case PaletteEditorQuestion::NONE:
                break;
        }
    }
    ui.question = PaletteEditorQuestion::NONE;
    closeYesNoQuestion(game, ui.answerYes);
}

// ── The tables ────────────────────────────────────────────────────────────────────────────────────

using Effect = void (*)(GameContext&, const SettingsWiring&, const CustomPaletteWiring&);

struct Bind {
    Action action;
    Effect effect;
};

constexpr std::array kWalkBinds{
    Bind{Action::MenuUp,
         [](GameContext& g, const SettingsWiring&, const CustomPaletteWiring&) { moveRow(g, -1); }},
    Bind{Action::MenuDown,
         [](GameContext& g, const SettingsWiring&, const CustomPaletteWiring&) { moveRow(g, +1); }},
    Bind{Action::MenuLeft,
         [](GameContext& g, const SettingsWiring&, const CustomPaletteWiring& w) {
             sideways(g, w, -1);
         }},
    Bind{Action::MenuRight,
         [](GameContext& g, const SettingsWiring&, const CustomPaletteWiring& w) {
             sideways(g, w, +1);
         }},
    Bind{Action::Confirm,
         [](GameContext& g, const SettingsWiring&, const CustomPaletteWiring& w) { choose(g, w); }},
    Bind{Action::Start,
         [](GameContext& g, const SettingsWiring&, const CustomPaletteWiring& w) { choose(g, w); }},
    Bind{Action::Back,
         [](GameContext& g, const SettingsWiring&, const CustomPaletteWiring&) { leave(g); }},
};

void dispatch(GameContext& game, const SettingsWiring& settings, const CustomPaletteWiring& wiring,
              std::span<const Bind> binds) {
    for (const Bind& bind : binds) {
        if (pressed(game, bind.action)) {
            bind.effect(game, settings, wiring);
            return;
        }
    }
}

// An entered value's frame: the number entry's (numberEntryFrame), then the channel written from it. A keeps
// the value with a cue; B and Escape put it back, unannounced. Tab, the next field, has none to go to here.
void enteringFrame(GameContext& game, const CustomPaletteWiring& wiring) {
    PaletteEditorState&     ui     = game.paletteEditor;
    const NumberEntryResult result = numberEntryFrame(game, *ui.entering);
    writeEntered(game, wiring);
    switch (result) {
        case NumberEntryResult::KEPT:
            keepValue(game);
            return;
        case NumberEntryResult::RESTORED:
            ui.entering.reset();
            ui.pointedRow.reset();
            return;
        case NumberEntryResult::EDITING:
        case NumberEntryResult::NEXT_FIELD:
            return;
    }
}

// ── The mouse ─────────────────────────────────────────────────────────────────────────────────────

// A click on the entered value: its arrows step the value or move its place, and a digit picks that place
// (clickNumberEntry), the channel written from it. A click in the value's own column, beside its digits,
// does nothing. Answers whether the click was the value's.
bool clickEnteredValue(GameContext& game, const CustomPaletteWiring& wiring) {
    PaletteEditorState&              ui    = game.paletteEditor;
    const std::optional<std::size_t> shade = shadeOf(ui.row);
    if (!ui.entering || !shade) {
        return false;
    }
    if (clickNumberEntry(game, *ui.entering, layout::valueLayout(*shade, ui.channel))) {
        writeEntered(game, wiring);
        return true;
    }
    const retropp::Vec2i at = game.joypad.pointer.cursor;
    return layout::paletteEditorRowAt(at.x, at.y) == ui.row && layout::channelAt(at.x) == ui.channel;
}

// What a left click on a row does once the cursor is there: on the preset's row it is the selector's click - an
// arrow steps the preset, anywhere else cycles it - on an action it acts as A does, and on a shade's value it
// enters it.
void clickRow(GameContext& game, const CustomPaletteWiring& wiring, bool onValue) {
    const PaletteEditorRow row = game.paletteEditor.row;
    const retropp::Vec2i   at  = game.joypad.pointer.cursor;
    if (row == PaletteEditorRow::PRESET) {
        changePreset(game, wiring, selectorClick(layout::kPresetLayout, at.x));
    } else if (!shadeOf(row) || onValue) {
        choose(game, wiring);
    }
}

// The mouse moving, with no button, while a value is entered: the value stays entered, and the cursor is drawn on the
// row and the channel the mouse is over, where its next click lands - nothing while the mouse is on the entered
// value, its digits and its arrows, or on its own row and channel.
void pointWhileEntering(GameContext& game, std::optional<PaletteEditorRow> over,
                        std::optional<ColorChannel> channel) {
    PaletteEditorState&              ui    = game.paletteEditor;
    const PointerState&              mouse = game.joypad.pointer;
    const std::optional<std::size_t> shade = shadeOf(ui.row);
    if (!over || !shade) {
        return;
    }
    const bool onValue = render::numberEntryHit(layout::valueLayout(*shade, ui.channel), *ui.entering,
                                                mouse.cursor.x, mouse.cursor.y)
                             .has_value();
    const ColorChannel at = channel.value_or(ui.channel);
    if (onValue || (*over == ui.row && at == ui.channel)) {
        ui.pointedRow.reset();
    } else {
        ui.pointedRow     = over;
        ui.pointedChannel = at;
    }
    showRowCursor(game);
}

// The mouse, ahead of the buttons. The right button puts an entered value back and closes it, as B does,
// and with none entered it leaves, as does a click on the back arrow. A click on the up arrow leaves, as Up on
// the first row does, keeping an entered value first as any click off it does. Moving onto a row puts the cursor
// there, and on a shade row onto a channel's value the channel; with a value entered, moving leaves it
// entered and draws the cursor where the next click lands (pointWhileEntering). A left click on the
// entered value is the value's (clickEnteredValue); anywhere else it keeps the value, as A does, and then
// moves the cursor and acts where it landed (clickRow). Answers whether one of its buttons was the frame's.
bool pointerFrame(GameContext& game, const CustomPaletteWiring& wiring) {
    PaletteEditorState& ui    = game.paletteEditor;
    const PointerState& mouse = game.joypad.pointer;
    if (!mouse.onScreen) {
        return false;
    }
    if (ui.entering && mouse.rightClicked) {
        cancelValue(game, wiring);
        return true;
    }
    if (mouseGoesBack(mouse)) {
        leave(game);
        return true;
    }
    if (ui.entering && mouse.clicked) {
        if (clickEnteredValue(game, wiring)) {
            ui.pointedRow.reset();
            return true;
        }
        keepValue(game);
    }
    if (mouse.clicked && pageUpArrowAt(mouse.cursor.x, mouse.cursor.y)) {
        leave(game);
        return true;
    }

    const std::optional<PaletteEditorRow> over = layout::paletteEditorRowAt(mouse.cursor.x, mouse.cursor.y);
    const std::optional<ColorChannel>     channel =
        over && shadeOf(*over) ? layout::channelAt(mouse.cursor.x) : std::nullopt;
    if (!ui.entering) {
        ui.pointedRow.reset();
    } else if (mouse.moved && !mouse.clicked) {
        pointWhileEntering(game, over, channel);
        return false;
    }
    const bool entered = ui.entering.has_value();
    std::optional<std::uint8_t> pointed;  // the editor keeps its own, with the channel (pointWhileEntering)
    const bool                  clicked = pointAtRow(game, ui.row, pointed, over, entered);
    if (channel && (clicked || (mouse.moved && !entered))) {
        ui.channel = *channel;
    }
    if (!clicked) {
        return mouse.clicked;
    }
    clickRow(game, wiring, channel.has_value());
    return true;
}

}  // namespace

void openPaletteEditor(GameContext& game, const CustomPalettes* palettes) {
    game.paletteEditor.reset();
    game.paletteEditor.mouseHere = mouseHereOnOpening(game.joypad.pointer);
    if (palettes != nullptr) {
        game.paletteEditor.preset = savedSlotOf(*palettes).value_or(1);
    }
    game.screens.cursorVisible = true;
    game.flow.timer1           = kScreenBlinkFrames;
    game.flow.gameState        = GameState::PALETTE_EDITOR;
}

bool paletteEditorActionCanAct(PaletteEditorRow action, std::uint8_t preset,
                               const CustomPalettes* palettes) noexcept {
    if (palettes == nullptr || preset < 1 || preset > kCustomPaletteSlotCount) {
        return false;
    }
    const CustomPaletteSlot& slot = palettes->slots[preset - 1];
    switch (action) {
        case PaletteEditorRow::LOAD:
            return slot.present && slot.shades != palettes->working;
        case PaletteEditorRow::SAVE:
            return !(slot.present && slot.shades == palettes->working);
        case PaletteEditorRow::CLEAR:
            return slot.present;
        default:
            return false;
    }
}

void paletteEditor(GameContext& game, const SettingsWiring& settings,
                   const CustomPaletteWiring& palettes) {
    PaletteEditorState& ui = game.paletteEditor;
    blinkScreenCursor(game);
    ui.mouseHere  = mouseHereNow(ui.mouseHere, game.joypad.pointer);
    ui.previewing = held(game, Action::Select);
    if (ui.previewing) {
        return;
    }
    if (ui.question != PaletteEditorQuestion::NONE) {
        questionFrame(game, settings, palettes);
    } else if (pointerFrame(game, palettes)) {
        return;
    } else if (ui.entering) {
        enteringFrame(game, palettes);
    } else {
        dispatch(game, settings, palettes, kWalkBinds);
    }
}

bool paletteEditorEntering(const GameContext& game) noexcept {
    return game.flow.gameState == GameState::PALETTE_EDITOR && game.paletteEditor.entering.has_value();
}

void installPaletteEditor(GameStateDispatcher& dispatcher, SettingsWiring settings,
                          CustomPaletteWiring palettes) {
    dispatcher.setHandler(GameState::PALETTE_EDITOR,
                          [settings = std::move(settings), palettes = std::move(palettes)](
                              GameContext& g) { paletteEditor(g, settings, palettes); });
}

}  // namespace kirpich::systems
