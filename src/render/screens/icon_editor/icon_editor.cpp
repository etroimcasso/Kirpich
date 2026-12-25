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
#include "systems/back_button.h"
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

// `before` is what the canvas held ahead of a step that has changed it. The oldest step goes when there is no
// room for another, and whatever had been undone can no longer be redone.
void recordStep(IconEditorState& ui, const ProfileIcon& before) {
    if (ui.history.size() == kIconHistoryDepth) {
        ui.history.erase(ui.history.begin());
    }
    ui.history.push_back(before);
    ui.undone.clear();
}

// The first pixel a stroke changes makes the whole stroke one step, however many more it goes on to change.
void applyAtCursor(IconEditorState& ui) {
    const ProfileIcon before = ui.canvas;
    applyIconTool(ui.canvas, ui.tool, ui.cursor, ui.shade);
    if (!ui.strokeRecorded && ui.canvas != before) {
        recordStep(ui, before);
        ui.strokeRecorded = true;
    }
}

// The stroke that is down, if one is, ends. An eyedropper that has been used gives way to the tool it was picked up
// from.
void endStroke(IconEditorState& ui) {
    if (!ui.stroking) {
        return;
    }
    ui.stroking = false;
    if (ui.tool == IconTool::DROPPER) {
        ui.tool = ui.toolAfterDropper;
    }
}

// One step along the history: the canvas goes onto `to` and the newest of `from` takes its place, ending any
// stroke that is down. Returns whether there was one.
bool stepHistory(IconEditorState& ui, std::vector<ProfileIcon>& from, std::vector<ProfileIcon>& to) {
    if (from.empty()) {
        return false;
    }
    to.push_back(ui.canvas);
    ui.canvas = from.back();
    from.pop_back();
    endStroke(ui);
    return true;
}

bool undo(IconEditorState& ui) { return stepHistory(ui, ui.history, ui.undone); }
bool redo(IconEditorState& ui) { return stepHistory(ui, ui.undone, ui.history); }

void beginStroke(IconEditorState& ui) {
    ui.stroking       = true;
    ui.strokeRecorded = false;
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

// One stop along the walk. Returns whether there was one, which there never is while the palette is held.
bool stepPreview(IconEditorState& ui, const IconEditorWiring& wiring, int delta) {
    if (ui.paletteHeld) {
        return false;
    }
    const std::optional<PaletteChoice> next = nextPaletteChoice(ui.preview, wiring.palettes, delta);
    if (!next) {
        return false;
    }
    ui.preview = next;
    applyPreview(ui, wiring);
    return true;
}

// What A does on the sidebar's item: a tool is picked and the focus goes back to the canvas to use it, and the
// grid is shown or hidden. The palette is Left and Right's, and A does nothing on it. Returns whether anything
// happened.
bool takeItem(IconEditorState& ui) {
    if (const std::optional<IconTool> tool = toolOf(ui.item)) {
        if (*tool == IconTool::DROPPER && ui.tool != IconTool::DROPPER) {
            ui.toolAfterDropper = ui.tool;
        }
        ui.tool  = *tool;
        ui.focus = IconEditorFocus::CANVAS;
        return true;
    }
    if (ui.item == SidebarItem::GRID) {
        ui.grid = !ui.grid;
        return true;
    }
    return false;
}

// ── The menu ──────────────────────────────────────────────────────────────────────────────────────

void openMenu(GameContext& game) {
    IconEditorState& ui = game.iconEditor;
    ui.menuOpen         = true;
    endStroke(ui);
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
    game.profileScreen.editRow = EditProfileRow::ICON_EDITOR;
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

// The cursor of the page the menu shows.
IconMenuRow& currentRow(IconEditorState& ui) {
    return ui.menuPage == IconMenuPage::FIRST ? ui.menuRow : ui.libraryRow;
}

// Up or Down: to the next row that way on the same page, or nowhere at the page's end.
void walkMenu(GameContext& game, int delta) {
    IconEditorState& ui   = game.iconEditor;
    IconMenuRow&     row  = currentRow(ui);
    const int        next = static_cast<int>(row) + delta;
    if (next < 0 || next >= static_cast<int>(kIconMenuRowCount) ||
        pageOf(static_cast<IconMenuRow>(next)) != ui.menuPage) {
        return;
    }
    row = static_cast<IconMenuRow>(next);
    cue(game, SquareSfxId::TINK);
}

// Right (+1) from the first page to the second, Left (-1) back, the cursor on the row the page was left on. The
// other way on either page is an end stop.
void turnMenuPage(GameContext& game, int delta) {
    IconEditorState&   ui   = game.iconEditor;
    const IconMenuPage next = delta > 0 ? IconMenuPage::SECOND : IconMenuPage::FIRST;
    if (next == ui.menuPage) {
        return;
    }
    ui.menuPage = next;
    cue(game, SquareSfxId::CHANGE_SCREEN);
    showCursor(game);
}

// The canvas into the player's custom library, saved.
void saveToLibrary(GameContext& game, const IconEditorWiring& wiring) {
    if (wiring.customIcons == nullptr || !addCustomIcon(*wiring.customIcons, game.iconEditor.canvas)) {
        return;
    }
    if (wiring.saveCustomIcons) {
        wiring.saveCustomIcons(*wiring.customIcons);
    }
    cue(game, SquareSfxId::TINK);
}

// A file row's dialog: asked of the host, and waited on from the next frame.
void openFile(GameContext& game, const IconEditorWiring& wiring, IconFileRequest request) {
    if (!wiring.openFile) {
        return;
    }
    game.iconEditor.file =
        request.kind == IconFileKind::IMPORT ? IconFileState::IMPORTING : IconFileState::EXPORTING;
    wiring.openFile(request);
    cue(game, SquareSfxId::CHANGE_SCREEN);
}

void takeMenuRow(GameContext& game, const IconEditorWiring& wiring) {
    IconEditorState&  ui  = game.iconEditor;
    const IconMenuRow row = currentRow(ui);
    if (!iconMenuRowCanAct(row, ui, wiring.customIcons)) {
        return;
    }
    switch (row) {
        case IconMenuRow::UNDO:
            // The menu comes down, so the canvas shows what changed.
            if (undo(ui)) closeMenu(game);
            return;
        case IconMenuRow::REDO:
            if (redo(ui)) closeMenu(game);
            return;
        case IconMenuRow::CLEAR:
            ask(game, IconEditorQuestion::CLEAR);
            return;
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
        case IconMenuRow::CONTROLS:
            ui.help = IconHelp::FROM_MENU;
            cue(game, SquareSfxId::CHANGE_SCREEN);
            showCursor(game);
            return;
        case IconMenuRow::SAVE_TO_LIBRARY:
            saveToLibrary(game, wiring);
            return;
        case IconMenuRow::IMPORT:
            openFile(game, wiring, {.kind = IconFileKind::IMPORT});
            return;
        case IconMenuRow::EXPORT:
            openFile(game, wiring, {.kind = IconFileKind::EXPORT, .icon = ui.canvas});
            return;
    }
}

// The controls page. The first time, only A closes it - the left button is A - and having closed it is saved; from
// the menu any way out does, the right button among them.
void helpFrame(GameContext& game, const IconEditorWiring& wiring) {
    IconEditorState& ui        = game.iconEditor;
    const bool       firstTime = ui.help == IconHelp::FIRST_TIME;
    const PointerState& mouse  = game.joypad.pointer;
    const bool accepts = pressed(game, Action::Confirm) || (mouse.onScreen && mouse.clicked);
    const bool backs   = pressed(game, Action::Back) || pressed(game, Action::Start) ||
                       pressed(game, Action::LeaveField) || (mouse.onScreen && mouse.rightClicked);
    const bool leaves = accepts || (!firstTime && backs);
    if (!leaves) {
        return;
    }
    if (firstTime && wiring.profile != nullptr) {
        wiring.profile->iconHelpSeen = true;
        if (wiring.save) wiring.save(*wiring.profile);
    }
    ui.help                  = IconHelp::NONE;
    game.flow.keyRepeatTimer = 0;
    cue(game, SquareSfxId::CHANGE_SCREEN);
    showCursor(game);
}

// ── The file rows ─────────────────────────────────────────────────────────────────────────────────

// The dialog's answer. An import that was read raises the question where it goes; one that was not shows the
// notice. An export that was written is announced and the menu stays up. A cancelled dialog, and an export that
// failed, which the host has logged, leave the menu as it was.
void fileAnswered(GameContext& game, const IconFileAnswer& answer) {
    IconEditorState& ui        = game.iconEditor;
    const bool       importing = ui.file == IconFileState::IMPORTING;
    ui.file                    = IconFileState::NONE;
    if (answer.outcome == IconFileOutcome::CANCELLED) {
        showCursor(game);
        return;
    }
    if (!importing) {
        if (answer.outcome == IconFileOutcome::DONE) cue(game, SquareSfxId::TINK);
        showCursor(game);
        return;
    }
    ui.file            = answer.outcome == IconFileOutcome::FAILED ? IconFileState::IMPORT_FAILED
                                                                   : IconFileState::IMPORT_WHERE;
    ui.imported        = answer.outcome == IconFileOutcome::FAILED ? blankProfileIcon() : answer.icon;
    ui.importToLibrary = false;
    cue(game, SquareSfxId::CHANGE_SCREEN);
    showCursor(game);
}

// The question where an import goes comes down, and the icon read in goes with it.
void endImport(IconEditorState& ui) {
    ui.file            = IconFileState::NONE;
    ui.imported        = blankProfileIcon();
    ui.importToLibrary = false;
}

// An import answered `icon library`: kept in the custom library, and the library's custom grid opened on it, which
// leaves the editor; with no grid to open, back to the menu.
void importToLibrary(GameContext& game, const IconEditorWiring& wiring) {
    const ProfileIcon icon = game.iconEditor.imported;
    endImport(game.iconEditor);
    if (wiring.customIcons != nullptr && addCustomIcon(*wiring.customIcons, icon) && wiring.saveCustomIcons) {
        wiring.saveCustomIcons(*wiring.customIcons);
    }
    if (wiring.openCustomIconsAt) {
        wiring.openCustomIconsAt(game, icon);
        return;
    }
    cue(game, SquareSfxId::CHANGE_SCREEN);
    showCursor(game);
}

// An import answered `icon editor`: the canvas, as a step, keeping nothing, the menu coming down so the canvas
// shows it.
void importToEditor(GameContext& game) {
    IconEditorState&  ui   = game.iconEditor;
    const ProfileIcon icon = ui.imported;
    endImport(ui);
    if (icon != ui.canvas) {
        recordStep(ui, ui.canvas);
        ui.canvas = icon;
    }
    closeMenu(game);
}

// The import to where the question's cursor is, `importToLibrary` saying which.
void takeImport(GameContext& game, const IconEditorWiring& wiring) {
    if (game.iconEditor.importToLibrary) {
        importToLibrary(game, wiring);
    } else {
        importToEditor(game);
    }
}

// The question where an icon read in goes. `icon editor` makes it the canvas, as a step, and keeps nothing, the
// menu coming down so the canvas shows it; `icon library` leaves the editor for the library. Either asks first
// while the canvas is not saved. Going back returns to the menu with nothing imported.
void importWhereFrame(GameContext& game, const IconEditorWiring& wiring) {
    IconEditorState&          ui     = game.iconEditor;
    const StackedChoiceResult result = stackedChoiceFrame(game, ui.importToLibrary);
    switch (result) {
        case StackedChoiceResult::ASKING:
            return;
        case StackedChoiceResult::UPPER:
        case StackedChoiceResult::LOWER:
            if (iconUnsaved(ui)) {
                ask(game, IconEditorQuestion::IMPORT);
            } else {
                takeImport(game, wiring);
            }
            return;
        case StackedChoiceResult::BACK:
            endImport(ui);
            cue(game, SquareSfxId::CHANGE_SCREEN);
            showCursor(game);
            return;
    }
}

// While a dialog is up: no press is read, and the host is asked for the answer.
void fileWaitFrame(GameContext& game, const IconEditorWiring& wiring) {
    if (!wiring.pollFile) {
        return;
    }
    if (const std::optional<IconFileAnswer> answer = wiring.pollFile()) {
        fileAnswered(game, *answer);
    }
}

// The notice that the file could not be read is an acknowledgment, so every way out is the same one: back to the
// menu, its cursor on `import icon`.
void importNoticeFrame(GameContext& game) {
    const PointerState& mouse  = game.joypad.pointer;
    const bool          leaves = pressed(game, Action::Confirm) || pressed(game, Action::Back) ||
                        pressed(game, Action::Start) || pressed(game, Action::LeaveField) ||
                        (mouse.onScreen && (mouse.clicked || mouse.rightClicked));
    if (!leaves) {
        return;
    }
    IconEditorState& ui      = game.iconEditor;
    ui.file                  = IconFileState::NONE;
    ui.menuPage              = IconMenuPage::SECOND;
    ui.libraryRow            = IconMenuRow::IMPORT;
    game.flow.keyRepeatTimer = 0;
    cue(game, SquareSfxId::CHANGE_SCREEN);
    showCursor(game);
}

// A question's frame. "yes" to CLEAR empties the canvas and brings the menu down, to REVERT puts back the icon last
// saved, to EXIT leaves the editor, and to IMPORT takes the import where it was answered to go; "no" and B return to
// where the question was asked from - the menu, or, for IMPORT, the question where the import goes.
void questionFrame(GameContext& game, const IconEditorWiring& wiring) {
    IconEditorState&     ui     = game.iconEditor;
    const QuestionResult result = yesNoQuestionFrame(game, ui.answerYes);
    if (result == QuestionResult::ASKING) {
        return;
    }
    if (result == QuestionResult::YES) {
        if (ui.question == IconEditorQuestion::CLEAR) {
            recordStep(ui, ui.canvas);
            ui.canvas   = blankProfileIcon();
            // The menu comes down with the question, so the canvas shows what was cleared.
            ui.question = IconEditorQuestion::NONE;
            closeYesNoQuestion(game, ui.answerYes);
            closeMenu(game);
            return;
        } else if (ui.question == IconEditorQuestion::REVERT) {
            recordStep(ui, ui.canvas);
            ui.canvas = ui.saved;
        } else if (ui.question == IconEditorQuestion::IMPORT) {
            ui.question = IconEditorQuestion::NONE;
            closeYesNoQuestion(game, ui.answerYes);
            takeImport(game, wiring);
            return;
        } else {
            leave(game);
        }
    }
    ui.question = IconEditorQuestion::NONE;
    closeYesNoQuestion(game, ui.answerYes);
}

// ── The focus ─────────────────────────────────────────────────────────────────────────────────────

void giveFocus(GameContext& game, IconEditorFocus focus) {
    endStroke(game.iconEditor);
    game.iconEditor.focus    = focus;
    game.flow.keyRepeatTimer = 0;
    cue(game, SquareSfxId::TINK);
    showCursor(game);
}

// The cursor's shade to the next lighter, from the lightest to transparent, and from transparent to the darkest.
void turnShade(IconEditorState& ui) {
    ui.shade = ui.shade >= kTransparentPixel ? std::uint8_t{0} : static_cast<std::uint8_t>(ui.shade + 1);
}

// ── The tables ────────────────────────────────────────────────────────────────────────────────────

struct Bind {
    Action action;
    void (*effect)(GameContext&, const IconEditorWiring&);
};

// The shoulders, on either side: a step that way, announced when there is one.
void undoStep(GameContext& game, const IconEditorWiring&) {
    if (undo(game.iconEditor)) cue(game, SquareSfxId::TINK);
}

void redoStep(GameContext& game, const IconEditorWiring&) {
    if (redo(game.iconEditor)) cue(game, SquareSfxId::TINK);
}

constexpr std::array kCanvasBinds{
    Bind{Action::Confirm, [](GameContext& g, const IconEditorWiring&) { beginStroke(g.iconEditor); }},
    Bind{Action::Back,
         [](GameContext& g, const IconEditorWiring&) {
             turnShade(g.iconEditor);
             cue(g, SquareSfxId::TINK);
         }},
    Bind{Action::Select,
         [](GameContext& g, const IconEditorWiring&) { giveFocus(g, IconEditorFocus::SIDEBAR); }},
    Bind{Action::Start, [](GameContext& g, const IconEditorWiring&) { openMenu(g); }},
    Bind{Action::LeaveField, [](GameContext& g, const IconEditorWiring&) { openMenu(g); }},
    Bind{Action::Undo, undoStep},
    Bind{Action::Redo, redoStep},
};

constexpr std::array kSidebarBinds{
    Bind{Action::Confirm,
         [](GameContext& g, const IconEditorWiring&) {
             if (!takeItem(g.iconEditor)) return;
             cue(g, SquareSfxId::TINK);
             showCursor(g);
         }},
    Bind{Action::Back,
         [](GameContext& g, const IconEditorWiring&) { giveFocus(g, IconEditorFocus::CANVAS); }},
    Bind{Action::Select,
         [](GameContext& g, const IconEditorWiring&) { giveFocus(g, IconEditorFocus::CANVAS); }},
    Bind{Action::Start, [](GameContext& g, const IconEditorWiring&) { openMenu(g); }},
    Bind{Action::LeaveField, [](GameContext& g, const IconEditorWiring&) { openMenu(g); }},
    Bind{Action::Undo, undoStep},
    Bind{Action::Redo, redoStep},
};

constexpr std::array kMenuBinds{
    Bind{Action::MenuUp, [](GameContext& g, const IconEditorWiring&) { walkMenu(g, -1); }},
    Bind{Action::MenuDown, [](GameContext& g, const IconEditorWiring&) { walkMenu(g, +1); }},
    Bind{Action::MenuLeft, [](GameContext& g, const IconEditorWiring&) { turnMenuPage(g, -1); }},
    Bind{Action::MenuRight, [](GameContext& g, const IconEditorWiring&) { turnMenuPage(g, +1); }},
    Bind{Action::Confirm, takeMenuRow},
    Bind{Action::Start, takeMenuRow},
    Bind{Action::Back, [](GameContext& g, const IconEditorWiring&) { closeMenu(g); }},
    Bind{Action::LeaveField, [](GameContext& g, const IconEditorWiring&) { closeMenu(g); }},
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
    showCursor(game);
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

// What moving the mouse does. With a stroke down it draws, and the focus stays where it is. Otherwise the focus
// goes to what the mouse is over, its cursor with it and shown at once; over the heading's end of the sidebar's
// column nothing changes.
void followMouse(GameContext& game, std::optional<CanvasCell> from, retropp::Vec2i at) {
    IconEditorState&                ui   = game.iconEditor;
    const std::optional<CanvasCell> cell = layout::cellAt(at.x, at.y);
    if (ui.stroking) {
        // Joined up only where the mouse was on the canvas a tick ago: one that left and came back starts where
        // it comes in.
        if (cell && from) {
            dragCursor(ui, *cell);
        } else if (cell) {
            moveCursor(ui, *cell);
        }
    } else if (const std::optional<SidebarItem> item = layout::itemAt(at.x, at.y)) {
        ui.focus = IconEditorFocus::SIDEBAR;
        ui.item  = *item;
    } else if (at.x < layout::kSidebarX) {
        ui.focus = IconEditorFocus::CANVAS;
        if (cell) moveCursor(ui, *cell);
    } else {
        return;
    }
    showCursor(game);
}

// The mouse: what moving it does, then its buttons.
void pointerFrame(GameContext& game, const IconEditorWiring& wiring) {
    IconEditorState&                    ui    = game.iconEditor;
    const PointerState&                 mouse = game.joypad.pointer;
    const std::optional<retropp::Vec2i> last  = ui.pointer;

    ui.pointer = mouse.onScreen ? std::optional{mouse.cursor} : std::nullopt;
    if (!ui.pointer) {
        return;
    }
    if (mouse.moved) {
        followMouse(game, last ? layout::cellAt(last->x, last->y) : std::nullopt, *ui.pointer);
    }
    if (mouse.rightClicked) {
        if (layout::itemAt(ui.pointer->x, ui.pointer->y) == SidebarItem::PALETTE) {
            stepPreview(ui, wiring, -1);
        } else {
            turnShade(ui);
        }
    }
    if (!mouse.clicked) {
        return;
    }
    if (const std::optional<CanvasCell> cell = layout::cellAt(ui.pointer->x, ui.pointer->y)) {
        ui.focus  = IconEditorFocus::CANVAS;
        ui.cursor = *cell;
        beginStroke(ui);
    } else if (const std::optional<SidebarItem> item = layout::itemAt(ui.pointer->x, ui.pointer->y)) {
        endStroke(ui);
        ui.focus = IconEditorFocus::SIDEBAR;
        ui.item  = *item;
        // A click is A, but for the palette: the mouse has no Left and Right, so its two buttons step it.
        if (*item == SidebarItem::PALETTE) {
            stepPreview(ui, wiring, +1);
        } else {
            takeItem(ui);
        }
    } else if (const std::optional<HeaderButton> button =
                   layout::headerButtonAt(ui.pointer->x, ui.pointer->y)) {
        switch (*button) {
            case HeaderButton::MENU: openMenu(game); return;
            case HeaderButton::UNDO: undo(ui); return;
            case HeaderButton::REDO: redo(ui); return;
        }
    }
}

// The menu's frame: the mouse puts the cursor on the row it moves onto, its left button takes the row under it or
// turns the page on the page arrow, and the back arrow, or the right button anywhere, closes it. Then the table.
void menuFrame(GameContext& game, const IconEditorWiring& wiring) {
    IconEditorState& ui = game.iconEditor;
    if (const PointerState& mouse = game.joypad.pointer; mouse.onScreen) {
        const std::optional<IconMenuRow> row = layout::menuRowAt(mouse.cursor.x, mouse.cursor.y, ui.menuPage);
        if (row && (mouse.moved || mouse.clicked)) {
            currentRow(ui) = *row;
            showCursor(game);
        }
        if (mouse.clicked && row) {
            takeMenuRow(game, wiring);
            return;
        }
        if (mouseGoesBack(mouse)) {
            closeMenu(game);
            return;
        }
        if (mouse.clicked && layout::menuPageArrowAt(mouse.cursor.x, mouse.cursor.y, ui.menuPage)) {
            turnMenuPage(game, ui.menuPage == IconMenuPage::FIRST ? +1 : -1);
            return;
        }
    }
    dispatch(game, wiring, kMenuBinds);
}

// The direction is read before the table, and neither keeps the other from the frame: a press that begins a
// stroke while the cursor is moving lands where the cursor has just gone.
void drawingFrame(GameContext& game, const IconEditorWiring& wiring) {
    IconEditorState& ui = game.iconEditor;
    if (!held(game, Action::Confirm) && !game.joypad.pointer.held) {
        endStroke(ui);
    }
    pointerFrame(game, wiring);
    if (ui.menuOpen) {
        return;  // the mouse has just opened it, and it has the next frame's presses
    }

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
    ui.paletteHeld = wiring.settings != nullptr && paletteLocked(*wiring.settings);
    ui.preview     = ui.paletteHeld ? PaletteChoice{.value = render::kDmgGreenRampIndex}
                     : wiring.settings != nullptr
                         ? paletteChoiceOf(*wiring.settings, wiring.palettes)
                         : PaletteChoice{};
    applyPreview(ui, wiring);
    if (wiring.profile != nullptr && !wiring.profile->iconHelpSeen) {
        ui.help = IconHelp::FIRST_TIME;
    }
    ui.mouseHere = mouseHereOnOpening(game.joypad.pointer);

    game.flow.keyRepeatTimer = 0;
    game.flow.gameState      = GameState::ICON_EDITOR;
    cue(game, SquareSfxId::CHANGE_SCREEN);
    showCursor(game);
}

bool iconUnsaved(const IconEditorState& ui) noexcept { return ui.canvas != ui.saved; }

bool iconMenuRowCanAct(IconMenuRow row, const IconEditorState& ui, const CustomIcons* custom) noexcept {
    switch (row) {
        case IconMenuRow::UNDO:
            return !ui.history.empty();
        case IconMenuRow::REDO:
            return !ui.undone.empty();
        case IconMenuRow::CLEAR:
            return ui.canvas != blankProfileIcon();
        case IconMenuRow::SAVE:
        case IconMenuRow::REVERT:
            return iconUnsaved(ui);
        case IconMenuRow::EXIT:
        case IconMenuRow::CONTROLS:
            break;
        case IconMenuRow::SAVE_TO_LIBRARY:
            return custom != nullptr && ui.canvas != blankProfileIcon() && !customIconsHold(*custom, ui.canvas);
        case IconMenuRow::IMPORT:
        case IconMenuRow::EXPORT:
            break;
    }
    return true;
}

void applyIconTool(ProfileIcon& icon, IconTool tool, CanvasCell at, std::uint8_t& shade) {
    if (tool == IconTool::PENCIL) {
        pixel(icon, at.x, at.y) = shade;
        return;
    }
    if (tool == IconTool::DROPPER) {
        shade = pixel(icon, at.x, at.y);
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
    game.iconEditor.mouseHere = mouseHereNow(game.iconEditor.mouseHere, game.joypad.pointer);
    if (game.iconEditor.help != IconHelp::NONE) {
        helpFrame(game, wiring);
    } else if (game.iconEditor.question != IconEditorQuestion::NONE) {
        questionFrame(game, wiring);
    } else if (game.iconEditor.file == IconFileState::IMPORT_FAILED) {
        importNoticeFrame(game);
    } else if (game.iconEditor.file == IconFileState::IMPORT_WHERE) {
        importWhereFrame(game, wiring);
    } else if (game.iconEditor.file != IconFileState::NONE) {
        fileWaitFrame(game, wiring);
    } else if (game.iconEditor.menuOpen) {
        menuFrame(game, wiring);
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
