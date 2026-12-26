#pragma once

// Which picture the game is drawn into, and what shares it.
//
// There are two pictures. The Game Boy's is 160 x 144 and holds every one-player screen. Two-player
// play is drawn into a wider one, 256 x 144 (render/picture.h), from the connection menu to the title
// that ends it: the Game Boy's own screen, and beside it the side the opponent's field is drawn on. A
// round is drawn at the left, beside that side; every other two-player screen stands alone and is
// centered, so the window keeps one size from two-player Start to the title.
//
// The game state names the handler the NEXT tick runs, so it is not always the screen that is up. A
// state whose handler has not run yet still shows the screen of the state before it, and the functions
// here answer for what is on screen: the round is up from the tick that drew it to the tick that draws
// over it.
//
// Nothing here draws. The host reads these once a tick and once a frame (src/main.cpp).

#include <cstdint>

#include "systems/game_context.h"

namespace kirpich::systems {

enum class Picture : std::uint8_t {
    GAME_BOY,    // 160 x 144
    TWO_PLAYER,  // 256 x 144
};

// The picture the game is drawn into. TWO_PLAYER from the connection menu - or the notice two-player Start
// shows in its place while no username is set - to the title screen: the connect screens, Host Room's page
// among them; the profile screens, the player's own and another player's; a room's lobby and the Room menu,
// whatever it was opened over; the setup, match and result screens; the end-of-match screen and a room's Room
// Updates, tie-breaker screen and choice screen; a seated player watching a room's match (SPECTATING); and the
// dropped-link notice and the notice a removed player sees. In the two game-over states it is TWO_PLAYER while
// the round is a two-player one, and under the settings screen, or any screen it opens, while they are over a
// paused two-player round or a match being watched. GAME_BOY otherwise: the title screen whatever its cursor is
// on, the first launch's question, and every one-player screen.
[[nodiscard]] Picture pictureFor(const GameContext& game) noexcept;

// Whether a two-player round's own screen is the one up - the field, the panel and the gauge - and so
// whether the opponent's field is drawn beside it. True from the tick that draws the round's screen
// until the tick that draws the result screen, the game-over curtain and the final board's hold
// included. The settings screen over a paused round is centered from the tick that opens it.
// While this copy watches a room's match it is what the screen it last held says (ScreenFrame::roundOnScreen):
// the master's round stands at the left, as the master's own does, and the winner's victory screen is centered;
// the settings opened over a watched match are centered.
[[nodiscard]] bool twoPlayerRoundOnScreen(const GameContext& game) noexcept;

// Whether a two-player match is the screen that is up: the music and height screens, the countdown, the round's
// states, the game-over states while the round is a two-player one, and the result screens. Not the
// end-of-match screen that follows them, and not the settings screen over a pause.
[[nodiscard]] bool twoPlayerMatchOnScreen(const GameContext& game) noexcept;

// Whether the settings screen, or any screen it opens, is over a paused two-player round, which is
// still there to come back to when they close. ScreenUiState::settingsOpen alone does not say so: the
// settings open from the title screen too.
[[nodiscard]] bool settingsOverTwoPlayerRound(const GameContext& game) noexcept;

// Whether the Room menu, or another player's profile opened from it, is over the host's paused round
// (RoomMenuState::returnTo is TWO_PLAYER_GAME), which is still there to come back to when they close. The round
// is centered under it, as under the settings screen.
[[nodiscard]] bool roomMenuOverTwoPlayerRound(const GameContext& game) noexcept;

// Whether this copy hosts a room and is in a two-player round of it - the copy whose pause shows the room hint
// (render/two_player_pause.h) and on whose paused round Select opens the Room menu (handleStartSelect).
[[nodiscard]] bool hostsRoomRound(const GameContext& game) noexcept;

// Whether the settings screen, or any screen it opens, is over a room's match this copy watches
// (SPECTATING), which is there to come back to when they close.
[[nodiscard]] bool settingsOverSpectating(const GameContext& game) noexcept;

}  // namespace kirpich::systems
