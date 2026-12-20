#pragma once

// The profile screens' logic: the player's profile, the menu that edits it, and the notice that two-player
// play needs a username. They draw nothing and name no drawing type - the picture is a function of the
// screens' state, the profile and its figures, built by ProfileScreen (screen.h beside this file).
//
// The profile opens from the connection menu's `profile` row (render/screens/connect/connect.h), and a
// player who has written and drawn nothing has a profile all the same, with no username set. Another player's
// profile opens from a room's Room menu (openProfileOf), the same screen without `edit profile`. The notice
// opens from two-player Start on the title screen while that is so (systems/title_screens.h).
//
//   PROFILE            Shows the icon, the username and a page of figures: Single Player, All-Time - which it
//                      opens on - or Multiplayer (ProfileScreenState::page). Left and Right step the page,
//                      with TINK, stopping at the first and the last, as a click on the arrow either side of
//                      the page's word does. `edit profile` is its one row, so the cursor stands on it and
//                      nothing moves it: A or Start opens the edit profile menu, as the mouse's left button
//                      on it does, and B returns to the connection menu with the cursor on `profile`, as a
//                      click on the back arrow at the top left (systems/back_button.h) and the right button
//                      anywhere do. Another player's profile has no `edit profile` and so no cursor: A and
//                      Start do nothing, and B, the back arrow and the right button return to the Room menu;
//                      its pages are the ones that player shows (LinkedProfile::singlePlayerShown).
//   EDIT_PROFILE      The menu: `username`; `icon editor`, `icon library` and `reset icon` under the
//                      heading `user icon`; `hide my 1p stats`, with its value, off or on, on the line under
//                      it; and `exit`. Up and Down walk the rows, stopping at either end.
//                      A or Start on `username` raises the name screen; on `icon editor` and
//                      `icon library` opens the screen of that name, each of which returns here; on
//                      `reset icon` asks, through the shared yesNoQuestionFrame
//                      (systems/yes_no_question.h), and then puts the icon back to undrawn, so the profile
//                      shows Mario's face and the editor opens on it; on `hide my 1p stats` gives the
//                      setting its other value (Settings::hideSinglePlayerStats), where Left turns it off and
//                      Right on, each a change of the settings through ProfileWiring::settings
//                      (changeSettings, systems/settings_screen.h) cueing TINK; and on `exit` returns to the
//                      profile, as B does from any row. The mouse puts the cursor on the row it moves onto -
//                      the setting's value is its row's - its left button chooses that row, as A does, and a
//                      click on the back arrow and the right button anywhere return to the profile. Moving
//                      it cues nothing.
//   USERNAME_REQUIRED  The notice that a username is required. A or Start raises the name screen, as the mouse's
//                      left button anywhere but on `b back` does; B returns to the title screen, as the left
//                      button on `b back` and the right button anywhere do (requiredBackAt, layout.h).
//
// The name screen is a mode of EDIT_PROFILE and of USERNAME_REQUIRED (ProfileScreenState::naming). It is the
// shared name screen (systems/name_entry.h), titled `username`: a field of eight places with `confirm` and `cancel`
// under it. It opens holding the username, the cursor on the field's row. Confirming makes what is written the
// username and saves the profile; cancelling leaves the username as it was. Confirming eight spaces leaves no
// username set (usernameFrom).
//
// Where it goes next is the state's. From EDIT_PROFILE both ways out return to the menu with the cursor on
// `username`. From USERNAME_REQUIRED a confirmed username opens the connection menu, and eight spaces or
// cancelling returns to the notice.
//
// Input is one dispatch table per mode, so what a button does is data a reader sees in one place; the profile
// and the menu read the mouse ahead of theirs, and the name screen's input is the shared screen's. The screens' own
// state is GameContext::profileScreen.

#include <functional>

#include "render/screens/profile/profile_state.h"
#include "state/player_profile.h"
#include "systems/game_context.h"
#include "systems/settings_screen.h"  // SettingsWiring

namespace kirpich::systems {

class GameStateDispatcher;

// The profile the screens read and write, and the write that keeps it: `save` is handed the profile
// after every change these screens make. `openIconEditor` and `openIconLibrary` are what `icon editor` and
// `icon library` open, the cue and the change of state included (openIconEditor,
// render/screens/icon_editor/icon_editor.h; openIconLibrary, render/screens/icon_library/icon_library.h).
// `settings` is what `hide my 1p stats` changes. Any of them may be left unset, and an unset member reads as
// nothing having happened: with no `profile` the name screen opens empty and finishing it changes nothing, a row
// with nothing to open does nothing, and with no settings behind `settings` the setting does not change.
struct ProfileWiring {
    PlayerProfile*                            profile = nullptr;
    std::function<void(const PlayerProfile&)> save;
    std::function<void(GameContext&)>         openIconEditor;
    std::function<void(GameContext&)>         openIconLibrary;
    SettingsWiring                            settings{};
};

// Whether the player has an icon of their own to reset (PlayerProfile::iconEdited). `reset icon` is an end stop without one, and its row is
// dimmed: both ask this.
[[nodiscard]] bool iconCanReset(bool iconEdited) noexcept;

// Open the Profile screen: the screens' state reset, the cursor shown and the shared blink armed. It
// writes no background map and no object buffer, and cues nothing.
void openProfile(GameContext& game);

// Open another player's profile: the Profile screen for the room's player in seat `seat`, opened from the Room
// menu (render/screens/room/room_screens.h) - the screens' state reset, the page All-Time, the cursor shown, the
// shared blink armed and the screen-change cue raised. It has no `edit profile`: A and Start do nothing, and a click
// on the row's place does nothing. Left and Right step the pages that player shows. B, the back arrow and the right
// button return to the Room menu's cards, the menu's cursor where it was; and so does the frame on which the room
// has something for the menu (roomEventWaiting) or that player's seat is no longer held.
void openProfileOf(GameContext& game, std::uint8_t seat);

// Open the notice that a username is required: the screens' state reset, the cursor shown, the shared blink
// armed and the screen-change cue raised. Two-player Start calls it while no username is set.
void openUsernameRequired(GameContext& game);

// Whether the name screen is up in the state `game` is in, with its field entered. It is the profile screens' part
// of textFieldFocused (systems/text_input.h), which the host asks.
[[nodiscard]] bool profileNaming(const GameContext& game) noexcept;

// One frame of each state: blink the shared cursor, then read the frame's presses as the comment at the
// top of this file says.
void profileScreen(GameContext& game, const ProfileWiring& wiring);
void editProfile(GameContext& game, const ProfileWiring& wiring);
void usernameRequired(GameContext& game, const ProfileWiring& wiring);

// Install the three handlers into the PROFILE, EDIT_PROFILE and USERNAME_REQUIRED slots. `wiring.profile`
// must outlive the dispatcher.
void installProfileScreens(GameStateDispatcher& dispatcher, ProfileWiring wiring);

}  // namespace kirpich::systems
