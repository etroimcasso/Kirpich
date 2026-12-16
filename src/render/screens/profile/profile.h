#pragma once

// The profile screens' logic: the player's profile, and the menu that edits it. They draw nothing and
// name no drawing type - the picture is a function of the screens' state, the profile and its figures,
// built by ProfileScreen (screen.h beside this file).
//
// They open from the connection menu's `profile` row (render/screens/connect/connect.h), and a player
// who has written and drawn nothing has a profile all the same, with no username set.
//
//   PROFILE       Shows the icon, the username and the three figures. `edit profile` is its one row, so
//                 the cursor stands on it and nothing moves it: A or Start opens the edit profile menu,
//                 and B returns to the connection menu with the cursor on `profile`.
//   EDIT_PROFILE  The menu: `username`, `user icon` and `exit`, and under the heading `tools`,
//                 `reset icon`. Up and Down walk it, stopping at either end. A or Start on `username` raises the name screen, on `user icon` opens the icon
//                 editor, which returns here, on `exit` returns to the profile, and on `reset icon`
//                 asks, through the shared yesNoQuestionFrame (systems/yes_no_question.h), and then puts the
//                 icon back to undrawn, so the profile shows Mario's face again and the editor opens on it. B
//                 returns to the profile from any row.
//
// The name screen is a mode of EDIT_PROFILE (ProfileScreenState::naming). It is one text field
// (systems/text_field.h) of eight places on kNameWheel, walked TextFieldEntry::IN_ORDER, so the pad
// writes it as it does a top-score name and the keyboard types into it. It opens holding the username.
// Finishing the field - Start from any place, or A on the eighth - makes what is written the username
// and saves the profile; backing out of it leaves the username as it was. Both return to the menu with
// the cursor on `username`. Finishing eight spaces leaves no username set (usernameFrom).
//
// Input is one dispatch table per mode, so what a button does is data a reader sees in one place; the
// name screen's is its field's. The screens' own state is GameContext::profileScreen.

#include <functional>

#include "render/screens/profile/profile_state.h"
#include "state/player_profile.h"
#include "systems/game_context.h"

namespace kirpich::systems {

class GameStateDispatcher;

// The profile the screens read and write, and the write that keeps it: `save` is handed the profile
// after every change these screens make. `openIconEditor` is what `user icon` opens, the cue and the
// change of state included (openIconEditor, render/screens/icon_editor/icon_editor.h). Any of them may be
// left unset, and an unset member reads as nothing having happened: with no `profile` the name screen opens
// empty and finishing it changes nothing, and with no `openIconEditor` the row does nothing.
struct ProfileWiring {
    PlayerProfile*                            profile = nullptr;
    std::function<void(const PlayerProfile&)> save;
    std::function<void(GameContext&)>         openIconEditor;
};

// Whether the player has an icon of their own to reset. `reset icon` is an end stop without one, and its row is
// dimmed: both ask this.
[[nodiscard]] bool iconCanReset(const PlayerProfile& profile) noexcept;

// Open the Profile screen: the screens' state reset, the cursor shown and the shared blink armed. It
// writes no background map and no object buffer, and cues nothing.
void openProfile(GameContext& game);

// Whether the name screen is up in the state `game` is in. It is the profile screens' part of
// textFieldFocused (systems/text_input.h), which the host asks.
[[nodiscard]] bool profileNaming(const GameContext& game) noexcept;

// One frame of each state: blink the shared cursor, then read the frame's presses as the comment at the
// top of this file says.
void profileScreen(GameContext& game, const ProfileWiring& wiring);
void editProfile(GameContext& game, const ProfileWiring& wiring);

// Install the two handlers into the PROFILE and EDIT_PROFILE slots. `wiring.profile` must outlive the
// dispatcher.
void installProfileScreens(GameStateDispatcher& dispatcher, ProfileWiring wiring);

}  // namespace kirpich::systems
