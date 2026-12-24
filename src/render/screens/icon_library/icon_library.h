#pragma once

// The icon library's logic: two sets of icons - the game's own faces, `built-in`, and the icons the player has
// kept, `custom` - each shown on a grid a page at a time, and the icon the player takes as their own. It draws
// nothing and names no drawing type - the picture is a function of the screen's state, built by IconLibraryScreen
// (screen.h beside this file).
//
// It opens from the edit profile menu's `icon library` (render/screens/profile/profile.h) on the sets screen, its
// cursor on the set that holds the profile's icon, `built-in` first, or on `built-in` when neither does; and from
// the icon editor's import (render/screens/icon_editor/icon_editor.h) straight onto the custom grid
// (openCustomIconsAt). B from the sets screen returns to the menu, the menu's cursor on `icon library`.
//
// On the sets screen:
//
//   Up, Down      walk `built-in` and `custom`, stopping at either end
//   A, Start      open the grid of the set the cursor is on, the cursor on the profile's icon when the set holds
//                 it, else on its first icon
//   B             returns to the menu, with the profile as it was
//
// The grid is four rows of six to a page (layout.h beside this file), filled a row at a time from the left; a
// set has as many pages as its icons need, and an empty set one page of none. On an icon:
//
//   Left, Right   move the cursor along its row, stopping at the row's ends and at the last icon
//   Up            moves it to the same place in the row above; from a page's top row, onto the bottom row of the
//                 page before, and nothing on the first page
//   Down          moves it to the same place in the row below when an icon is there; from a page's bottom row,
//                 onto the next page's top row, or onto the last icon when that place on the next page is empty
//   A             takes the icon under the cursor
//   Start         takes it on `built-in`, and on `custom` asks whether to delete it
//   B             returns to the sets screen, its cursor on the set the grid showed
//
// The icon taken becomes the profile's, saved, and the screen returns to the menu. It counts as an icon of the
// player's own (PlayerProfile::iconEdited): the profile shows it and the icon editor opens on it. One that replaces
// an icon the player drew is asked about first, through the shared yesNoQuestionFrame (systems/yes_no_question.h),
// unless the drawing is in one of the sets, since then it can be taken again.
//
// Deleting a kept icon asks `delete icon?` through the same question, which opens on "no". "yes" takes the icon out
// of the custom set and saves it; the cursor stays on its place, onto the icon that closes up into it, or goes to
// the last icon when it was the last; with none left the grid is empty. The profile's icon is left alone, even when
// it was the one deleted. "no" and B return to the grid with the cursor where it was.
//
// The mouse puts the cursor on what it moves onto - a set's row, or an icon - and its left button enters that set
// or takes that icon; on a page arrow it turns the page, the cursor onto the same place on that page, or onto the
// last icon when that place is empty. The shared back arrow at the top left (systems/back_button.h), and the right
// button anywhere, go back as B does. Moving it cues nothing. It has no way to delete an icon.
//
// Input is one dispatch table for the sets screen and one for the grid. The screen's own state is
// GameContext::iconLibrary.

#include <functional>
#include <span>

#include "state/custom_icons.h"
#include "state/player_profile.h"
#include "systems/game_context.h"

namespace kirpich::systems {

class GameStateDispatcher;

// The profile the library writes, the write that keeps it, the two sets it offers, and the write that keeps the
// second. `save` is handed the profile after a pick, and is also what makes the new icon the sheet the profile
// is drawn from; `saveCustomIcons` is handed the kept icons after a deletion, and is also what keeps their sheets
// in step. Any of them may be left unset: with no `profile` there is nothing to write and a pick does nothing, with
// no `builtIn` icons the built-in set is empty, and with no `custom` the custom set is empty and nothing can be
// deleted. The icons are read through the span and the pointer, so they must outlive the dispatcher.
struct IconLibraryWiring {
    PlayerProfile*                            profile = nullptr;
    std::function<void(const PlayerProfile&)> save;
    std::span<const ProfileIcon>              builtIn;  // the game's own faces, in the order shown
    CustomIcons*                              custom = nullptr;
    std::function<void(const CustomIcons&)>   saveCustomIcons;
};

// Open the library on its sets screen, as the header says: the state reset, the set the cursor is on chosen, the
// cursor shown, the shared blink armed and the screen-change cue raised.
void openIconLibrary(GameContext& game, const IconLibraryWiring& wiring);

// Open the custom set's grid on `icon`, or on its first icon when it holds none such: the state reset, ICON_LIBRARY,
// the cursor shown, the shared blink armed and the screen-change cue raised. B from it returns to the sets screen,
// as from any grid. The icon editor's import opens it.
void openCustomIconsAt(GameContext& game, const IconLibraryWiring& wiring, const ProfileIcon& icon);

// One frame: blink the shared cursor, then the question while one is up, else the mouse, then the buttons, of the
// sets screen or the grid.
void iconLibrary(GameContext& game, const IconLibraryWiring& wiring);

// Whether `icon` is one of `builtIn` or of `custom`, pixel for pixel; `custom` may be null. A profile's icon that
// neither holds was drawn in the icon editor and never kept.
[[nodiscard]] bool libraryHolds(std::span<const ProfileIcon> builtIn, const CustomIcons* custom,
                                const ProfileIcon& icon) noexcept;

// Install the library's one handler into the ICON_LIBRARY slot. What the wiring points at must outlive the
// dispatcher.
void installIconLibrary(GameStateDispatcher& dispatcher, IconLibraryWiring wiring);

}  // namespace kirpich::systems
