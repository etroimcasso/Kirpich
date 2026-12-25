#pragma once

// The icon editor's logic: a canvas the player draws their icon on, the sidebar of tools beside it, and the
// Start menu that takes steps back, saves it, keeps it in the icon library, and imports and exports it as a
// picture file. It draws nothing and names no
// drawing type - the picture is a function of the screen's state, built by IconEditorScreen (screen.h beside this
// file).
//
// It opens from the edit profile menu's `icon editor` and returns there. The canvas starts as the player's
// icon, or as Mario's face when they have none of their own. Nothing drawn reaches the profile until it is saved.
//
// The canvas has the focus first:
//
//   Up, Down, Left, Right   move the cursor a pixel, on the key repeat, stopping at the edges
//   A                       applies the tool at the cursor; held, at every pixel the cursor moves to
//   B                       turns the cursor's shade to the next lighter, from the lightest to transparent,
//                           and from transparent to the darkest
//   Select                  gives the focus to the sidebar
//   Start, Escape           open the menu
//
// The eyedropper is for one use: when the press that used it is let go, the tool in use before it is back.
//
// The sidebar's items are the pencil, the eyedropper, the fill, the palette the canvas is shown under and the
// pixel grid:
//
//   Up, Down                walk the five, on the key repeat, stopping at either end
//   A                       picks the tool and gives the focus back to the canvas, or shows or hides the grid;
//                           nothing on the palette
//   Left, Right             on the palette, step it back and on along the game's palette walk
//                           (systems/palette_walk.h), on the key repeat, stopping at either end
//   Select, B               give the focus back to the canvas
//   Start, Escape           open the menu
//
// On either side a controller's left shoulder undoes a step and its right shoulder redoes one, without the menu.
//
// The palette is the canvas's alone: stepping it changes no setting and nothing else on the screen. The grid is
// drawn over the canvas and is no part of the icon; it is off each time the editor opens.
//
// While the DMG look draws its tint the palette is locked, as the Palette screen's is (paletteLocked,
// state/settings.h): the canvas is shown in the handheld's green, and Left, Right and either button on the palette
// change nothing and cue nothing.
//
// The mouse shares the two sides' cursors, and the focus follows it: moving it onto a sidebar item gives the
// sidebar the focus with its cursor on that item, and moving it anywhere left of the sidebar gives the canvas the
// focus, with the cursor on the pixel under it. Only a move does this, so whichever of the mouse and the pad moved
// last has the cursor. The left button is A on what is under it, and dragging it over the canvas draws; a stroke
// keeps the focus until it ends. The right button turns the shade, as B does on the canvas, wherever the mouse is.
// Over the palette the two buttons step it instead, the left on and the right back. The mouse cues nothing, but for
// opening the menu.
//
// The heading's line has three buttons for it: the menu at the left, drawn only while the mouse is over the picture,
// and over the sidebar an arrow that undoes a step and one that redoes it.
//
// On the menu the mouse puts the cursor on the row it moves onto and its left button takes the row under it, and a
// click on the page arrow turns the page; the shared back arrow (systems/back_button.h) in the menu button's place,
// and the right button anywhere, close it. On the controls page the left button is A and the right is B.
//
// A stroke begins only with a press on the canvas. A button or the mouse already down when the cursor reaches
// the canvas draws nothing until it is pressed there.
//
// The menu takes the screen, on two pages. The first holds `undo`, `redo` and `clear` under the heading `edit`,
// `save`, `revert` and `exit` under `file`, and `controls` under `help`, with an arrow after the editor's heading
// that points to the second. The second holds `save to library`, `import icon` and `export icon` under `library`,
// with an arrow before the heading that points back. Each page keeps its own cursor, and the menu opens on the page
// and the row it was left on, the first time on `undo`. Up and Down walk the page's rows, stopping at either end;
// Right turns from the first page to the second and Left back, with the screen-change cue; A or Start takes the
// row; B and Escape return to the canvas.
//
//   undo     takes back the last step and returns to the canvas, which shows it. A step is a whole stroke, a fill,
//            a clear, a revert or an import; up to kIconHistoryDepth of them can be taken back.
//   redo     puts back the last step undone, and returns to the canvas. Drawing after an undo leaves nothing to
//            redo.
//   clear    makes every pixel of the canvas transparent, asking first, and returns to the canvas, which shows it.
//   save     makes the canvas the player's icon and saves the profile. The menu stays up.
//   revert   puts back the icon last saved, or what the editor opened on, asking first. The menu stays up.
//   exit     returns to the edit profile menu, asking first while the canvas is not saved.
//
//   controls shows the controls page, which lists what every button does. A, B, Start or Escape returns to the menu.
//
//   save to library   keeps the canvas in the player's custom library (state/custom_icons.h), which the icon library
//                     offers under `custom`. The menu stays up.
//   import icon       opens the platform's dialog for a file to read. A 16 x 16 PNG (assets/icon_file.h) raises the
//                     question IMPORT ICON / IMPORT WHERE?, its answers `icon editor` over `icon library`, opening on
//                     `icon editor` (StackedChoiceQuestion, systems/yes_no_question.h): `icon editor` makes it the
//                     canvas as a step `undo` takes back, keeping nothing, with the menu down so the canvas shows
//                     it - one the same as the canvas is no step; `icon library` keeps it in the custom library, as
//                     `save to library` keeps the canvas, and opens the icon library's custom grid on it, which
//                     leaves the editor. While the canvas is not saved either answer asks first, IMPORT ICON / YOUR
//                     ICON IS / NOT SAVED, and "no" or B returns to the question where the import goes, on the answer
//                     chosen; B or the right button there returns to the menu with nothing imported. A file that holds no icon the game can
//                     read shows the notice COULD NOT READ / THAT ICON beside the warning icon, and A, B, Start,
//                     Escape, the left button or the right button returns to the menu, its cursor on `import icon`.
//   export icon       opens the platform's dialog for a file to write, and writes the canvas there as a 16 x 16 PNG,
//                     with `.png` on the end of a name typed without it. The menu stays up. A file that cannot be
//                     written is logged and nothing is shown.
//
// While either dialog is up the editor takes no press and no click, and the menu stays as it is under the
// platform's window. Closing the dialog without choosing a file returns to the menu as it was.
//
// The editor opens on that page until the player has closed it once (PlayerProfile::iconHelpSeen). That first time only A
// closes it, by the pad, the keyboard or the mouse's left button, onto the canvas, and the profile is saved so that it is not shown again.
//
// A save is no step and leaves the steps alone, so one before it can be undone; so is keeping the canvas in the
// library. A row with nothing to do - `undo` and `redo` with no step that way, `clear` with every pixel already
// transparent, `save` and `revert` with nothing unsaved, `save to library` with the canvas blank, already kept or
// - is drawn dimmed, and a press on it does nothing. The questions are the shared yesNoQuestionFrame (systems/yes_no_question.h), which the
// pad, the keyboard and the mouse all answer: "no" and B return to the menu with nothing changed.
//
// Input is one dispatch table per mode, so what a button does is data a reader sees in one place. The
// screen's own state is GameContext::iconEditor.

#include <cstdint>
#include <functional>
#include <optional>

#include "render/palettes.h"  // ShadeRamp
#include "render/screens/icon_editor/icon_editor_state.h"
#include "state/custom_icons.h"
#include "state/custom_palettes.h"
#include "state/player_profile.h"
#include "state/settings.h"
#include "systems/game_context.h"

namespace kirpich::systems {

class GameStateDispatcher;

// What a file row asks of the host: a dialog for a file to read, or for a file to write with the canvas as it
// stands.
enum class IconFileKind : std::uint8_t { IMPORT, EXPORT };

struct IconFileRequest {
    IconFileKind kind = IconFileKind::IMPORT;
    ProfileIcon  icon = blankProfileIcon();  // EXPORT: what to write

    friend bool operator==(const IconFileRequest&, const IconFileRequest&) = default;
};

// How the host answers it, once the dialog has ended and the file has been read or written: DONE, CANCELLED when
// the dialog was closed without a file, or FAILED when the dialog could not be shown or the file could not be read
// or written.
enum class IconFileOutcome : std::uint8_t { DONE, CANCELLED, FAILED };

struct IconFileAnswer {
    IconFileOutcome outcome = IconFileOutcome::CANCELLED;
    ProfileIcon     icon    = blankProfileIcon();  // an IMPORT that is DONE: what was read

    friend bool operator==(const IconFileAnswer&, const IconFileAnswer&) = default;
};

// What the editor reads and writes outside its own state. Any member may be left unset, and an unset member
// reads as nothing there: with no `profile` the canvas opens as `unpaintedIcon` says and `save` does nothing;
// with no `unpaintedIcon`, or when it answers nothing, a player with no saved icon starts on a blank canvas;
// with no `settings` the canvas starts under the first palette; with no `palettes` the walk is the built-in
// palettes alone; with no `applyPreview` the canvas's colors never change; with no `customIcons`
// `save to library` is dimmed and does nothing, and an import answered `icon library` is kept nowhere; with no
// `openCustomIconsAt` that answer returns to the menu; with no `openFile` neither file row does anything; and with
// no `pollFile` a dialog's wait ends only by leaving the editor, so a host that sets one sets both. What the pointers
// name must outlive the dispatcher.
struct IconEditorWiring {
    PlayerProfile*                              profile = nullptr;
    std::function<void(const PlayerProfile&)>   save;           // handed the profile after every change to it
    std::function<std::optional<ProfileIcon>()> unpaintedIcon;  // the canvas for a player with no saved icon
    const Settings*                             settings = nullptr;
    const CustomPalettes*                       palettes = nullptr;
    std::function<void(const render::ShadeRamp&)> applyPreview;  // the canvas takes these four colors
    CustomIcons*                                customIcons = nullptr;  // the icons the player keeps
    std::function<void(const CustomIcons&)>     saveCustomIcons;        // handed them after every icon kept
    std::function<void(const IconFileRequest&)> openFile;  // opens the platform's dialog for a file row
    std::function<std::optional<IconFileAnswer>()> pollFile;  // the dialog's answer, once, when there is one
    std::function<void(GameContext&, const ProfileIcon&)> openCustomIconsAt;  // the icon library's custom grid on it
};

// Open the editor: its state reset, the canvas filled, the palette it is shown under set to the player's own,
// or to the handheld's green while the DMG look draws its tint, and handed to `applyPreview`, the cursor shown and the shared blink armed, with the screen-change cue.
void openIconEditor(GameContext& game, const IconEditorWiring& wiring);

// Whether what is on the canvas differs from what was last saved. The menu's rows, its questions and the
// heading's asterisk all ask this, and so does `import where?` before either of its answers.
[[nodiscard]] bool iconUnsaved(const IconEditorState& ui) noexcept;

// Whether a menu row would do anything: `undo` and `redo` while there is a step that way, `clear` while a pixel of
// the canvas is not transparent, `save` and `revert` while the canvas is not saved, `exit` and `controls` always,
// `save to library` while `custom` is given and the canvas is not blank and not held, and `import icon` and
// `export icon` always. The menu's press and its dimmed words both ask this.
[[nodiscard]] bool iconMenuRowCanAct(IconMenuRow row, const IconEditorState& ui,
                                     const CustomIcons* custom = nullptr) noexcept;

// Apply `tool` at one pixel of `icon`. The pencil and the fill lay `shade` down; the eyedropper takes the pixel's
// shade into it and changes nothing on the icon. The fill takes the pixels
// joined to `at` side to side and top to bottom, never corner to corner, and changes nothing where the pixel is
// already `shade`.
void applyIconTool(ProfileIcon& icon, IconTool tool, CanvasCell at, std::uint8_t& shade);

// One frame: blink the shared cursor, then the controls page's frame while it is up, else the question's while one
// is up, else the import notice's while it is up, else the question where an import goes while it is up, else the
// wait on a file row's dialog - which reads no press and asks `pollFile` for the answer - while one is up, else the
// menu's while it is up, else the mouse and then the
// buttons of the side that has the focus.
void iconEditor(GameContext& game, const IconEditorWiring& wiring);

// Install the editor's one handler into the ICON_EDITOR slot. What the wiring points at must outlive the
// dispatcher.
void installIconEditor(GameStateDispatcher& dispatcher, IconEditorWiring wiring);

}  // namespace kirpich::systems
