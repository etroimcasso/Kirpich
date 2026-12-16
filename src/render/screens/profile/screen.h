#pragma once

// The profile screens, as the layers they are.
//
// Two layers: the backdrop (Backdrop) and the content, which is the picture for the state the game is
// in.
//
//   PROFILE       The `profile` heading; under it the player's icon (ProfileIcon), Mario's face
//                 (MarioFace) while they have saved none, or a question mark (QuestionMark) while they
//                 have set no username, whatever icon they have; `username` and the player's name, or
//                 `player` while they have none; `all-time`, centered and underlined, over `score`,
//                 `achievements` and `play time`; and `edit profile` with the cursor before it.
//   EDIT_PROFILE  The `edit profile` heading over `username`, `user icon` and `exit`, then the heading `tools`
//                 over `reset icon`, dimmed while there is no icon to reset, with the cursor before the row it
//                 is on. While it asks to reset the icon, the shared YesNoQuestion (`profile-question`) instead. While the name screen is up, the `username` title over the
//                 name's eight places instead, an underscore in each empty one, the picked place
//                 blinking with an arrow over and under it (TextField,
//                 render/components/text_field.h).
//
// A label stands at the left and its value ends at the right of the same line, as the statistics pages
// draw theirs. The score and the count are decimal, and the play time reads as the statistics pages'
// durations do (formatDuration, systems/stats.h). Everything draws through the palette `ramp`; laid out
// in pixels by layout.h beside this file.

#include <cstdint>

#include <kirpich/game_state.h>

#include "render/icon_sheet.h"
#include "render/screens/profile/profile_state.h"
#include "render/tile_atlas.h"
#include "render/types.h"
#include "state/player_profile.h"
#include "systems/profile_figures.h"

namespace kirpich::render {

// Whether `state` is one of the two that draw through ProfileScreen: PROFILE and EDIT_PROFILE.
[[nodiscard]] bool profileScreenShown(kirpich::GameState state) noexcept;

// The screen for `state` and the screens' state `ui`. `player` is the player's profile and `figures`
// their three figures (profileFigures); `ownIcon` is their icon's uploaded sheet, which the host keeps equal
// to the profile's; `blinkOn` is the shared cursor's blink.
[[nodiscard]] Layers ProfileScreen(const kirpich::ProfileScreenState& ui, kirpich::GameState state,
                                   const kirpich::PlayerProfile&           player,
                                   const kirpich::systems::ProfileFigures& figures,
                                   const IconSheet& ownIcon, bool blinkOn,
                                   const TileAtlas& atlas, std::uint8_t ramp);

}  // namespace kirpich::render
