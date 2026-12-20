// The opponent's field - behavioral tests over what is sent and kept (src/systems/opponent_field.h), the
// components that draw it (src/render/opponent_field.h) and the layer it goes on
// (src/render/components/tile_layer.h).
//
// Device-free. The components are pure functions returning primitives, so the atlas here is a plain
// value with distinguishable handles rather than anything uploaded. The message and the picture are the
// port's own, so the asserted values come from their stated contracts; the frame's two columns are the
// two-player backdrop's.

#include <gtest/gtest.h>

#include <cstddef>
#include <cstdint>
#include <set>
#include <string>
#include <variant>

#include <kirpich/char_tile.h>
#include <kirpich/game_state.h>

#include "data/tilemaps.h"
#include "render/components/tile_layer.h"
#include "render/opponent_field.h"
#include "render/tile_atlas.h"
#include "state/link_state.h"
#include "systems/game_context.h"
#include "systems/opponent_field.h"
#include "systems/sprite_renderer.h"

namespace {

using kirpich::DisplayedMap;
using kirpich::FieldFrame;
using kirpich::GameState;
using kirpich::TileSheet;
using kirpich::render::TileAtlas;
using kirpich::systems::GameContext;
namespace sys    = kirpich::systems;
namespace render = kirpich::render;

constexpr std::uint8_t kRamp  = 7;
constexpr std::uint8_t kSpace = static_cast<std::uint8_t>(kirpich::CharTile::SPACE);

TileAtlas makeAtlas() {
    TileAtlas atlas{
        .font             = static_cast<retropp::AtlasId>(11),
        .copyrightTitle   = static_cast<retropp::AtlasId>(22),
        .gameplay         = static_cast<retropp::AtlasId>(33),
        .multiplayerBuran = static_cast<retropp::AtlasId>(44),
    };
    for (std::size_t ramp = 0; ramp < render::kShadeRampCount; ++ramp) {
        const auto id = [ramp](int kind) {
            return static_cast<retropp::PaletteId>(1000 * kind + static_cast<int>(ramp));
        };
        atlas.palettes[ramp].font    = id(1);
        atlas.palettes[ramp].content = id(2);
        atlas.palettes[ramp].sprite0 = id(5);
        atlas.palettes[ramp].sprite1 = id(6);
    }
    return atlas;
}

const TileAtlas kAtlas = makeAtlas();

GameContext inRound() {
    GameContext game;
    game.flow.gameState            = GameState::TWO_PLAYER_GAME;
    game.multiplayer.isMultiplayer = true;
    return game;
}

// A field whose every cell differs from its neighbors.
FieldFrame someField() {
    FieldFrame field;
    for (std::size_t i = 0; i < field.cells.size(); ++i) {
        field.cells[i] = static_cast<std::uint8_t>(0x80 + i % 16);
    }
    return field;
}

}  // namespace

// ── What crosses ──────────────────────────────────────────────────────────────────────────────────

// Nothing received yet is an empty field: the space in every cell, which is not tile 0 - that is the
// digit - and no part of a piece on the screen.
TEST(OpponentField, BootIsAnEmptyFieldWithNoPiece) {
    const FieldFrame boot = GameContext{}.link.opponent;
    for (const std::uint8_t cell : boot.cells) {
        ASSERT_EQ(cell, kSpace);
    }
    EXPECT_TRUE(render::OpponentPiece(boot, 1, kAtlas, kRamp).empty());
}

// The eighteen rows of ten the field stands on, from whichever map is displayed.
TEST(OpponentField, TheCellsAreTheDisplayedMapsFieldWindow) {
    GameContext game = inRound();
    for (std::size_t row = 0; row < 18; ++row) {
        for (std::size_t col = 0; col < 10; ++col) {
            game.display.map[row][2 + col]       = static_cast<std::uint8_t>(row * 10 + col);
            game.display.secondMap[row][2 + col] = static_cast<std::uint8_t>(255 - (row * 10 + col));
        }
    }
    const FieldFrame first = sys::fieldFrame(game);
    game.display.displayed  = DisplayedMap::SECOND;
    const FieldFrame second = sys::fieldFrame(game);
    for (std::size_t i = 0; i < 180; ++i) {
        ASSERT_EQ(first.cells[i], i);
        ASSERT_EQ(second.cells[i], 255 - i);
    }
}

// The falling piece is the object buffer's entries 4 to 7, where the round draws it.
TEST(OpponentField, ThePieceIsItsFourObjects) {
    GameContext game = inRound();
    for (std::uint8_t part = 0; part < 4; ++part) {
        auto& entry = game.engine.oam[4 + part];
        entry.y     = static_cast<std::uint8_t>(40 + part);
        entry.x     = static_cast<std::uint8_t>(60 + part);
        entry.tile  = static_cast<std::uint8_t>(0x80 + part);
        entry.xflip = part % 2 == 1;
    }
    game.engine.oam[3].tile = 0x11;  // neighbors that are not the piece
    game.engine.oam[8].tile = 0x22;

    const FieldFrame frame = sys::fieldFrame(game);
    for (std::uint8_t part = 0; part < 4; ++part) {
        EXPECT_EQ(frame.pieceY[part], 40 + part);
        EXPECT_EQ(frame.pieceX[part], 60 + part);
        EXPECT_EQ(frame.pieceTile[part], 0x80 + part);
        EXPECT_EQ(frame.pieceXflip[part], part % 2 == 1);
    }
}

TEST(OpponentField, ItCrossesWhileTheRoundIsOnScreen) {
    GameContext game = inRound();
    for (const GameState state : {GameState::INIT_2P_GAME_2, GameState::PREPARE_GARBAGE,
                                  GameState::TWO_PLAYER_GAME, GameState::GAME_OVER_CURTAIN}) {
        game.flow.gameState = state;
        EXPECT_TRUE(sys::fieldCrossesThisTick(game)) << static_cast<int>(state);
    }
    for (const GameState state : {GameState::SELECT_2P_MUSIC, GameState::INIT_2P_GAME,
                                  GameState::TWO_PLAYER_VICTORY, GameState::TITLE_SCREEN}) {
        game.flow.gameState = state;
        EXPECT_FALSE(sys::fieldCrossesThisTick(game)) << static_cast<int>(state);
    }
}

// The settings screen is painted into the same map, so none of it is sent as a field.
TEST(OpponentField, NothingCrossesUnderTheSettings) {
    GameContext game            = inRound();
    game.flow.gameState         = GameState::SETTINGS;
    game.screens.settingsOpen   = true;
    game.screens.settingsReturn = GameState::TWO_PLAYER_GAME;
    EXPECT_FALSE(sys::fieldCrossesThisTick(game));
}

// ── What is kept ──────────────────────────────────────────────────────────────────────────────────

TEST(OpponentField, TheNewestArrivalIsKept) {
    GameContext game = inRound();
    sys::onFieldArrived(game, someField());
    EXPECT_EQ(game.link.opponent, someField());

    FieldFrame next  = someField();
    next.cells[0]    = 0x85;
    next.pieceY[0]   = 50;
    sys::onFieldArrived(game, next);
    EXPECT_EQ(game.link.opponent, next);
}

// The field outlives the round's own states and the settings over its pause, and nothing else.
TEST(OpponentField, ItIsForgottenOnceTheRoundIsOver) {
    GameContext game   = inRound();
    game.link.opponent = someField();
    sys::forgetOldOpponentField(game);
    EXPECT_EQ(game.link.opponent, someField()) << "kept through the round";

    game.flow.gameState         = GameState::DISPLAY_SETTINGS;
    game.screens.settingsOpen   = true;
    game.screens.settingsReturn = GameState::TWO_PLAYER_GAME;
    sys::forgetOldOpponentField(game);
    EXPECT_EQ(game.link.opponent, someField()) << "kept under the settings, to come back to";

    game.screens.settingsOpen         = false;
    game.flow.gameState               = GameState::ROOM_MENU;
    game.roomScreen.menu.returnTo     = GameState::TWO_PLAYER_GAME;
    sys::forgetOldOpponentField(game);
    EXPECT_EQ(game.link.opponent, someField()) << "kept under the Room menu over the round, to come back to";
    game.flow.gameState               = GameState::PROFILE;
    game.profileScreen.viewingSeat    = 1;
    sys::forgetOldOpponentField(game);
    EXPECT_EQ(game.link.opponent, someField()) << "and under a profile opened from it";
    game.profileScreen.viewingSeat.reset();

    game.screens.settingsOpen = false;
    game.flow.gameState       = GameState::TWO_PLAYER_VICTORY;
    sys::forgetOldOpponentField(game);
    EXPECT_EQ(game.link.opponent, FieldFrame{});
}

// ── The picture ───────────────────────────────────────────────────────────────────────────────────

// Twelve columns by eighteen rows: the round's own frame column, the opponent's ten cells, the round's
// other frame column, all through the gameplay art and the player's palette.
TEST(OpponentField, TheFieldStandsInThePlayersFrame) {
    const FieldFrame    field = someField();
    const render::Cells cells = render::OpponentField(field, kAtlas, kRamp);
    ASSERT_EQ(cells.size(), 12u * 18u);

    const auto expectCell = [&](std::size_t row, std::size_t col, std::uint8_t tile) {
        const render::ResolvedTile art =
            render::resolveTile(tile, TileSheet::GAMEPLAY, kAtlas, kRamp);
        const retropp::TileCell& cell = cells[row * 12 + col];
        EXPECT_EQ(cell.atlas, art.atlas) << row << "," << col;
        EXPECT_EQ(cell.tile, art.cell) << row << "," << col;
        EXPECT_EQ(cell.palette, art.palette) << row << "," << col;
    };
    for (std::size_t row = 0; row < 18; ++row) {
        expectCell(row, 0, kirpich::kMultiplayerGameplayTilemap[row][1]);
        for (std::size_t col = 0; col < 10; ++col) {
            expectCell(row, 1 + col, field.cells[row * 10 + col]);
        }
        expectCell(row, 11, kirpich::kMultiplayerGameplayTilemap[row][12]);
    }
}

// The field's first column is column 2 of its own screen and column 21 of the picture, so a part that
// stands in it there stands in it here: nineteen columns to the right.
TEST(OpponentField, ThePieceFallsInTheirField) {
    FieldFrame field;
    field.pieceX     = {2 * 8 + 8, 3 * 8 + 8, 4 * 8 + 8, 11 * 8 + 8};
    field.pieceY     = {16, 16, 24, 17 * 8 + 16};
    field.pieceTile  = {0x80, 0x81, 0x82, 0x83};
    field.pieceXflip = {false, true, false, false};

    const render::Sprites piece = render::OpponentPiece(field, 9, kAtlas, kRamp);
    ASSERT_EQ(piece.size(), 4u);
    const int columns[] = {21, 22, 23, 30};
    const int rows[]    = {0, 0, 1, 17};
    for (std::size_t part = 0; part < 4; ++part) {
        EXPECT_EQ(piece[part].x, columns[part] * 8) << part;
        EXPECT_EQ(piece[part].y, rows[part] * 8) << part;
        const render::ResolvedTile art = render::resolveSpriteTile(
            field.pieceTile[part], TileSheet::GAMEPLAY, /*palette1=*/false, kAtlas, kRamp);
        EXPECT_EQ(piece[part].tile, art.cell);
        EXPECT_EQ(piece[part].palette, art.palette);
        EXPECT_EQ(piece[part].flipX, part == 1);
    }
}

// A part the other side has hidden, or that is still above its screen, draws nothing here.
TEST(OpponentField, AHiddenPieceDrawsNothing) {
    FieldFrame field;
    field.pieceX.fill(5 * 8 + 8);
    field.pieceY = {sys::kHiddenSpriteY, sys::kHiddenSpriteY, 8, 16};
    const render::Sprites piece = render::OpponentPiece(field, 1, kAtlas, kRamp);
    ASSERT_EQ(piece.size(), 1u) << "only the part on the first row is on the screen";
    EXPECT_EQ(piece[0].y, 0);
}

// Each part has a key of its own, and none survives a tick: the piece lands on its next cell.
TEST(OpponentField, ThePiecesKeysChangeWithTheTick) {
    FieldFrame field;
    field.pieceX.fill(40);
    field.pieceY.fill(40);
    std::set<std::string> keys;
    for (const std::uint16_t tick : {std::uint16_t{1}, std::uint16_t{2}}) {
        for (const retropp::Sprite& s : render::OpponentPiece(field, tick, kAtlas, kRamp)) {
            keys.insert(s.key.value);
        }
    }
    EXPECT_EQ(keys.size(), 8u);
}

// The layer: the grid at its own size, finite, placed by its scroll, and keeping what it was handed.
TEST(OpponentField, ItsLayerIsAFiniteGridInTheAddedWidth) {
    const retropp::DrawLayer layer = render::TileLayer(
        render::kOpponentFieldLayerKey, render::kOpponentFieldLayerZ,
        render::OpponentField(someField(), kAtlas, kRamp), render::kOpponentFieldCols,
        static_cast<int>(render::kVisibleRows), {.scroll = {.x = -render::kOpponentFieldX}});

    EXPECT_EQ(layer.key.value, "opponent-field");
    EXPECT_EQ(layer.scroll, (retropp::LayerScroll{.x = -160, .y = 0}));
    const auto& grid = std::get<retropp::TileContent>(layer.content);
    EXPECT_EQ(grid.widthInTiles, 12);
    EXPECT_EQ(grid.heightInTiles, 18);
    EXPECT_EQ(grid.wrap, retropp::TileWrap::Blank);
    EXPECT_EQ(grid.cells.size(), 216u);
    EXPECT_EQ(grid.cells[1].tile,
              render::resolveTile(0x80, TileSheet::GAMEPLAY, kAtlas, kRamp).cell);
}
