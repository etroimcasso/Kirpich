#pragma once

// The icon editor's logic: a canvas the player draws their icon on, the sidebar of tools beside it, and the
// Start menu that saves it. It draws nothing and names no drawing type - the picture is a function of the
// screen's state, built by IconEditorScreen (screen.h beside this file).
//
// It opens from the edit profile menu's `user icon` and returns there. The canvas starts as the player's
// icon, or as Mario's face when they have saved none. Nothing drawn reaches the profile until it is saved.
//
// The canvas has the focus first:
//
//   Up, Down, Left, Right   move the cursor a pixel, on the key repeat, stopping at the edges
//   A                       applies the tool at the cursor; held, at every pixel the cursor moves to
//   B                       turns the cursor's shade to the next lighter, and from the lightest to the darkest
//   Select                  gives the focus to the sidebar
//   Start                   opens the menu
//
// The sidebar's items are the pencil, the eraser, the fill, the palette the canvas is shown under and the pixel
// grid:
//
//   Up, Down                walk the five, on the key repeat, stopping at either end
//   A                       picks the tool, steps the palette on one, or shows or hides the grid
//   Left, Right             on the palette, step it back and on along the game's palette walk
//                           (systems/palette_walk.h), on the key repeat, stopping at either end
//   Select, B               give the focus back to the canvas
//   Start                   opens the menu
//
// The palette is the canvas's alone: stepping it changes no setting and nothing else on the screen. The grid is
// drawn over the canvas and is no part of the icon; it is off each time the editor opens.
//
// The mouse shares the canvas's cursor. The cursor goes to the pixel under the mouse when that pixel changes,
// so whichever of the mouse and the pad moved last places it. A click on the canvas gives it the focus and is
// A there, and dragging draws; a click on a sidebar item gives the sidebar the focus and is A on that item.
// The mouse cues nothing.
//
// A stroke begins only with a press on the canvas. A button or the mouse already down when the cursor reaches
// the canvas draws nothing until it is pressed there.
//
// The menu takes the screen: `save`, `revert` and `exit`. Up and Down walk it, stopping at either end; A or
// Start takes the row; B returns to the canvas.
//
//   save     makes the canvas the player's icon and saves the profile. The menu stays up.
//   revert   puts back the icon last saved, or what the editor opened on, asking first. The menu stays up.
//   exit     returns to the edit profile menu, asking first while the canvas is not saved.
//
// With nothing unsaved, `save` and `revert` have nothing to do and are end stops. The questions are the
// shared yesNoQuestionFrame (systems/yes_no_question.h): "no" and B return to the menu with nothing changed.
//
// Input is one dispatch table per mode, so what a button does is data a reader sees in one place. The
// screen's own state is GameContext::iconEditor.

#include <cstdint>
#include <functional>
#include <optional>

#include "render/palettes.h"  // ShadeRamp
#include "render/screens/icon_editor/icon_editor_state.h"
#include "state/custom_palettes.h"
#include "state/player_profile.h"
#include "state/settings.h"
#include "systems/game_context.h"

namespace kirpich::systems {

class GameStateDispatcher;

// What the editor reads and writes outside its own state. Any member may be left unset, and an unset member
// reads as nothing there: with no `profile` the canvas opens as `unpaintedIcon` says and `save` does nothing;
// with no `unpaintedIcon`, or when it answers nothing, a player with no saved icon starts on a blank canvas;
// with no `settings` the canvas starts under the first palette; with no `palettes` the walk is the built-in
// palettes alone; and with no `applyPreview` the canvas's colors never change.
struct IconEditorWiring {
    PlayerProfile*                              profile = nullptr;
    std::function<void(const PlayerProfile&)>   save;           // handed the profile once the icon is in it
    std::function<std::optional<ProfileIcon>()> unpaintedIcon;  // the canvas for a player with no saved icon
    const Settings*                             settings = nullptr;
    const CustomPalettes*                       palettes = nullptr;
    std::function<void(const render::ShadeRamp&)> applyPreview;  // the canvas takes these four colors
};

// Open the editor: its state reset, the canvas filled, the palette it is shown under set to the player's own
// and handed to `applyPreview`, the cursor shown and the shared blink armed, with the screen-change cue.
void openIconEditor(GameContext& game, const IconEditorWiring& wiring);

// Whether what is on the canvas differs from what was last saved. The menu's rows, its questions and the
// heading's asterisk all ask this.
[[nodiscard]] bool iconUnsaved(const IconEditorState& ui) noexcept;

// Whether a menu row would do anything: `save` and `revert` while the canvas is not saved, `exit` always. The
// menu's press and its dimmed words both ask this.
[[nodiscard]] bool iconMenuRowCanAct(IconMenuRow row, const IconEditorState& ui) noexcept;

// Apply `tool` at one pixel of `icon`, with `shade` for the tools that lay one down. The fill takes the pixels
// joined to `at` side to side and top to bottom, never corner to corner, and changes nothing where the pixel is
// already `shade`.
void applyIconTool(ProfileIcon& icon, IconTool tool, CanvasCell at, std::uint8_t shade);

// One frame: blink the shared cursor, then the question's frame while one is up, else the menu's while it is
// up, else the mouse and then the buttons of the side that has the focus.
void iconEditor(GameContext& game, const IconEditorWiring& wiring);

// Install the editor's one handler into the ICON_EDITOR slot. What the wiring points at must outlive the
// dispatcher.
void installIconEditor(GameStateDispatcher& dispatcher, IconEditorWiring wiring);

}  // namespace kirpich::systems
