#pragma once

// The icon library's logic: two libraries of icons - the game's own faces, `built-in`, and the icons the player
// has kept, `custom` - a selector that chooses which the grid shows, and the icon the player takes as their own.
// It draws nothing and names no drawing type - the picture is a function of the screen's state, built by
// IconLibraryScreen (screen.h beside this file).
//
// It opens from the edit profile menu's `icon library` (render/screens/profile/profile.h) and returns there, the
// menu's cursor on that row. It opens on the library that holds the profile's icon, `built-in` first, with the
// cursor on that icon; otherwise on `built-in` with the cursor on its first icon. A library with no icons opens
// with the cursor on the selector. The grid is four rows of six (layout.h beside this file), filled a row at a
// time from the left.
//
// On an icon:
//
//   Left, Right   move the cursor along its row, stopping at the row's ends and at the last icon
//   Up, Down      move it to the same place in the row above or below, when there is an icon there; Up from the
//                 top row moves it to the selector
//   A             takes the icon under the cursor
//   Start         takes it on `built-in`, and on `custom` asks whether to delete it
//   B             returns to the menu, with the profile as it was
//
// On the selector:
//
//   Left, Right   step between `built-in` and `custom`, stopping at either end
//   A, Start      change to the other library
//   Down          moves the cursor to the grid, onto the icon it was last on, when the library shows any
//   B             returns to the menu
//
// A change of library puts the grid's cursor on its first icon, and cues TINK, as every selector's change does.
//
// The icon taken becomes the profile's, saved, and the screen returns to the menu. It counts as an icon of the
// player's own (PlayerProfile::iconEdited): the profile shows it and the icon editor opens on it. One that replaces an icon the player drew is asked about first, through the shared
// yesNoQuestionFrame (systems/yes_no_question.h), unless the drawing is in one of the libraries, since then it can
// be taken again.
//
// Deleting a kept icon asks `delete icon?` through the same question, which opens on "no". "yes" takes the icon out
// of the custom library and saves it; the cursor stays on its place, onto the icon that closes up into it, or goes
// to the last icon when it was the last, or to the selector when none is left. The profile's icon is left alone,
// even when it was the one deleted. "no" and B return to the grid with the cursor where it was.
//
// The mouse puts the cursor on what it moves onto - the selector's row, or an icon - and its left button takes that
// icon, or, on the selector's row, steps the library on an arrow and changes it anywhere else. The back arrow at the
// top left (systems/back_button.h), and its right button anywhere, return to the menu as B does. Moving it cues
// nothing. It has no way to delete an icon.
//
// Input is one dispatch table for the selector and one for the grid. The screen's own state is
// GameContext::iconLibrary.

#include <functional>
#include <span>

#include "state/custom_icons.h"
#include "state/player_profile.h"
#include "systems/game_context.h"

namespace kirpich::systems {

class GameStateDispatcher;

// The profile the library writes, the write that keeps it, the two libraries it offers, and the write that keeps
// the second. `save` is handed the profile after a pick, and is also what makes the new icon the sheet the profile
// is drawn from; `saveCustomIcons` is handed the kept icons after a deletion, and is also what keeps their sheets
// in step. Any of them may be left unset: with no `profile` there is nothing to write and a pick does nothing, with
// no `builtIn` icons the built-in library is empty, and with no `custom` the custom library is empty and nothing
// can be deleted. The icons are read through the span and the pointer, so they must outlive the dispatcher.
struct IconLibraryWiring {
    PlayerProfile*                            profile = nullptr;
    std::function<void(const PlayerProfile&)> save;
    std::span<const ProfileIcon>              builtIn;  // the game's own faces, in the order shown
    CustomIcons*                              custom = nullptr;
    std::function<void(const CustomIcons&)>   saveCustomIcons;
};

// Open the library, as the header says: the state reset, the library and the cursor chosen, shown, the shared
// blink armed and the screen-change cue raised.
void openIconLibrary(GameContext& game, const IconLibraryWiring& wiring);

// One frame: blink the shared cursor, then the question while one is up, or the mouse, or the buttons.
void iconLibrary(GameContext& game, const IconLibraryWiring& wiring);

// Whether `icon` is one of `builtIn` or of `custom`, pixel for pixel; `custom` may be null. A profile's icon that
// neither holds was drawn in the icon editor and never kept.
[[nodiscard]] bool libraryHolds(std::span<const ProfileIcon> builtIn, const CustomIcons* custom,
                                const ProfileIcon& icon) noexcept;

// Install the library's one handler into the ICON_LIBRARY slot. What the wiring points at must outlive the
// dispatcher.
void installIconLibrary(GameStateDispatcher& dispatcher, IconLibraryWiring wiring);

}  // namespace kirpich::systems
