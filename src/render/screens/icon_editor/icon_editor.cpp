#include "render/screens/icon_editor/icon_editor.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdlib>
#include <span>
#include <utility>
#include <vector>

#include <kirpich/action.h>
#include <kirpich/game_state.h>

#include "data/sfx.h"                           // SquareSfxId
#include "render/screens/icon_editor/layout.h"  // cellAt, itemAt
#include "retropp/input.h"                      // actionId
#include "systems/game_state_dispatcher.h"
#include "systems/input.h"            // keyRepeatFire
#include "systems/settings_screen.h"  // blinkScreenCursor, kScreenBlinkFrames
#include "systems/yes_no_question.h"

namespace kirpich::systems {

namespace {

namespace layout = render::icon_editor;

constexpr int kSide = kProfileIconSide;

// The palettes a stop reads with none behind the editor. The walk is then the built-in palettes alone, and no
// built-in's colors are read from here.
const CustomPalettes kNoPalettes{};

bool pressed(const GameContext& game, Action action) {
    return game.joypad.pressed.test(retropp::actionId(action));
}

bool held(const GameContext& game, Action action) {
    return game.joypad.held.test(retropp::actionId(action));
}

void cue(GameContext& game, SquareSfxId sound) { game.audioCues.square = sound; }

// What every change of picture does: the cursor shown and the blink armed, so the new one opens with its
// cursor on.
void showCursor(GameContext& game) {
    game.screens.cursorVisible = true;
    game.flow.timer1           = kScreenBlinkFrames;
}

std::uint8_t& pixel(ProfileIcon& icon, int x, int y) {
    return icon[static_cast<std::size_t>(y) * kSide + static_cast<std::size_t>(x)];
}

// ── The stroke ────────────────────────────────────────────────────────────────────────────────────

void applyAtCursor(IconEditorState& ui) { applyIconTool(ui.canvas, ui.tool, ui.cursor, ui.shade); }

void beginStroke(IconEditorState& ui) {
    ui.stroking = true;
    applyAtCursor(ui);
}

// Move the cursor, and with a stroke down apply the tool where it lands.
void moveCursor(IconEditorState& ui, CanvasCell to) {
    if (to == ui.cursor) {
        return;
    }
    ui.cursor = to;
    if (ui.stroking) {
        applyAtCursor(ui);
    }
}

// Walk the cursor to `to` through the pixels between, so a drag faster than a pixel a tick leaves no gaps.
void dragCursor(IconEditorState& ui, CanvasCell to) {
    const CanvasCell from  = ui.cursor;
    const int        dx    = to.x - from.x;
    const int        dy    = to.y - from.y;
    const int        steps = std::max(std::abs(dx), std::abs(dy));
    const auto       along = [steps](int start, int delta, int step) {
        const int doubled = 2 * delta * step;
        return static_cast<std::uint8_t>(start + (doubled + (doubled < 0 ? -steps : steps)) / (2 * steps));
    };
    for (int step = 1; step <= steps; ++step) {
        moveCursor(ui, {.x = along(from.x, dx, step), .y = along(from.y, dy, step)});
    }
}

// ── The palette the canvas is shown under ─────────────────────────────────────────────────────────

render::ShadeRamp previewColors(const IconEditorState& ui, const IconEditorWiring& wiring) {
    const CustomPalettes& palettes = wiring.palettes != nullptr ? *wiring.palettes : kNoPalettes;
    return ui.preview ? colorsOf(*ui.preview, palettes) : palettes.working;
}

void applyPreview(const IconEditorState& ui, const IconEditorWiring& wiring) {
    if (wiring.applyPreview) {
        wiring.applyPreview(previewColors(ui, wiring));
    }
}

// One stop along the walk. Returns whether there was one.
bool stepPreview(IconEditorState& ui, const IconEditorWiring& wiring, int delta) {
    const std::optional<PaletteChoice> next = nextPaletteChoice(ui.preview, wiring.palettes, delta);
    if (!next) {
        return false;
    }
    ui.preview = next;
    applyPreview(ui, wiring);
    return true;
}

// What A does on the sidebar's item: the tool picked, the palette stepped on one, or the grid shown or hidden.
// Returns whether anything happened.
bool takeItem(IconEditorState& ui, const IconEditorWiring& wiring) {
    if (const std::optional<IconTool> tool = toolOf(ui.item)) {
        ui.tool = *tool;
        return true;
    }
    if (ui.item == SidebarItem::GRID) {
        ui.grid = !ui.grid;
        return true;
    }
    return stepPreview(ui, wiring, +1);
}

// ── The menu ──────────────────────────────────────────────────────────────────────────────────────

void openMenu(GameContext& game) {
    IconEditorState& ui = game.iconEditor;
    ui.menuOpen         = true;
    ui.menuRow          = IconMenuRow::SAVE;
    ui.stroking         = false;
    cue(game, SquareSfxId::CHANGE_SCREEN);
    showCursor(game);
}

void closeMenu(GameContext& game) {
    game.iconEditor.menuOpen = false;
    game.flow.keyRepeatTimer = 0;
    cue(game, SquareSfxId::CHANGE_SCREEN);
    showCursor(game);
}

void leave(GameContext& game) {
    game.profileScreen.editRow = EditProfileRow::USER_ICON;
    game.flow.gameState        = GameState::EDIT_PROFILE;
    cue(game, SquareSfxId::CHANGE_SCREEN);
    showCursor(game);
}

// The one write: the canvas becomes the player's icon.
void saveIcon(GameContext& game, const IconEditorWiring& wiring) {
    if (wiring.profile == nullptr) {
        return;
    }
    IconEditorState& ui        = game.iconEditor;
    wiring.profile->icon       = ui.canvas;
    wiring.profile->iconEdited = true;
    ui.saved                   = ui.canvas;
    if (wiring.save) {
        wiring.save(*wiring.profile);
    }
    cue(game, SquareSfxId::TINK);
}

void ask(GameContext& game, IconEditorQuestion question) {
    game.iconEditor.question = question;
    openYesNoQuestion(game, game.iconEditor.answerYes);
}

void walkMenu(GameContext& game, int delta) {
    const int next = static_cast<int>(game.iconEditor.menuRow) + delta;
    if (next < 0 || next >= static_cast<int>(kIconMenuRowCount)) {
        return;
    }
    game.iconEditor.menuRow = static_cast<IconMenuRow>(next);
    cue(game, SquareSfxId::TINK);
}

void takeMenuRow(GameContext& game, const IconEditorWiring& wiring) {
    const IconEditorState& ui = game.iconEditor;
    if (!iconMenuRowCanAct(ui.menuRow, ui)) {
        return;
    }
    switch (ui.menuRow) {
        case IconMenuRow::SAVE:
            saveIcon(game, wiring);
            return;
        case IconMenuRow::REVERT:
            ask(game, IconEditorQuestion::REVERT);
            return;
        case IconMenuRow::EXIT:
            if (iconUnsaved(ui)) {
                ask(game, IconEditorQuestion::EXIT);
            } else {
                leave(game);
            }
            return;
    }
}

void questionFrame(GameContext& game) {
    IconEditorState&     ui     = game.iconEditor;
    const QuestionResult result = yesNoQuestionFrame(game, ui.answerYes);
    if (result == QuestionResult::ASKING) {
        return;
    }
    if (result == QuestionResult::YES) {
        if (ui.question == IconEditorQuestion::REVERT) {
            ui.canvas = ui.saved;
        } else {
            leave(game);
        }
    }
    ui.question = IconEditorQuestion::NONE;
    closeYesNoQuestion(game, ui.answerYes);
}

// ── The focus ─────────────────────────────────────────────────────────────────────────────────────

void giveFocus(GameContext& game, IconEditorFocus focus) {
    game.iconEditor.focus    = focus;
    game.iconEditor.stroking = false;
    game.flow.keyRepeatTimer = 0;
    cue(game, SquareSfxId::TINK);
    showCursor(game);
}

// ── The tables ────────────────────────────────────────────────────────────────────────────────────

struct Bind {
    Action action;
    void (*effect)(GameContext&, const IconEditorWiring&);
};

constexpr std::array kCanvasBinds{
    Bind{Action::Confirm, [](GameContext& g, const IconEditorWiring&) { beginStroke(g.iconEditor); }},
    Bind{Action::Back,
         [](GameContext& g, const IconEditorWiring&) {
             std::uint8_t& shade = g.iconEditor.shade;
             shade = shade == kLightestShade ? std::uint8_t{0} : static_cast<std::uint8_t>(shade + 1);
             cue(g, SquareSfxId::TINK);
         }},
    Bind{Action::Select,
         [](GameContext& g, const IconEditorWiring&) { giveFocus(g, IconEditorFocus::SIDEBAR); }},
    Bind{Action::Start, [](GameContext& g, const IconEditorWiring&) { openMenu(g); }},
};

constexpr std::array kSidebarBinds{
    Bind{Action::Confirm,
         [](GameContext& g, const IconEditorWiring& w) {
             if (takeItem(g.iconEditor, w)) cue(g, SquareSfxId::TINK);
         }},
    Bind{Action::Back,
         [](GameContext& g, const IconEditorWiring&) { giveFocus(g, IconEditorFocus::CANVAS); }},
    Bind{Action::Select,
         [](GameContext& g, const IconEditorWiring&) { giveFocus(g, IconEditorFocus::CANVAS); }},
    Bind{Action::Start, [](GameContext& g, const IconEditorWiring&) { openMenu(g); }},
};

constexpr std::array kMenuBinds{
    Bind{Action::MenuUp, [](GameContext& g, const IconEditorWiring&) { walkMenu(g, -1); }},
    Bind{Action::MenuDown, [](GameContext& g, const IconEditorWiring&) { walkMenu(g, +1); }},
    Bind{Action::Confirm, takeMenuRow},
    Bind{Action::Start, takeMenuRow},
    Bind{Action::Back, [](GameContext& g, const IconEditorWiring&) { closeMenu(g); }},
};

// The first press the table answers is the frame's.
void dispatch(GameContext& game, const IconEditorWiring& wiring, std::span<const Bind> binds) {
    for (const Bind& bind : binds) {
        if (pressed(game, bind.action)) {
            bind.effect(game, wiring);
            return;
        }
    }
}

// The direction the key repeat fires this frame, or nothing. The first of Up, Down, Left and Right that is
// down is the one read.
std::optional<Action> repeatedDirection(GameContext& game) {
    for (const Action action :
         {Action::MenuUp, Action::MenuDown, Action::MenuLeft, Action::MenuRight}) {
        const bool isPressed = pressed(game, action);
        const bool isHeld    = held(game, action);
        if (isPressed || isHeld) {
            return keyRepeatFire(game.flow.keyRepeatTimer, isPressed, isHeld) ? std::optional{action}
                                                                              : std::nullopt;
        }
    }
    return std::nullopt;
}

// ── A frame of each side ──────────────────────────────────────────────────────────────────────────

void stepCursor(GameContext& game, Action direction) {
    IconEditorState& ui = game.iconEditor;
    int              x  = ui.cursor.x;
    int              y  = ui.cursor.y;
    switch (direction) {
        case Action::MenuUp:    --y; break;
        case Action::MenuDown:  ++y; break;
        case Action::MenuLeft:  --x; break;
        case Action::MenuRight: ++x; break;
        default: return;
    }
    if (x < 0 || y < 0 || x >= kSide || y >= kSide) {
        return;
    }
    moveCursor(ui, {.x = static_cast<std::uint8_t>(x), .y = static_cast<std::uint8_t>(y)});
    cue(game, SquareSfxId::TINK);
}

void stepSidebar(GameContext& game, const IconEditorWiring& wiring, Action direction) {
    IconEditorState& ui = game.iconEditor;
    if (direction == Action::MenuLeft || direction == Action::MenuRight) {
        if (ui.item == SidebarItem::PALETTE &&
            stepPreview(ui, wiring, direction == Action::MenuLeft ? -1 : +1)) {
            cue(game, SquareSfxId::TINK);
        }
        return;
    }
    const int next = static_cast<int>(ui.item) + (direction == Action::MenuUp ? -1 : +1);
    if (next < 0 || next >= static_cast<int>(kSidebarItemCount)) {
        return;
    }
    ui.item = static_cast<SidebarItem>(next);
    cue(game, SquareSfxId::TINK);
}

// The mouse: the cursor to the pixel it has reached, then a click on whatever is under it.
void pointerFrame(GameContext& game, const IconEditorWiring& wiring) {
    IconEditorState&    ui    = game.iconEditor;
    const PointerState& mouse = game.joypad.pointer;

    const std::optional<CanvasCell> cell =
        mouse.onScreen ? layout::cellAt(mouse.cursor.x, mouse.cursor.y) : std::nullopt;
    if (cell && cell != ui.pointerCell) {
        // Joined up only where the mouse was on the canvas a tick ago: one that left and came back starts
        // where it comes in.
        if (ui.stroking && ui.pointerCell) {
            dragCursor(ui, *cell);
        } else {
            moveCursor(ui, *cell);
        }
    }
    ui.pointerCell = cell;

    if (!mouse.clicked || !mouse.onScreen) {
        return;
    }
    if (cell) {
        ui.focus  = IconEditorFocus::CANVAS;
        ui.cursor = *cell;
        beginStroke(ui);
    } else if (const std::optional<SidebarItem> item =
                   layout::itemAt(mouse.cursor.x, mouse.cursor.y)) {
        ui.focus    = IconEditorFocus::SIDEBAR;
        ui.item     = *item;
        ui.stroking = false;
        takeItem(ui, wiring);
    }
}

// The direction is read before the table, and neither keeps the other from the frame: a press that begins a
// stroke while the cursor is moving lands where the cursor has just gone.
void drawingFrame(GameContext& game, const IconEditorWiring& wiring) {
    IconEditorState& ui = game.iconEditor;
    if (!held(game, Action::Confirm) && !game.joypad.pointer.held) {
        ui.stroking = false;
    }
    pointerFrame(game, wiring);

    const std::optional<Action> direction = repeatedDirection(game);
    if (ui.focus == IconEditorFocus::CANVAS) {
        if (direction) stepCursor(game, *direction);
        dispatch(game, wiring, kCanvasBinds);
    } else {
        if (direction) stepSidebar(game, wiring, *direction);
        dispatch(game, wiring, kSidebarBinds);
    }
}

}  // namespace

void openIconEditor(GameContext& game, const IconEditorWiring& wiring) {
    IconEditorState& ui = game.iconEditor;
    ui.reset();
    if (wiring.profile != nullptr && wiring.profile->iconEdited) {
        ui.canvas = wiring.profile->icon;
    } else if (wiring.unpaintedIcon) {
        ui.canvas = wiring.unpaintedIcon().value_or(blankProfileIcon());
    }
    ui.saved   = ui.canvas;
    ui.preview = wiring.settings != nullptr ? paletteChoiceOf(*wiring.settings, wiring.palettes)
                                            : PaletteChoice{};
    applyPreview(ui, wiring);

    game.flow.keyRepeatTimer = 0;
    game.flow.gameState      = GameState::ICON_EDITOR;
    cue(game, SquareSfxId::CHANGE_SCREEN);
    showCursor(game);
}

bool iconUnsaved(const IconEditorState& ui) noexcept { return ui.canvas != ui.saved; }

bool iconMenuRowCanAct(IconMenuRow row, const IconEditorState& ui) noexcept {
    return row == IconMenuRow::EXIT || iconUnsaved(ui);
}

void applyIconTool(ProfileIcon& icon, IconTool tool, CanvasCell at, std::uint8_t shade) {
    if (tool != IconTool::FILL) {
        pixel(icon, at.x, at.y) = tool == IconTool::ERASE ? kLightestShade : shade;
        return;
    }
    const std::uint8_t from = pixel(icon, at.x, at.y);
    if (from == shade) {
        return;
    }
    std::vector<std::pair<int, int>> reached{{at.x, at.y}};
    while (!reached.empty()) {
        const auto [x, y] = reached.back();
        reached.pop_back();
        if (x < 0 || y < 0 || x >= kSide || y >= kSide || pixel(icon, x, y) != from) {
            continue;
        }
        pixel(icon, x, y) = shade;
        reached.insert(reached.end(), {{x - 1, y}, {x + 1, y}, {x, y - 1}, {x, y + 1}});
    }
}

void iconEditor(GameContext& game, const IconEditorWiring& wiring) {
    blinkScreenCursor(game);
    if (game.iconEditor.question != IconEditorQuestion::NONE) {
        questionFrame(game);
    } else if (game.iconEditor.menuOpen) {
        dispatch(game, wiring, kMenuBinds);
    } else {
        drawingFrame(game, wiring);
    }
}

void installIconEditor(GameStateDispatcher& dispatcher, IconEditorWiring wiring) {
    dispatcher.setHandler(GameState::ICON_EDITOR, [wiring = std::move(wiring)](GameContext& g) {
        iconEditor(g, wiring);
    });
}

}  // namespace kirpich::systems
