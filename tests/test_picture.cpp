// Which picture the game is drawn into, and where a screen is placed in it - behavioral tests over
// src/systems/picture.h and src/render/picture.h.
//
// Device-free: the first is a pure read of the game aggregate, and the second moves a frame of plain
// values. The wider picture is the port's own, so every asserted value comes from its stated contract
// rather than from tetris.asm.

#include <gtest/gtest.h>

#include <array>

#include <retropp/draw_state.h>
#include <retropp/viewport.h>

#include <kirpich/game_state.h>

#include "render/picture.h"
#include "systems/game_context.h"
#include "systems/picture.h"
#include "systems/settings_screen.h"  // openSettings

namespace {

using kirpich::GameState;
using kirpich::render::kTwoPlayerPicture;
using kirpich::systems::GameContext;
using kirpich::systems::Picture;
using kirpich::systems::pictureFor;
using kirpich::systems::settingsOverTwoPlayerRound;
using kirpich::systems::twoPlayerRoundOnScreen;
using retropp::ViewportResolution;

GameContext at(GameState state, bool isMultiplayer = true) {
    GameContext game;
    game.flow.gameState            = state;
    game.multiplayer.isMultiplayer = isMultiplayer;
    return game;
}

// The settings screen, or one it opens, over whatever `from` is.
GameContext settingsOver(GameState from, GameState showing) {
    GameContext game            = at(showing);
    game.screens.settingsOpen   = true;
    game.screens.settingsReturn = from;
    return game;
}

constexpr std::array kEveryTwoPlayerState{
    GameState::INIT_2P_MUSIC_SELECTION, GameState::SELECT_2P_MUSIC,
    GameState::INIT_2P_DIFFICULTY,      GameState::SELECT_2P_HEIGHT,
    GameState::GET_READY,
    GameState::INIT_2P_GAME,            GameState::INIT_2P_GAME_2,
    GameState::PREPARE_GARBAGE,         GameState::TWO_PLAYER_GAME,
    GameState::TWO_PLAYER_END_JINGLE,   GameState::INIT_2P_VICTORY,
    GameState::INIT_2P_DEFEAT,          GameState::INIT_2P_GAME_3,
    GameState::TWO_PLAYER_VICTORY,      GameState::TWO_PLAYER_DEFEAT,
    GameState::LINK_DROPPED,            GameState::REMOVED_BY_HOST,
};

constexpr std::array kSettingsScreens{
    GameState::SETTINGS,         GameState::RESET_CONFIRM,    GameState::DISPLAY_SETTINGS,
    GameState::DMG_SCREEN,       GameState::PALETTE_SETTINGS, GameState::PALETTE_EDITOR,
    GameState::CONTROLS_SETTINGS,
};

// A frame as the host builds one: a sprite layer with a region of its own, and a region on the frame.
retropp::FrameDrawState someFrame() {
    const auto box = [](const char* key, float x) {
        return retropp::Region{
            .key   = key,
            .shape = retropp::ShapePoints{.points = {{x, 0.0f}, {x + 8.0f, 0.0f}, {x + 8.0f, 8.0f}}}};
    };
    retropp::FrameDrawState frame;
    frame.layers.push_back(retropp::DrawLayer{.key     = "content",
                                              .z       = 1,
                                              .size    = ViewportResolution::GameBoy.size(),
                                              .scroll  = {.x = 4, .y = 2},
                                              .content = retropp::SpriteContent{},
                                              .regions = {box("layer-region", 10.0f)}});
    frame.regions.push_back(box("frame-region", 20.0f));
    return frame;
}

}  // namespace

// ── Which picture ─────────────────────────────────────────────────────────────────────────────────

TEST(Picture, EveryTwoPlayerStateTakesTheWiderPicture) {
    for (const GameState state : kEveryTwoPlayerState) {
        EXPECT_EQ(pictureFor(at(state)), Picture::TWO_PLAYER) << static_cast<int>(state);
    }
}

// A room's result screen, its Room Updates page, its tie-breaker screen and its choice screen follow the result
// screens into the wide picture.
TEST(Picture, ARoomsEndOfMatchScreensTakeTheWiderPicture) {
    EXPECT_EQ(pictureFor(at(GameState::ROOM_RESULT)), Picture::TWO_PLAYER);
    EXPECT_EQ(pictureFor(at(GameState::ROOM_UPDATES)), Picture::TWO_PLAYER);
    EXPECT_EQ(pictureFor(at(GameState::ROOM_TIE_BREAK)), Picture::TWO_PLAYER);
    EXPECT_EQ(pictureFor(at(GameState::ROOM_CHOICE)), Picture::TWO_PLAYER);
}

// The Room menu, and any profile, take the wide picture, centered, whatever the menu was opened over - the lobby,
// the watched match or the host's round - and the player's own profile with them.
TEST(Picture, TheRoomMenuAndAnyProfileTakeTheWiderPicture) {
    for (const GameState from : {GameState::ROOM_LOBBY, GameState::SPECTATING, GameState::TWO_PLAYER_GAME}) {
        GameContext menu              = at(GameState::ROOM_MENU);
        menu.roomScreen.menu.returnTo = from;
        EXPECT_EQ(pictureFor(menu), Picture::TWO_PLAYER) << static_cast<int>(from);
        EXPECT_FALSE(twoPlayerRoundOnScreen(menu)) << "centered, " << static_cast<int>(from);

        GameContext profile               = at(GameState::PROFILE);
        profile.roomScreen.menu.returnTo  = from;
        profile.profileScreen.viewingSeat = 1;
        EXPECT_EQ(pictureFor(profile), Picture::TWO_PLAYER) << static_cast<int>(from);
        EXPECT_FALSE(twoPlayerRoundOnScreen(profile)) << "centered, " << static_cast<int>(from);
        profile.profileScreen.viewingSeat.reset();
        EXPECT_EQ(pictureFor(profile), Picture::TWO_PLAYER) << "the player's own, " << static_cast<int>(from);
    }
}

// Over the host's paused round the menu, and another player's profile opened from it, take the wide picture,
// centered, as the settings over the round do; they are what roomMenuOverTwoPlayerRound answers, and nothing else is.
TEST(Picture, TheRoomMenuOverTheHostsRoundTakesTheWiderPicture) {
    GameContext menu              = at(GameState::ROOM_MENU);
    menu.roomScreen.menu.returnTo = GameState::TWO_PLAYER_GAME;
    EXPECT_EQ(pictureFor(menu), Picture::TWO_PLAYER);
    EXPECT_FALSE(twoPlayerRoundOnScreen(menu)) << "centered";
    EXPECT_TRUE(kirpich::systems::roomMenuOverTwoPlayerRound(menu));

    GameContext profile               = at(GameState::PROFILE);
    profile.roomScreen.menu.returnTo  = GameState::TWO_PLAYER_GAME;
    profile.profileScreen.viewingSeat = 1;
    EXPECT_EQ(pictureFor(profile), Picture::TWO_PLAYER);
    EXPECT_FALSE(twoPlayerRoundOnScreen(profile)) << "centered";
    EXPECT_TRUE(kirpich::systems::roomMenuOverTwoPlayerRound(profile));
    profile.profileScreen.viewingSeat.reset();
    EXPECT_EQ(pictureFor(profile), Picture::TWO_PLAYER) << "the player's own";
    EXPECT_FALSE(kirpich::systems::roomMenuOverTwoPlayerRound(profile));

    for (const GameState from : {GameState::ROOM_LOBBY, GameState::SPECTATING}) {
        GameContext other              = at(GameState::ROOM_MENU);
        other.roomScreen.menu.returnTo = from;
        EXPECT_FALSE(kirpich::systems::roomMenuOverTwoPlayerRound(other)) << static_cast<int>(from);
    }
    GameContext round              = at(GameState::TWO_PLAYER_GAME);
    round.roomScreen.menu.returnTo = GameState::TWO_PLAYER_GAME;
    EXPECT_FALSE(kirpich::systems::roomMenuOverTwoPlayerRound(round)) << "the round itself";
}

// The title screen's two-player flag is its cursor, so it says nothing about the picture: the title, the first
// launch's question, the copyright screen and one-player play are the Game Boy's with it on either.
TEST(Picture, TheScreensBeforeTwoPlayerStartTakeTheGameBoys) {
    for (const bool cursorOnTwoPlayers : {false, true}) {
        for (const GameState state :
             {GameState::FIRST_LAUNCH, GameState::INIT_COPYRIGHT, GameState::COPYRIGHT_SCREEN,
              GameState::INIT_TITLE_SCREEN, GameState::TITLE_SCREEN, GameState::NORMAL_GAMEPLAY}) {
            EXPECT_EQ(pictureFor(at(state, cursorOnTwoPlayers)), Picture::GAME_BOY)
                << static_cast<int>(state);
        }
    }
    EXPECT_EQ(pictureFor(GameContext{}), Picture::GAME_BOY) << "boot";
}

// From two-player Start every screen is in the wide picture, so the window keeps its size to the title: the
// connection menu or the username notice shown in its place, every connect screen, the profile screens, a room's
// lobby and the Room menu. None of them is a round, so each stands centered with no opponent's field beside it.
TEST(Picture, EveryScreenFromTwoPlayerStartTakesTheWiderPicture) {
    for (const bool cursorOnTwoPlayers : {false, true}) {
        for (const GameState state :
             {GameState::CONNECT_MENU, GameState::CONNECT_DIRECT, GameState::CONNECT_SEARCH,
              GameState::HOST_SETUP, GameState::HOST_ROOM_SETUP, GameState::HOST_WAITING,
              GameState::GAME_RULES, GameState::HOST_APPROVAL, GameState::JOIN_WAITING,
              GameState::JOIN_CONFIRM, GameState::USERNAME_REQUIRED, GameState::PROFILE,
              GameState::EDIT_PROFILE, GameState::ICON_EDITOR, GameState::ICON_LIBRARY,
              GameState::ROOM_LOBBY, GameState::ROOM_MENU}) {
            const GameContext game  = at(state, cursorOnTwoPlayers);
            const bool        round = twoPlayerRoundOnScreen(game);
            EXPECT_EQ(pictureFor(game), Picture::TWO_PLAYER) << static_cast<int>(state);
            EXPECT_FALSE(round) << static_cast<int>(state);
            EXPECT_EQ(kirpich::render::screenOffsetX(kTwoPlayerPicture, round), 48) << static_cast<int>(state);
        }
    }
}

// The curtain's two states are shared with one-player play.
TEST(Picture, TheCurtainTakesThePictureOfItsRound) {
    for (const GameState state : {GameState::INIT_GAME_OVER, GameState::GAME_OVER_CURTAIN}) {
        EXPECT_EQ(pictureFor(at(state, true)), Picture::TWO_PLAYER);
        EXPECT_TRUE(twoPlayerRoundOnScreen(at(state, true)));
        EXPECT_EQ(pictureFor(at(state, false)), Picture::GAME_BOY);
        EXPECT_FALSE(twoPlayerRoundOnScreen(at(state, false)));
    }
}

// Over a two-player pause the settings keep the wider picture; over the title screen they do not, even
// with its cursor on two players.
TEST(Picture, TheSettingsKeepThePictureTheyWereOpenedOver) {
    for (const GameState screen : kSettingsScreens) {
        EXPECT_EQ(pictureFor(settingsOver(GameState::TWO_PLAYER_GAME, screen)), Picture::TWO_PLAYER)
            << static_cast<int>(screen);
        EXPECT_EQ(pictureFor(settingsOver(GameState::TITLE_SCREEN, screen)), Picture::GAME_BOY)
            << static_cast<int>(screen);
        EXPECT_TRUE(settingsOverTwoPlayerRound(settingsOver(GameState::TWO_PLAYER_GAME, screen)));
        EXPECT_FALSE(settingsOverTwoPlayerRound(settingsOver(GameState::TITLE_SCREEN, screen)));
    }
}

// ── What shares it ────────────────────────────────────────────────────────────────────────────────

// The round is up from the tick that drew it - the countdown is counted over it - to the tick that draws
// the result screen over it. The height screen is still up while INIT_2P_GAME waits to run, and the final
// board is while the result screen's init waits out its delay.
TEST(Picture, TheRoundIsOnScreenFromItsDrawingToTheResultScreens) {
    for (const GameState state :
         {GameState::GET_READY, GameState::INIT_2P_GAME_2, GameState::PREPARE_GARBAGE, GameState::TWO_PLAYER_GAME,
          GameState::TWO_PLAYER_END_JINGLE, GameState::INIT_2P_VICTORY, GameState::INIT_2P_DEFEAT}) {
        EXPECT_TRUE(twoPlayerRoundOnScreen(at(state))) << static_cast<int>(state);
    }
    for (const GameState state :
         {GameState::INIT_2P_MUSIC_SELECTION, GameState::SELECT_2P_MUSIC,
          GameState::INIT_2P_DIFFICULTY, GameState::SELECT_2P_HEIGHT, GameState::INIT_2P_GAME,
          GameState::TWO_PLAYER_VICTORY, GameState::TWO_PLAYER_DEFEAT, GameState::INIT_2P_GAME_3,
          GameState::LINK_DROPPED}) {
        EXPECT_FALSE(twoPlayerRoundOnScreen(at(state))) << static_cast<int>(state);
    }
}

// A two-player match is up from the music screen to the result screens, the curtain only in a two-player round.
// The end-of-match screen, the notices and the settings over a pause are not the match.
TEST(Picture, TheMatchIsOnScreenFromTheMusicScreenToTheResultScreens) {
    using kirpich::systems::twoPlayerMatchOnScreen;
    for (const GameState state : kEveryTwoPlayerState) {
        const bool notice = state == GameState::LINK_DROPPED || state == GameState::REMOVED_BY_HOST;
        EXPECT_EQ(twoPlayerMatchOnScreen(at(state)), !notice) << static_cast<int>(state);
    }
    for (const GameState state : {GameState::INIT_GAME_OVER, GameState::GAME_OVER_CURTAIN}) {
        EXPECT_TRUE(twoPlayerMatchOnScreen(at(state, true)));
        EXPECT_FALSE(twoPlayerMatchOnScreen(at(state, false)));
    }
    for (const GameState state : {GameState::ROOM_RESULT, GameState::ROOM_UPDATES, GameState::ROOM_LOBBY,
                                  GameState::TITLE_SCREEN, GameState::NORMAL_GAMEPLAY}) {
        EXPECT_FALSE(twoPlayerMatchOnScreen(at(state))) << static_cast<int>(state);
    }
    for (const GameState screen : kSettingsScreens) {
        EXPECT_FALSE(twoPlayerMatchOnScreen(settingsOver(GameState::TWO_PLAYER_GAME, screen)))
            << static_cast<int>(screen);
    }
}

// Over a pause the settings stand alone, centered as every screen but a round is, with no opponent's
// field - from the tick that opens them, which draws the settings screen.
TEST(Picture, TheSettingsOverAPauseAreCentered) {
    for (const GameState screen : kSettingsScreens) {
        const bool round = twoPlayerRoundOnScreen(settingsOver(GameState::TWO_PLAYER_GAME, screen));
        EXPECT_FALSE(round) << static_cast<int>(screen);
        EXPECT_EQ(kirpich::render::screenOffsetX(kTwoPlayerPicture, round), 48) << static_cast<int>(screen);
    }

    GameContext opening = at(GameState::TWO_PLAYER_GAME);
    opening.flow.paused = true;
    kirpich::systems::openSettings(opening);
    EXPECT_EQ(pictureFor(opening), Picture::TWO_PLAYER);
    EXPECT_FALSE(twoPlayerRoundOnScreen(opening)) << "the opening tick draws the settings screen, centered";
}

// A watcher sees the match in the wide picture, laid out as the master's relayed screen says: at the left beside
// the challenger's field while the master's round is up, centered otherwise. The settings opened over a watched
// match keep the wide picture and stand centered, the tick that opens them included; it is not the match.
TEST(Picture, AWatchedMatchIsLaidOutAsTheMastersScreen) {
    using kirpich::systems::settingsOverSpectating;
    using kirpich::systems::twoPlayerMatchOnScreen;
    GameContext watching = at(GameState::SPECTATING);
    EXPECT_EQ(pictureFor(watching), Picture::TWO_PLAYER);
    EXPECT_FALSE(twoPlayerRoundOnScreen(watching)) << "the master's music screen";
    EXPECT_FALSE(twoPlayerMatchOnScreen(watching)) << "a watcher's own screen is no match it sends";
    watching.room.watched.screen.roundOnScreen = true;
    EXPECT_TRUE(twoPlayerRoundOnScreen(watching)) << "the master's round";

    for (const GameState screen : kSettingsScreens) {
        GameContext over = settingsOver(GameState::SPECTATING, screen);
        over.room.watched.screen.roundOnScreen = true;
        EXPECT_EQ(pictureFor(over), Picture::TWO_PLAYER) << static_cast<int>(screen);
        EXPECT_FALSE(twoPlayerRoundOnScreen(over)) << static_cast<int>(screen);
        EXPECT_FALSE(twoPlayerMatchOnScreen(over)) << static_cast<int>(screen);
        EXPECT_TRUE(settingsOverSpectating(over));
        EXPECT_FALSE(settingsOverTwoPlayerRound(over));
        EXPECT_FALSE(settingsOverSpectating(settingsOver(GameState::TWO_PLAYER_GAME, screen)));
    }
}

// ── Placing a screen ──────────────────────────────────────────────────────────────────────────────

TEST(Picture, ThePicturesAreTheirSizes) {
    EXPECT_EQ(kirpich::render::viewportFor(Picture::GAME_BOY), (ViewportResolution{160, 144}));
    EXPECT_EQ(kirpich::render::viewportFor(Picture::TWO_PLAYER), (ViewportResolution{256, 144}));
}

// Only a screen that is not a round is centered, and only in the wider picture.
TEST(Picture, AScreenIsCenteredOnlyWhenItStandsAlone) {
    using kirpich::render::screenOffsetX;
    EXPECT_EQ(screenOffsetX(kTwoPlayerPicture, /*roundOnScreen=*/false), 48);
    EXPECT_EQ(screenOffsetX(kTwoPlayerPicture, /*roundOnScreen=*/true), 0);
    EXPECT_EQ(screenOffsetX(ViewportResolution::GameBoy, false), 0);
    EXPECT_EQ(screenOffsetX(ViewportResolution::GameBoy, true), 0);
}

TEST(Picture, PlacingAtTheLeftOnlySizesTheLayers) {
    const retropp::FrameDrawState before = someFrame();
    retropp::FrameDrawState       frame  = before;
    kirpich::render::placeInPicture(frame, kTwoPlayerPicture, 0);

    EXPECT_EQ(frame.layers[0].size, (retropp::PixelSize{256, 144}));
    EXPECT_EQ(frame.layers[0].key, before.layers[0].key);
    EXPECT_EQ(frame.layers[0].scroll, before.layers[0].scroll);
    EXPECT_EQ(frame.layers[0].regions[0].shape, before.layers[0].regions[0].shape);
    EXPECT_EQ(frame.regions[0].shape, before.regions[0].shape);
}

// A scroll moves what is on a layer the other way, regions are in picture pixels and move on their own,
// and the new key makes the move a cut.
TEST(Picture, PlacingInTheCenterMovesTheLayersAndEveryRegion) {
    retropp::FrameDrawState frame = someFrame();
    kirpich::render::placeInPicture(frame, kTwoPlayerPicture, 48);

    EXPECT_EQ(frame.layers[0].size, (retropp::PixelSize{256, 144}));
    EXPECT_EQ(frame.layers[0].scroll, (retropp::LayerScroll{.x = 4 - 48, .y = 2}));
    EXPECT_EQ(frame.layers[0].key.value, "content:centered");

    const auto& onLayer = frame.layers[0].regions[0];
    EXPECT_EQ(onLayer.key.value, "layer-region");
    EXPECT_EQ(onLayer.shape.points,
              (std::vector<retropp::Point>{{58.0f, 0.0f}, {66.0f, 0.0f}, {66.0f, 8.0f}}));
    EXPECT_EQ(frame.regions[0].key.value, "frame-region");
    EXPECT_EQ(frame.regions[0].shape.points,
              (std::vector<retropp::Point>{{68.0f, 0.0f}, {76.0f, 0.0f}, {76.0f, 8.0f}}));
}

// The mouse in a screen's own pixels: as it is on the Game Boy's picture, shifted on one centered in the wide picture,
// and off the screen over either margin or the opponent's field.
TEST(Picture, TheMouseIsInTheScreensPixels) {
    using kirpich::render::pointerInScreen;
    const auto at = [](int x) { return kirpich::systems::PointerState{.cursor = {x, 50}, .onScreen = true}; };
    EXPECT_EQ(pointerInScreen(at(10), 0), at(10));
    EXPECT_FALSE(pointerInScreen(at(160), 0).onScreen) << "the opponent's field";
    EXPECT_EQ(pointerInScreen(at(48), 48), at(0));
    EXPECT_EQ(pointerInScreen(at(207), 48), at(159));
    EXPECT_FALSE(pointerInScreen(at(47), 48).onScreen);
    EXPECT_FALSE(pointerInScreen(at(208), 48).onScreen);
    EXPECT_FALSE(pointerInScreen({.cursor = {100, 50}}, 48).onScreen) << "it was not on the picture at all";
}
