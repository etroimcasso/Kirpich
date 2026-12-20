#pragma once

// The watched match (SPECTATING): a room's match as a seated player who does not play it sees it, as the layers
// it is.
//
// It is drawn from what this copy holds of the match (RoomState::watched): the newest screen a player sent and
// the challenger's newest field. A watcher sees two things of a match: the round, and at its end the winner's
// victory screen. A copy goes to this screen only once one of them has reached it (watchedMatchShown,
// systems/spectate.h).
//
// The round (ScreenFrame::roundOnScreen) is the round's two-player picture, the master's screen at the left and
// the challenger's field beside it, as the master sees it:
//
//   `watched-screen`   the master's relayed map (WatchedScreen, render/watched.h), on the background's depth
//   `opponent-field`   the challenger's field in its frame beside the screen (OpponentField,
//                      render/opponent_field.h)
//   `watched-objects`  on the sprites' depth: the master's relayed objects (WatchedObjects), the challenger's
//                      falling piece (OpponentPiece), and these:
//
//     the master's own icon in the face box (`watched-master`), for a master who has an icon of their own; a
//     master who has none has the face the round draws among the relayed objects
//     the challenger's portrait where the next piece is shown (`watched-challenger`): their picture as a card
//     shows it (PlayerPicture, render/components/player_card.h), centered in the next-piece box, whose four
//     relayed preview objects are left out
//     the glasses (`watched-glasses-left`, `watched-glasses-right`) centered in the bar's blank strip, in the
//     ramp's lightest shade, while the strip shows the backdrop's own cells; a relayed PAUSE there takes their
//     place
//     the countdown inside both fields (FieldCountdown, render/screens/get_ready/screen.h) while the master
//     counts down to the round
//
// The winner's victory screen (ScreenFrame::celebration) stands alone, which the host program centers: the
// winner's relayed map on `watched-screen`, and on `watched-objects` its relayed objects with, over them, what the
// winner's own copy draws there (render/two_player_names.h) - the two usernames (ResultNames), the icons in the
// stamps' boxes (ResultIcons), the tallies past four (ResultTallies), and the big winner's icon with its
// shoulders, raised hands and arms (WinnerIcon, WinnerShoulders, WinnerRaisedHands, WinnerRaisedArms), the
// cartridge's head and hands they stand for left out (winnerHeadObjects, winnerHandObjects). Those are drawn from
// the room's two seats and the winner's role, tallies and pose as its screen carries them.
//
// The match's master is the room's first seat and the challenger its second (systems/room/room.h). Everything
// draws through the palette `ramp`; the places are in layout.h beside this file.

#include <cstdint>
#include <span>

#include <kirpich/game_state.h>

#include "render/icon_library.h"
#include "render/icon_sheet.h"
#include "render/tile_atlas.h"
#include "render/types.h"
#include "state/game_rules.h"
#include "state/room_state.h"

namespace kirpich::render {

// Whether `state` is the one SpectateScreen draws: SPECTATING.
[[nodiscard]] bool spectateShown(kirpich::GameState state) noexcept;

// The watched match's layers, from the room `room`. `rules` are the match's (GameFlowState::twoPlayerRules), which
// the victory screen's names and tallies read; `roomIcons` holds each seat's uploaded icon, by seat; `library`
// says whether the winner's icon wears the big winner's shoulders (iconWearsShoulders, render/icon_library.h);
// `tick` must increment once per simulation tick, as the object buffer's sprites take it (composeSprites,
// render/sprites.h).
[[nodiscard]] Layers SpectateScreen(const kirpich::RoomState& room, const kirpich::GameRules& rules,
                                    std::span<const IconSheet> roomIcons, const IconLibrary& library,
                                    std::uint16_t tick, const TileAtlas& atlas, std::uint8_t ramp);

}  // namespace kirpich::render
