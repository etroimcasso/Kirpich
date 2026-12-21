// The pause screen of a two-player round - behavioral tests over src/render/two_player_pause.h.
//
// Device-free: the gate is a read of the game aggregate and the components return cells and layers, so the
// atlas here is a plain value with distinguishable handles. What the screen has to match is the one-player
// paused screen, as the round init writes it into the second map.

#include <gtest/gtest.h>

#include <cstddef>
#include <cstdint>
#include <variant>

#include <kirpich/action.h>
#include <kirpich/char_tile.h>
#include <kirpich/game_state.h>
#include <kirpich/serial_role.h>

#include "data/tilemaps.h"
#include "render/tile_atlas.h"
#include "render/two_player_pause.h"
#include "retropp/input.h"
#include "systems/game_context.h"
#include "systems/gameplay.h"
#include "systems/opponent_field.h"
#include "systems/picture.h"
#include "systems/screen.h"
#include "state/display_state.h"

namespace {

using kirpich::GameState;
using kirpich::systems::GameContext;
namespace render = kirpich::render;

render::TileAtlas makeAtlas() {
    render::TileAtlas atlas{
        .font           = static_cast<retropp::AtlasId>(11),
        .copyrightTitle = static_cast<retropp::AtlasId>(22),
        .gameplay       = static_cast<retropp::AtlasId>(33),
    };
    atlas.palettes[0].font    = static_cast<retropp::PaletteId>(1);
    atlas.palettes[0].content = static_cast<retropp::PaletteId>(2);
    return atlas;
}

const render::TileAtlas kAtlas = makeAtlas();

constexpr auto kSpace = static_cast<std::uint8_t>(kirpich::CharTile::SPACE);

void expectTile(const retropp::TileCell& cell, std::uint8_t tile, std::size_t index) {
    const render::ResolvedTile want =
        render::resolveTile(tile, kirpich::TileSheet::GAMEPLAY, kAtlas, 0);
    EXPECT_EQ(cell.atlas, want.atlas) << "cell " << index;
    EXPECT_EQ(cell.tile, want.cell) << "cell " << index;
    EXPECT_EQ(cell.palette, want.palette) << "cell " << index;
}

GameContext twoPlayerRound(bool paused) {
    GameContext game;
    game.flow.gameState            = GameState::TWO_PLAYER_GAME;
    game.flow.paused               = paused;
    game.multiplayer.isMultiplayer = true;
    return game;
}

}  // namespace

// On the copy that paused, the field is the one-player paused screen's, cell for cell: the blank field, the message
// that Start continues the game, and the settings hint under it.
TEST(TwoPlayerPauseScreen, ThePausersFieldIsTheOnePlayerPausedScreens) {
    GameContext onePlayer;
    onePlayer.flow.gameState = GameState::INIT_GAME;
    kirpich::systems::initGame(onePlayer, [] { return std::uint8_t{0}; });

    const render::Cells cells = render::PausedField(/*canContinue=*/true, /*roomHint=*/false,
                                                     /*mouseHere=*/false, kAtlas, 0);
    ASSERT_EQ(cells.size(), 180u);
    for (std::size_t i = 0; i < cells.size(); ++i) {
        expectTile(cells[i], onePlayer.display.secondMap[i / 10][2 + i % 10], i);
    }
}

// Start does nothing on the copy that did not pause, so its field is blank but for the settings hint.
TEST(TwoPlayerPauseScreen, TheOtherCopysFieldHoldsOnlyTheSettingsHint) {
    const render::Cells pauser = render::PausedField(/*canContinue=*/true, /*roomHint=*/false,
                                                     /*mouseHere=*/false, kAtlas, 0);
    const render::Cells other  = render::PausedField(/*canContinue=*/false, /*roomHint=*/false,
                                                     /*mouseHere=*/false, kAtlas, 0);
    ASSERT_EQ(other.size(), 180u);
    for (std::size_t i = 0; i < other.size(); ++i) {
        const std::size_t row = i / 10;
        if (row == 14 || row == 15) {
            EXPECT_EQ(other[i].tile, pauser[i].tile) << "cell " << i;
        } else {
            expectTile(other[i], kSpace, i);
        }
    }
}

// Two layers over both pieces: the field's ten columns from column 2, and the next-piece box's inside,
// emptied. Nothing covers the gauge at column 1 or the rest of the panel.
TEST(TwoPlayerPauseScreen, ItCoversTheFieldAndTheNextPieceAndNothingElse) {
    const render::Layers layers = render::TwoPlayerPauseScreen(/*canContinue=*/true, /*roomHint=*/false,
                                                               /*mouseHere=*/false, kAtlas, 0);
    ASSERT_EQ(layers.size(), 2u);
    for (const retropp::DrawLayer& layer : layers) {
        EXPECT_GT(layer.z, render::kSpriteLayerZ);
    }

    const auto& field = std::get<retropp::TileContent>(layers[0].content);
    EXPECT_EQ(layers[0].scroll, (retropp::LayerScroll{.x = -16, .y = 0}));
    EXPECT_EQ(field.widthInTiles, 10);
    EXPECT_EQ(field.heightInTiles, 18);

    const auto& preview = std::get<retropp::TileContent>(layers[1].content);
    EXPECT_EQ(layers[1].scroll, (retropp::LayerScroll{.x = -120, .y = -104}));
    EXPECT_EQ(preview.widthInTiles, 4);
    EXPECT_EQ(preview.heightInTiles, 4);
    ASSERT_EQ(preview.cells.size(), 16u);
    for (std::size_t i = 0; i < 16; ++i) {
        expectTile(preview.cells[i], kSpace, i);
        EXPECT_EQ(kirpich::kMultiplayerGameplayTilemap[13 + i / 4][15 + i % 4], kSpace)
            << "the box's inside is blank on the backdrop";
    }
}

// On either copy, for as long as the round is paused and on screen.
TEST(TwoPlayerPauseScreen, ItShowsOnlyOnAPausedTwoPlayerRound) {
    for (const kirpich::SerialRole role :
         {kirpich::SerialRole::MASTER, kirpich::SerialRole::SLAVE}) {
        GameContext game      = twoPlayerRound(/*paused=*/true);
        game.multiplayer.role = role;
        EXPECT_TRUE(render::twoPlayerPauseShown(game));
    }
    EXPECT_FALSE(render::twoPlayerPauseShown(twoPlayerRound(/*paused=*/false)));

    GameContext settings            = twoPlayerRound(/*paused=*/true);
    settings.flow.gameState         = GameState::SETTINGS;
    settings.screens.settingsOpen   = true;
    settings.screens.settingsReturn = GameState::TWO_PLAYER_GAME;
    EXPECT_FALSE(render::twoPlayerPauseShown(settings)) << "the settings screen is up instead";

    GameContext onePlayer    = twoPlayerRound(/*paused=*/true);
    onePlayer.flow.gameState = GameState::NORMAL_GAMEPLAY;
    EXPECT_FALSE(render::twoPlayerPauseShown(onePlayer)) << "a one-player pause has its own map";
}

// Pausing leaves the field in the map as it was, so the other copy goes on seeing the field.
TEST(TwoPlayerPauseScreen, TheOtherCopyStillSeesTheField) {
    GameContext game      = twoPlayerRound(/*paused=*/false);
    game.multiplayer.role = kirpich::SerialRole::MASTER;
    for (auto& row : game.display.map) row.fill(0x85);
    const kirpich::FieldFrame before = kirpich::systems::fieldFrame(game);

    game.joypad.pressed.set(retropp::actionId(kirpich::Action::Start), true);
    game.joypad.held = game.joypad.pressed;
    (void)kirpich::systems::handleStartSelect(game);
    ASSERT_TRUE(game.flow.paused);
    ASSERT_TRUE(render::twoPlayerPauseShown(game));
    EXPECT_EQ(kirpich::systems::fieldFrame(game), before);
}

namespace {

// A paused two-player round on a copy that hosts a room, or that has joined one.
GameContext pausedRoomRound(bool hosting) {
    GameContext game        = twoPlayerRound(/*paused=*/true);
    game.room.inRoom        = true;
    game.room.hosting       = hosting;
    game.link.pausedHere    = true;
    game.multiplayer.role   = kirpich::SerialRole::MASTER;
    return game;
}

void press(GameContext& game, kirpich::Action action) {
    game.joypad.pressed = {};
    game.joypad.pressed.set(retropp::actionId(action), true);
    game.joypad.held = game.joypad.pressed;
}

}  // namespace

// The room hint stands under the settings hint: "hit select" across the field's ten columns at row 16, and "room"
// centered at row 17 from column 5. Every other cell is the field without it.
TEST(TwoPlayerPauseScreen, TheRoomHintStandsUnderTheSettingsHint) {
    for (const bool canContinue : {true, false}) {
        const render::Cells with    = render::PausedField(canContinue, /*roomHint=*/true, /*mouseHere=*/false, kAtlas, 0);
        const render::Cells without = render::PausedField(canContinue, /*roomHint=*/false, /*mouseHere=*/false, kAtlas, 0);
        ASSERT_EQ(with.size(), 180u);

        kirpich::BackgroundMap expected{};
        for (auto& row : expected) row.fill(kSpace);
        kirpich::systems::writeMapText(expected, 16, 2, "hit select");
        kirpich::systems::writeMapText(expected, 17, 5, "room");
        for (std::size_t i = 0; i < with.size(); ++i) {
            const std::size_t row = i / 10;
            if (row == 16 || row == 17) {
                expectTile(with[i], expected[row][2 + i % 10], i);
                expectTile(without[i], kSpace, i);
            } else {
                EXPECT_EQ(with[i].tile, without[i].tile) << "cell " << i;
            }
        }
    }
}

// The hint is the room host's: not a joiner's, not a Host Game's, and not a one-player round's.
TEST(TwoPlayerPauseScreen, OnlyARoomHostsRoundCarriesTheRoomHint) {
    EXPECT_TRUE(kirpich::systems::hostsRoomRound(pausedRoomRound(/*hosting=*/true)));
    EXPECT_FALSE(kirpich::systems::hostsRoomRound(pausedRoomRound(/*hosting=*/false))) << "a joiner";

    GameContext hostGame  = pausedRoomRound(/*hosting=*/true);
    hostGame.room.inRoom  = false;
    EXPECT_FALSE(kirpich::systems::hostsRoomRound(hostGame)) << "a Host Game";

    GameContext onePlayer                = pausedRoomRound(/*hosting=*/true);
    onePlayer.multiplayer.isMultiplayer  = false;
    EXPECT_FALSE(kirpich::systems::hostsRoomRound(onePlayer)) << "not a two-player round";
}

// On the host's paused round Select opens the Room menu over it, to come back to the round; the preview piece is
// left as it was.
TEST(TwoPlayerPauseScreen, SelectOnTheHostsPausedRoundOpensTheRoomMenu) {
    GameContext game = pausedRoomRound(/*hosting=*/true);
    const bool hidden = game.engine.hidePreviewPiece;
    press(game, kirpich::Action::Select);
    EXPECT_TRUE(kirpich::systems::handleStartSelect(game));
    EXPECT_EQ(game.flow.gameState, GameState::ROOM_MENU);
    EXPECT_EQ(game.roomScreen.menu.returnTo, GameState::TWO_PLAYER_GAME);
    EXPECT_EQ(game.engine.hidePreviewPiece, hidden);
    EXPECT_TRUE(game.flow.paused) << "the round stays paused under the menu";
}

// Everywhere else Select toggles the preview piece: the host's round unpaused, a joiner's paused round, and a Host
// Game's.
TEST(TwoPlayerPauseScreen, SelectElsewhereTogglesThePreview) {
    GameContext unpaused     = pausedRoomRound(/*hosting=*/true);
    unpaused.flow.paused     = false;
    unpaused.link.pausedHere = false;
    GameContext joiner       = pausedRoomRound(/*hosting=*/false);
    GameContext hostGame     = pausedRoomRound(/*hosting=*/true);
    hostGame.room.inRoom     = false;

    for (GameContext* game : {&unpaused, &joiner, &hostGame}) {
        const bool hidden = game->engine.hidePreviewPiece;
        press(*game, kirpich::Action::Select);
        EXPECT_TRUE(kirpich::systems::handleStartSelect(*game));
        EXPECT_EQ(game->flow.gameState, GameState::TWO_PLAYER_GAME);
        EXPECT_NE(game->engine.hidePreviewPiece, hidden);
    }
}
