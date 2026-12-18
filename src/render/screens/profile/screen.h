#pragma once

// The profile screens, as the layers they are.
//
// Two layers: the backdrop (Backdrop) and the content, which is the picture for the state the game is
// in.
//
//   PROFILE            The `profile` heading; under it the subject's icon (ProfileIcon), the face of the
//                      role they take (RoleFace) while they have none of their own, or a question mark
//                      (QuestionMark) while they have set no username, whatever icon they have; `username`
//                      and their name, or `player` while they have none; the page's word, centered and
//                      underlined, with an arrow either side where another page lies; the page's four
//                      figures; and, on the player's own profile, `edit profile` with the cursor before it.
//                      The back arrow (BackButton) is at the top left while the mouse is here.
//
//                      single player  `rounds`, `score`, `lines`, `tetrises`, of the three game types
//                      all-time       `score`, `achievements`, `play time`, `won-lost`
//                      multiplayer    `matches`, `won`, `lost`, `rounds`, of two-player play
//
//                      Another player's profile is the same screen without `edit profile` and its cursor,
//                      and while they hide their one-player figures it has no single player page.
//   EDIT_PROFILE       The `edit profile` heading over `username`, then the heading `user icon` over
//                      `icon editor`, `icon library` and `reset icon`, the last dimmed while there is no
//                      icon to reset, then `hide my 1p stats` and on the line under it its value, `off` or
//                      `on`, with an arrow on the side it can step to (Arrow), in the columns the game options
//                      screen puts a rule's, then `exit`, with the cursor before the row it is on, and the back
//                      arrow as the profile has it. While it asks to reset the icon, the shared
//                      YesNoQuestion (`profile-question`) instead.
//   USERNAME_REQUIRED  The notice: its two sentences, centered (NoticeLines), over the presses that answer
//                      it. It has no heading and no cursor.
//
// While the name screen is up, EDIT_PROFILE and USERNAME_REQUIRED both draw it instead: the `username`
// title over the name's eight places, an underscore in each empty one, the picked place blinking with an
// arrow over and under it (TextField, render/components/text_field.h), and the back arrow as the profile has it.
//
// A label stands at the left and its value ends at the right of the same line, as the statistics pages
// draw theirs. The score and the count are decimal, and the play time reads as the statistics pages'
// durations do (formatDuration, systems/stats.h). Everything draws through the palette `ramp`; laid out
// in pixels by layout.h beside this file.

#include <cstdint>

#include <kirpich/game_state.h>

#include <optional>

#include <kirpich/serial_role.h>

#include "render/icon_sheet.h"
#include "render/screens/profile/profile_state.h"
#include "render/tile_atlas.h"
#include "render/types.h"
#include "state/player_profile.h"

namespace kirpich::render {

// Whose profile the screen shows: their name, their icon and the sheet it is uploaded to, their figures, whether
// it is the player's own - which has `edit profile` - whether their one-player figures are shown, and the role
// whose face stands in for an icon they have not drawn.
struct ProfileSubject {
    std::optional<kirpich::Username> name{};
    bool                             iconEdited = false;
    const IconSheet&                 icon;
    kirpich::ProfileFigures          figures{};
    bool                             editable          = false;
    bool                             singlePlayerShown = true;
    kirpich::SerialRole              role              = kirpich::SerialRole::MASTER;
};

// The player's own profile: editable, every page shown, Mario's face for an undrawn icon. `ownIcon` is their
// icon's uploaded sheet, which the host keeps equal to the profile's; `figures` are profileFigures.
[[nodiscard]] ProfileSubject ownProfileSubject(const kirpich::PlayerProfile&  player,
                                               const kirpich::ProfileFigures& figures,
                                               const IconSheet&                ownIcon) noexcept;

// Another player's profile as it crossed the link: not editable, its Single Player page there only while they
// show those figures, and the face of `role`, the role they take, for an undrawn icon. `sheet` is their icon's.
[[nodiscard]] ProfileSubject subjectOf(const kirpich::LinkedProfile& other, const IconSheet& sheet,
                                       kirpich::SerialRole role) noexcept;

// Whether `state` is one of the three that draw through ProfileScreen: PROFILE, EDIT_PROFILE and
// USERNAME_REQUIRED.
[[nodiscard]] bool profileScreenShown(kirpich::GameState state) noexcept;

// The screen for `state` and the screens' state `ui`, showing `subject`; `hideSinglePlayerStats` is the player's
// setting (Settings::hideSinglePlayerStats), for the edit profile menu's row; `blinkOn` is the shared cursor's
// blink. The edit profile menu, the notice and the name screen are the player's own, and read the subject's icon
// flag alone.
[[nodiscard]] Layers ProfileScreen(const kirpich::ProfileScreenState& ui, kirpich::GameState state,
                                   const ProfileSubject& subject, bool hideSinglePlayerStats, bool blinkOn,
                                   const TileAtlas& atlas, std::uint8_t ramp);

}  // namespace kirpich::render
