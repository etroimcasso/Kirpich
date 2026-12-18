// The lower part of the arms the big Luigi raises beside a player's own icon on a victory screen: the picture
// made from the head's lower tile (src/render/raised_arm_pixels.h), the tile read off a sheet
// (src/render/sheet_tile.h), the file it is saved as (src/assets/winner_pictures.h), and the two sprites the frame
// draws (WinnerRaisedArms, src/render/two_player_names.h).
//
// Device-free: the tile and the sheet are stand-ins built here, and the atlas a plain value with distinguishable
// handles.

#include <gtest/gtest.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <vector>

#include <retropp/image.h>  // LoadedImage, loadPngFromMemory

#include <kirpich/game_state.h>
#include <kirpich/serial_role.h>
#include <kirpich/sprite_id.h>

#include "assets/winner_pictures.h"
#include "data/sprites.h"  // getSprite
#include "render/raised_arm_pixels.h"
#include "render/sheet_tile.h"
#include "render/sprites.h"  // kSpriteScreenOffsetX
#include "render/tile_atlas.h"
#include "render/two_player_names.h"
#include "state/player_profile.h"
#include "systems/game_context.h"
#include "systems/menu_screens.h"  // clearOamObjects
#include "systems/two_player_names.h"
#include "systems/two_player_victory.h"
#include "two_player_test_support.h"

namespace {

using kirpich::SerialRole;
using kirpich::SpriteId;
using kirpich::systems::GameContext;
using kirpich::systems::TwoPlayerSide;
namespace render = kirpich::render;
namespace sys    = kirpich::systems;

constexpr std::uint8_t kRamp = 2;

// A tile whose every pixel says where it is: shade (x + y) % 4, so a pixel taken from the wrong place is seen.
render::SheetTile stairTile() {
    render::SheetTile tile{};
    for (int y = 0; y < 8; ++y) {
        for (int x = 0; x < 8; ++x) {
            tile[static_cast<std::size_t>(y * 8 + x)] = static_cast<std::uint8_t>((x + y) % 4);
        }
    }
    return tile;
}

std::uint8_t at(const render::RaisedArmPixels& pixels, int x, int y) {
    return pixels[static_cast<std::size_t>(y * render::kRaisedArmSide + x)];
}

render::TileAtlas standInAtlas() {
    render::TileAtlas atlas;
    atlas.palettes[kRamp].content = static_cast<retropp::PaletteId>(33);
    atlas.marioRaisedHand         = static_cast<retropp::AtlasId>(53);
    atlas.luigiRaisedArm          = static_cast<retropp::AtlasId>(54);
    return atlas;
}

TwoPlayerSide withIcon(bool ownIcon) {
    return TwoPlayerSide{.name = two_player_test::ownProfile("a", ownIcon).name, .ownIcon = ownIcon};
}

// A victory screen on `role`'s copy: Mario's for the master, Luigi's for the slave.
GameContext victory(SerialRole role) {
    GameContext game;
    game.multiplayer.role          = role;
    game.multiplayer.isMultiplayer = true;
    game.flow.gameState            = kirpich::GameState::INIT_2P_VICTORY;
    sys::initTwoPlayerVictory(game);
    return game;
}

// A victory screen with the big winner's arms up.
GameContext armsUp(SerialRole role) {
    GameContext game = victory(role);
    game.flow.timer1 = 0;
    game.flow.timer2 = 1;
    sys::twoPlayerVictoryScreen(game);
    return game;
}

}  // namespace

// ── The picture ─────────────────────────────────────────────────────────────────────────────────────

// Only the pixels the mask marks are taken: each as it is but the dark shade, which is drawn light, and the
// tile's lightest, which an object does not draw, left transparent.
TEST(WinnerRaisedArms, ThePictureIsTheMaskedTileItsDarkShadeDrawnLight) {
    const render::RaisedArmPixels pixels = render::raisedArmFromTile(stairTile());
    int                           taken  = 0;
    for (int y = 0; y < 8; ++y) {
        for (int x = 0; x < 8; ++x) {
            const bool marked =
                render::kLuigiRaisedArmMask[static_cast<std::size_t>(y)][static_cast<std::size_t>(x)] == '#';
            const int lent = (x + y) % 4;
            const int want = !marked || lent == 3 ? kirpich::kTransparentPixel : lent == 1 ? 2 : lent;
            EXPECT_EQ(at(pixels, x, y), want) << x << "," << y;
            taken += marked ? 1 : 0;
        }
    }
    EXPECT_EQ(taken, 28) << "the mask's pixels";
}

// The mask's two ends, and each shade's step, on flat tiles.
TEST(WinnerRaisedArms, EachShadeAndTheMasksEdges) {
    const auto flat = [](std::uint8_t shade) {
        render::SheetTile tile{};
        tile.fill(shade);
        return render::raisedArmFromTile(tile);
    };
    EXPECT_EQ(at(flat(0), 0, 0), 0) << "the darkest stays";
    EXPECT_EQ(at(flat(1), 0, 0), 2) << "the dark shade is drawn light";
    EXPECT_EQ(at(flat(2), 0, 0), 2) << "the light shade stays";
    EXPECT_EQ(at(flat(3), 0, 0), kirpich::kTransparentPixel) << "the lightest is not drawn";

    EXPECT_EQ(at(flat(0), 1, 0), kirpich::kTransparentPixel) << "the face, beside the arm's top";
    EXPECT_EQ(at(flat(0), 3, 5), 0) << "the arm's edge on the sixth row";
    EXPECT_EQ(at(flat(0), 4, 5), kirpich::kTransparentPixel) << "past it";
    EXPECT_EQ(at(flat(0), 7, 6), 0) << "the last two rows are the arm's across";
}

// The arm is read from where the game draws the tile from: the fourth part of Luigi's arms-up pose, on the
// link-cable sheet.
TEST(WinnerRaisedArms, TheSheetLendsTheHeadsLowerTile) {
    const std::uint8_t index = kirpich::getSprite(SpriteId::JUMPING_LARGE_LUIGI_2).parts[3].tile;
    const render::TileLocation where = render::locateTile(index, kirpich::TileSheet::MULTIPLAYER_BURAN);
    ASSERT_EQ(where.source, render::TileSource::MULTIPLAYER_BURAN);

    retropp::LoadedImage sheet;
    sheet.width  = 128;
    sheet.height = 128;
    sheet.indices.assign(static_cast<std::size_t>(sheet.width * sheet.height), kirpich::kLightestShade);
    const render::SheetTile tile  = stairTile();
    const int               tileX = where.cell % 16 * 8;
    const int               tileY = where.cell / 16 * 8;
    for (int y = 0; y < 8; ++y) {
        for (int x = 0; x < 8; ++x) {
            sheet.indices[static_cast<std::size_t>((tileY + y) * sheet.width + tileX + x)] =
                tile[static_cast<std::size_t>(y * 8 + x)];
        }
    }

    const auto read = render::linkCableTile(sheet, index);
    ASSERT_TRUE(read.has_value());
    EXPECT_EQ(*read, tile);
    const auto arm = render::raisedArmFromSheet(sheet);
    ASSERT_TRUE(arm.has_value());
    EXPECT_EQ(*arm, render::raisedArmFromTile(tile));

    sheet.indices[static_cast<std::size_t>(tileY * sheet.width + tileX)] = 9;
    EXPECT_EQ((*render::linkCableTile(sheet, index))[0], kirpich::kLightestShade) << "an index past the shades";

    EXPECT_FALSE(render::raisedArmFromSheet({}).has_value()) << "no image";
    retropp::LoadedImage small = sheet;
    small.height               = tileY + 7;
    EXPECT_FALSE(render::raisedArmFromSheet(small).has_value()) << "the tile is below it";
    retropp::LoadedImage colors = sheet;
    colors.kind                 = retropp::ImageColorKind::Rgba;
    EXPECT_FALSE(render::raisedArmFromSheet(colors).has_value()) << "no indices";
}

// ── The file ────────────────────────────────────────────────────────────────────────────────────────

// The saved picture reads back as the 8 x 8 pixels it was made from, the transparent ones included.
TEST(WinnerRaisedArms, TheFileReadsBackAsThePicture) {
    const render::RaisedArmPixels   pixels = render::raisedArmFromTile(stairTile());
    const std::vector<std::uint8_t> png =
        kirpich::assets::winnerPicturePng(pixels, render::kRaisedArmSide, render::kRaisedArmSide);

    const retropp::LoadedImage image = retropp::loadPngFromMemory(png);
    ASSERT_EQ(image.width, 8);
    ASSERT_EQ(image.height, 8);
    ASSERT_EQ(image.kind, retropp::ImageColorKind::Indexed);
    ASSERT_EQ(image.indices.size(), pixels.size());
    for (std::size_t i = 0; i < pixels.size(); ++i) {
        EXPECT_EQ(image.indices[i], pixels[i]) << i;
    }
}

// ── The sprites ─────────────────────────────────────────────────────────────────────────────────────

// With Luigi's arms up, the picture stands where each half's lower head tile is, the right one mirrored, each
// at the depth of the object it stands for, under the icon and over the shoulders.
TEST(WinnerRaisedArms, TheyStandWhereTheHeadsLowerTilesAre) {
    const render::TileAtlas atlas = standInAtlas();
    GameContext             game  = armsUp(SerialRole::SLAVE);
    ASSERT_EQ(game.spriteRenderer.slots[0].spriteId, SpriteId::JUMPING_LARGE_LUIGI_2);

    const render::Sprites arms = render::WinnerRaisedArms(game, withIcon(true), true, atlas, kRamp);
    ASSERT_EQ(arms.size(), 2u);
    const kirpich::OamEntry& leftObject  = game.engine.oam[3];
    const kirpich::OamEntry& rightObject = game.engine.oam[11];
    const std::uint8_t armTile = kirpich::getSprite(SpriteId::JUMPING_LARGE_LUIGI_2).parts[3].tile;
    ASSERT_EQ(leftObject.tile, armTile);
    ASSERT_EQ(rightObject.tile, armTile);

    EXPECT_EQ(arms[0].x, leftObject.x - render::kSpriteScreenOffsetX);
    EXPECT_EQ(arms[0].y, leftObject.y - render::kSpriteScreenOffsetY);
    EXPECT_FALSE(arms[0].flipX);
    EXPECT_EQ(arms[0].z, 36) << "the left tile's object's";

    EXPECT_EQ(arms[1].x, rightObject.x - render::kSpriteScreenOffsetX);
    EXPECT_EQ(arms[1].x, arms[0].x + 8) << "beside it";
    EXPECT_EQ(arms[1].y, arms[0].y);
    EXPECT_TRUE(arms[1].flipX) << "mirrored";
    EXPECT_EQ(arms[1].z, 28) << "the right tile's object's";

    for (const retropp::Sprite& arm : arms) {
        EXPECT_EQ(arm.atlas, *atlas.luigiRaisedArm);
        EXPECT_EQ(arm.tile, 0);
        EXPECT_EQ(arm.size.width, 8);
        EXPECT_EQ(arm.size.height, 8);
        EXPECT_EQ(arm.palette, atlas.palettes[kRamp].content) << "the icon's palette";
        EXPECT_LT(arm.z, render::kWinnerIconZ) << "under the icon";
        EXPECT_GT(arm.z, render::kWinnerUnderArmsZ) << "over the shoulders";
    }
    EXPECT_NE(arms[0].key.value, arms[1].key.value);

    const render::Sprites icon =
        render::WinnerIcon(game, withIcon(true), {.id = {}, .uploaded = true}, atlas, kRamp);
    ASSERT_EQ(icon.size(), 1u);
    EXPECT_EQ(arms[0].x, icon[0].x) << "the icon's column";
    EXPECT_EQ(arms[0].y, icon[0].y + 8) << "under the icon's lower half";

    const std::vector<std::size_t> head =
        render::winnerHeadObjects(game, withIcon(true), {.id = {}, .uploaded = true});
    EXPECT_NE(std::find(head.begin(), head.end(), 3u), head.end()) << "the tiles they stand for are left out";
    EXPECT_NE(std::find(head.begin(), head.end(), 11u), head.end());
}

// Nothing with the arms down, on Mario, under one of the game's faces, without an icon of the player's own,
// without the picture loaded, once the objects are cleared, or on a defeat screen.
TEST(WinnerRaisedArms, WhenTheyAreNotDrawn) {
    const render::TileAtlas atlas = standInAtlas();
    GameContext             game  = armsUp(SerialRole::SLAVE);
    ASSERT_FALSE(render::WinnerRaisedArms(game, withIcon(true), true, atlas, kRamp).empty());

    EXPECT_TRUE(render::WinnerRaisedArms(victory(SerialRole::SLAVE), withIcon(true), true, atlas, kRamp).empty())
        << "standing";
    EXPECT_TRUE(render::WinnerRaisedArms(armsUp(SerialRole::MASTER), withIcon(true), true, atlas, kRamp).empty())
        << "Mario";
    EXPECT_TRUE(render::WinnerRaisedArms(game, withIcon(true), false, atlas, kRamp).empty()) << "a face";
    EXPECT_TRUE(render::WinnerRaisedArms(game, withIcon(false), true, atlas, kRamp).empty()) << "no icon";

    render::TileAtlas missing = atlas;
    missing.luigiRaisedArm.reset();
    EXPECT_TRUE(render::WinnerRaisedArms(game, withIcon(true), true, missing, kRamp).empty()) << "not loaded";

    GameContext lost;
    lost.multiplayer = game.multiplayer;
    sys::initTwoPlayerDefeat(lost);
    EXPECT_TRUE(render::WinnerRaisedArms(lost, withIcon(true), true, atlas, kRamp).empty()) << "defeat";

    sys::clearOamObjects(game);
    EXPECT_TRUE(render::WinnerRaisedArms(game, withIcon(true), true, atlas, kRamp).empty()) << "cleared";
}
