#include "systems/picture.h"

#include <kirpich/game_state.h>

namespace kirpich::systems {

bool settingsOverTwoPlayerRound(const GameContext& game) noexcept {
    return game.screens.settingsOpen && game.screens.settingsReturn == GameState::TWO_PLAYER_GAME;
}

bool roomMenuOverTwoPlayerRound(const GameContext& game) noexcept {
    const bool overRound = game.roomScreen.menu.returnTo == GameState::TWO_PLAYER_GAME;
    switch (game.flow.gameState) {
        case GameState::ROOM_MENU: return overRound;
        case GameState::PROFILE:   return overRound && game.profileScreen.viewingSeat.has_value();
        default:                   return false;
    }
}

bool hostsRoomRound(const GameContext& game) noexcept {
    return game.room.inRoom && game.room.hosting && game.multiplayer.isMultiplayer;
}

bool settingsOverSpectating(const GameContext& game) noexcept {
    return game.screens.settingsOpen && game.screens.settingsReturn == GameState::SPECTATING;
}

Picture pictureFor(const GameContext& game) noexcept {
    switch (game.flow.gameState) {
        // Two-player Start leaves the title for the connection menu, or for the notice that asks a player with no
        // username for one first; from there to the title screen every two-player screen is in this picture.
        case GameState::CONNECT_MENU:
        case GameState::CONNECT_DIRECT:
        case GameState::CONNECT_SEARCH:
        case GameState::HOST_SETUP:
        case GameState::HOST_ROOM_SETUP:
        case GameState::HOST_WAITING:
        case GameState::GAME_RULES:
        case GameState::HOST_APPROVAL:
        case GameState::JOIN_WAITING:
        case GameState::JOIN_CONFIRM:
        case GameState::USERNAME_REQUIRED:
        case GameState::PROFILE:
        case GameState::EDIT_PROFILE:
        case GameState::ICON_EDITOR:
        case GameState::ICON_LIBRARY:
        case GameState::ROOM_LOBBY:
        case GameState::ROOM_MENU:
        case GameState::INIT_2P_MUSIC_SELECTION:
        case GameState::SELECT_2P_MUSIC:
        case GameState::INIT_2P_DIFFICULTY:
        case GameState::SELECT_2P_HEIGHT:
        case GameState::GET_READY:
        case GameState::INIT_2P_GAME:
        case GameState::INIT_2P_GAME_2:
        case GameState::PREPARE_GARBAGE:
        case GameState::TWO_PLAYER_GAME:
        case GameState::TWO_PLAYER_END_JINGLE:
        case GameState::INIT_2P_VICTORY:
        case GameState::INIT_2P_DEFEAT:
        case GameState::INIT_2P_GAME_3:
        case GameState::TWO_PLAYER_VICTORY:
        case GameState::TWO_PLAYER_DEFEAT:
        case GameState::LINK_DROPPED:
        case GameState::REMOVED_BY_HOST:
        // The end-of-match screen, Room Updates and the room's end follow the result screens in their picture.
        case GameState::ROOM_RESULT:
        case GameState::ROOM_UPDATES:
        case GameState::ROOM_TIE_BREAK:
        case GameState::ROOM_CHOICE:
        // A watcher sees the match in the picture its players do.
        case GameState::SPECTATING:
            return Picture::TWO_PLAYER;
        case GameState::INIT_GAME_OVER:
        case GameState::GAME_OVER_CURTAIN:
            return game.multiplayer.isMultiplayer ? Picture::TWO_PLAYER : Picture::GAME_BOY;
        default:
            return settingsOverTwoPlayerRound(game) || settingsOverSpectating(game) ? Picture::TWO_PLAYER
                                                                                     : Picture::GAME_BOY;
    }
}

bool twoPlayerMatchOnScreen(const GameContext& game) noexcept {
    switch (game.flow.gameState) {
        case GameState::INIT_2P_MUSIC_SELECTION:
        case GameState::SELECT_2P_MUSIC:
        case GameState::INIT_2P_DIFFICULTY:
        case GameState::SELECT_2P_HEIGHT:
        case GameState::INIT_2P_GAME:
        case GameState::GET_READY:
        case GameState::INIT_2P_GAME_2:
        case GameState::PREPARE_GARBAGE:
        case GameState::TWO_PLAYER_GAME:
        case GameState::TWO_PLAYER_END_JINGLE:
        case GameState::INIT_2P_VICTORY:
        case GameState::INIT_2P_DEFEAT:
        case GameState::INIT_2P_GAME_3:
        case GameState::TWO_PLAYER_VICTORY:
        case GameState::TWO_PLAYER_DEFEAT:
            return true;
        case GameState::INIT_GAME_OVER:
        case GameState::GAME_OVER_CURTAIN:
            return game.multiplayer.isMultiplayer;
        default:
            return false;
    }
}

bool twoPlayerRoundOnScreen(const GameContext& game) noexcept {
    switch (game.flow.gameState) {
        // INIT_2P_GAME is not here: until its handler has drawn the round, the height screen is up.
        case GameState::GET_READY:
        case GameState::INIT_2P_GAME_2:
        case GameState::PREPARE_GARBAGE:
        case GameState::TWO_PLAYER_GAME:
        case GameState::TWO_PLAYER_END_JINGLE:
        // The final board holds under these two until the result screen is drawn over it.
        case GameState::INIT_2P_VICTORY:
        case GameState::INIT_2P_DEFEAT:
            return true;
        case GameState::INIT_GAME_OVER:
        case GameState::GAME_OVER_CURTAIN:
            return game.multiplayer.isMultiplayer;
        // A watcher's picture is laid out as the master's screen it shows is.
        case GameState::SPECTATING:
            return game.room.watched.screen.roundOnScreen;
        default:
            return false;
    }
}

}  // namespace kirpich::systems
