#pragma once

// The icon library's logic: a grid of icons, and the one the player takes as their own. It draws nothing and
// names no drawing type - the picture is a function of the screen's state, built by IconLibraryScreen
// (screen.h beside this file).
//
// It opens from the edit profile menu's `icon library` (render/screens/profile/profile.h) and returns there,
// the menu's cursor on that row. The grid is four rows of six (layout.h beside this file), filled a row at a
// time from the left.
//
//   Left, Right   move the cursor along its row, stopping at the row's ends and at the last icon
//   Up, Down      move it to the same place in the row above or below, when there is an icon there
//   A, Start      take the icon under the cursor
//   B             returns to the menu, with the profile as it was
//
// The icon taken becomes the profile's, saved, and the screen returns to the menu. It counts as an icon of
// the player's own (PlayerProfile::iconEdited): the profile shows it, the icon editor opens on it, and
// `reset icon` takes it back. One that replaces an icon the player drew is asked about first, through the
// shared yesNoQuestionFrame (systems/yes_no_question.h); one that replaces another of the library's is not,
// since that one can be taken again.
//
// The mouse puts the cursor on the icon it moves onto, and its left button takes that icon. The back arrow at the
// top left (systems/back_button.h), and its right button anywhere, return to the menu as B does. Moving it cues
// nothing.
//
// Input is one dispatch table. The screen's own state is GameContext::iconLibrary.

#include <functional>
#include <span>

#include "render/screens/icon_library/icon_library_state.h"
#include "state/player_profile.h"
#include "systems/game_context.h"

namespace kirpich::systems {

class GameStateDispatcher;

// The profile the library writes, the write that keeps it, and the icons it offers. `save` is handed the
// profile after a pick, and is also what makes the new icon the sheet the profile is drawn from. Any of them
// may be left unset: with no `profile` there is nothing to write and a pick does nothing, and with no
// `icons` the grid is empty. The icons are read through the span, so they must outlive the dispatcher.
struct IconLibraryWiring {
    PlayerProfile*                            profile = nullptr;
    std::function<void(const PlayerProfile&)> save;
    std::span<const ProfileIcon>              icons;  // in the order shown
};

// Open the library: the state reset, the cursor on the profile's icon when it is one of the library's and on
// the first otherwise, shown, the shared blink armed and the screen-change cue raised.
void openIconLibrary(GameContext& game, const IconLibraryWiring& wiring);

// One frame: blink the shared cursor, then the question while it is up, or the mouse, or the buttons.
void iconLibrary(GameContext& game, const IconLibraryWiring& wiring);

// Whether `icon` is one of `icons`, pixel for pixel. A profile's icon that is not one of the library's was
// drawn in the icon editor.
[[nodiscard]] bool libraryHolds(std::span<const ProfileIcon> icons, const ProfileIcon& icon) noexcept;

// Install the library's one handler into the ICON_LIBRARY slot. What the wiring points at must outlive the
// dispatcher.
void installIconLibrary(GameStateDispatcher& dispatcher, IconLibraryWiring wiring);

}  // namespace kirpich::systems
