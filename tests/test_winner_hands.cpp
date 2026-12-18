// The hands the big Mario raises beside a player's own icon on a victory screen: the picture made from the hand's
// tile (src/render/raised_hand_pixels.h), the file it is saved as (src/assets/winner_pictures.h), the two sprites
// the frame draws (WinnerRaisedHands, src/render/two_player_names.h), and the objects they stand for
// (winnerHandObjects).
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
#include "render/raised_hand_pixels.h"
#include "render/sprites.h"  // composeSprites, oamEntrySprite, kSpriteScreenOffsetX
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

std::uint8_t at(const render::RaisedHandPixels& pixels, int x, int y) {
    return pixels[static_cast<std::size_t>(y * render::kRaisedHandWidth + x)];
}

render::TileAtlas standInAtlas() {
    render::TileAtlas atlas;
    atlas.palettes[kRamp].content = static_cast<retropp::PaletteId>(33);
    atlas.marioShoulders          = static_cast<retropp::AtlasId>(51);
    atlas.luigiShoulders          = static_cast<retropp::AtlasId>(52);
    atlas.marioRaisedHand         = static_cast<retropp::AtlasId>(53);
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

// The big winner's next pose.
void nextPose(GameContext& game) {
    game.flow.timer1 = 0;
    game.flow.timer2 = 1;
    sys::twoPlayerVictoryScreen(game);
}

// A victory screen with the big winner's arms up.
GameContext armsUp(SerialRole role) {
    GameContext game = victory(role);
    nextPose(game);
    return game;
}

}  // namespace

// ── The picture ─────────────────────────────────────────────────────────────────────────────────────

// Transparent all over, then the tile's pixels that are not its lightest shade in the left eight columns, then
// the art's.
TEST(WinnerRaisedHands, ThePictureIsTheTilesDarkPixelsUnderTheArt) {
    const render::RaisedHandPixels pixels = render::raisedHandFromTile(stairTile());
    for (int y = 0; y < 8; ++y) {
        for (int x = 0; x < 16; ++x) {
            const char drawn = render::kMarioRaisedHandArt[static_cast<std::size_t>(y)][static_cast<std::size_t>(x)];
            const int  lent  = (x + y) % 4;
            const int  want  = drawn != '.' ? drawn - '0' : x < 8 && lent != 3 ? lent : kirpich::kTransparentPixel;
            EXPECT_EQ(at(pixels, x, y), want) << x << "," << y;
        }
    }
}

// Where the art names a pixel, the tile's pixel is not used; and the tile lends nothing past its eight columns.
TEST(WinnerRaisedHands, TheArtIsDrawnOverTheTile) {
    render::SheetTile dark{};
    dark.fill(0);
    render::SheetTile light{};
    light.fill(kirpich::kLightestShade);
    const render::RaisedHandPixels overDark  = render::raisedHandFromTile(dark);
    const render::RaisedHandPixels overLight = render::raisedHandFromTile(light);
    EXPECT_EQ(at(overDark, 6, 4), 3) << "the art's '3' inside the hand";
    EXPECT_EQ(at(overLight, 9, 3), 0) << "the art's '0' at the edge of the hand";
    EXPECT_EQ(at(overDark, 4, 5), kirpich::kTransparentPixel) << "the art's '4' clears the tile's pixel";
    EXPECT_EQ(at(overDark, 0, 0), 0) << "kept from the tile";
    EXPECT_EQ(at(overLight, 0, 0), kirpich::kTransparentPixel) << "the tile's lightest shade is not drawn";
    EXPECT_EQ(at(overDark, 12, 0), kirpich::kTransparentPixel) << "past the tile";
}

// The hand is read from where the game draws its tile from: the third part of Mario's arms-up pose, on the
// link-cable sheet.
TEST(WinnerRaisedHands, TheSheetLendsTheHandsTile) {
    const std::uint8_t index = kirpich::getSprite(SpriteId::JUMPING_LARGE_MARIO_2).parts[2].tile;
    const render::TileLocation where = render::locateTile(index, kirpich::TileSheet::MULTIPLAYER_BURAN);
    ASSERT_EQ(where.source, render::TileSource::MULTIPLAYER_BURAN);

    retropp::LoadedImage sheet;
    sheet.width  = 128;
    sheet.height = 128;
    sheet.indices.assign(static_cast<std::size_t>(sheet.width * sheet.height), kirpich::kLightestShade);
    const render::SheetTile tile  = stairTile();
    const int              tileX = where.cell % 16 * 8;
    const int              tileY = where.cell / 16 * 8;
    for (int y = 0; y < 8; ++y) {
        for (int x = 0; x < 8; ++x) {
            sheet.indices[static_cast<std::size_t>((tileY + y) * sheet.width + tileX + x)] =
                tile[static_cast<std::size_t>(y * 8 + x)];
        }
    }

    const auto hand = render::raisedHandFromSheet(sheet);
    ASSERT_TRUE(hand.has_value());
    EXPECT_EQ(*hand, render::raisedHandFromTile(tile));

    EXPECT_FALSE(render::raisedHandFromSheet({}).has_value()) << "no image";
    retropp::LoadedImage small = sheet;
    small.height               = tileY + 7;
    EXPECT_FALSE(render::raisedHandFromSheet(small).has_value()) << "the tile is below it";
    retropp::LoadedImage colors = sheet;
    colors.kind                 = retropp::ImageColorKind::Rgba;
    EXPECT_FALSE(render::raisedHandFromSheet(colors).has_value()) << "no indices";
}

// ── The file ────────────────────────────────────────────────────────────────────────────────────────

// The saved picture reads back as the pixels it was made from, the transparent ones included.
TEST(WinnerRaisedHands, TheFileReadsBackAsThePicture) {
    const render::RaisedHandPixels  pixels = render::raisedHandFromTile(stairTile());
    const std::vector<std::uint8_t> png =
        kirpich::assets::winnerPicturePng(pixels, render::kRaisedHandWidth, render::kRaisedHandHeight);

    const retropp::LoadedImage image = retropp::loadPngFromMemory(png);
    ASSERT_EQ(image.width, 16);
    ASSERT_EQ(image.height, 8);
    ASSERT_EQ(image.kind, retropp::ImageColorKind::Indexed);
    ASSERT_EQ(image.indices.size(), pixels.size());
    for (std::size_t i = 0; i < pixels.size(); ++i) {
        EXPECT_EQ(image.indices[i], pixels[i]) << i;
    }
    EXPECT_NE(std::count(pixels.begin(), pixels.end(), kirpich::kTransparentPixel), 0);
}

// ── The sprites ─────────────────────────────────────────────────────────────────────────────────────

// With Mario's arms up, the picture stands where the left hand's object is and its mirror beside it, ending
// where the right hand's object does, each at the depth of the object it stands for.
TEST(WinnerRaisedHands, TheyStandWhereTheHandsObjectsAre) {
    const render::TileAtlas atlas = standInAtlas();
    GameContext             game  = armsUp(SerialRole::MASTER);
    ASSERT_EQ(game.spriteRenderer.slots[0].spriteId, SpriteId::JUMPING_LARGE_MARIO_2);

    const render::Sprites hands = render::WinnerRaisedHands(game, withIcon(true), true, atlas, kRamp);
    ASSERT_EQ(hands.size(), 2u);
    const kirpich::OamEntry& leftObject  = game.engine.oam[2];
    const kirpich::OamEntry& rightObject = game.engine.oam[10];
    const std::uint8_t handTile = kirpich::getSprite(SpriteId::JUMPING_LARGE_MARIO_2).parts[2].tile;
    ASSERT_EQ(leftObject.tile, handTile);
    ASSERT_EQ(rightObject.tile, handTile);

    EXPECT_EQ(hands[0].x, leftObject.x - render::kSpriteScreenOffsetX);
    EXPECT_EQ(hands[0].y, leftObject.y - render::kSpriteScreenOffsetY);
    EXPECT_FALSE(hands[0].flipX);
    EXPECT_EQ(hands[0].z, 37) << "the left hand's object's";

    EXPECT_EQ(hands[1].x, hands[0].x + 16) << "beside it";
    EXPECT_EQ(hands[1].x + 8, rightObject.x - render::kSpriteScreenOffsetX) << "its far half on the right hand";
    EXPECT_EQ(hands[1].y, hands[0].y);
    EXPECT_TRUE(hands[1].flipX) << "mirrored";
    EXPECT_EQ(hands[1].z, 29) << "the right hand's object's";

    for (const retropp::Sprite& hand : hands) {
        EXPECT_EQ(hand.atlas, *atlas.marioRaisedHand);
        EXPECT_EQ(hand.tile, 0);
        EXPECT_EQ(hand.size.width, 16);
        EXPECT_EQ(hand.size.height, 8);
        EXPECT_EQ(hand.palette, atlas.palettes[kRamp].content) << "the icon's palette";
        EXPECT_LT(hand.z, render::kWinnerIconZ) << "under the icon";
        EXPECT_GT(hand.z, render::kWinnerUnderArmsZ) << "over the shoulders";
    }
    EXPECT_NE(hands[0].key.value, hands[1].key.value);

    const render::Sprites icon =
        render::WinnerIcon(game, withIcon(true), {.id = {}, .uploaded = true}, atlas, kRamp);
    ASSERT_EQ(icon.size(), 1u);
    EXPECT_EQ(hands[0].x, icon[0].x - 8) << "one tile left of the icon";
    EXPECT_EQ(hands[0].y, icon[0].y - render::kMarioHeadDrop + 8) << "the second row of the body's tiles";
}

// The two objects that draw the cartridge's raised hands are named while the picture stands in for them, and
// the frame leaves them out.
TEST(WinnerRaisedHands, TheHandsOwnObjectsAreLeftOut) {
    const render::TileAtlas atlas = standInAtlas();
    GameContext             game  = armsUp(SerialRole::MASTER);

    const std::vector<std::size_t> hands = render::winnerHandObjects(game, withIcon(true), true, atlas);
    ASSERT_EQ(hands, (std::vector<std::size_t>{2, 10}));

    std::vector<retropp::Sprite> all;
    std::vector<retropp::Sprite> without;
    render::composeSprites(game.engine, game.oamSources, game.display.sheet, 0, render::TileAtlas{}, all);
    render::composeSprites(game.engine, game.oamSources, game.display.sheet, 0, render::TileAtlas{}, without,
                           kRamp, hands);
    for (const std::size_t i : hands) {
        const auto left = render::oamEntrySprite(game.engine, game.oamSources, i, game.display.sheet, 0, {});
        ASSERT_TRUE(left.has_value());
        EXPECT_TRUE(std::none_of(without.begin(), without.end(),
                                 [&](const retropp::Sprite& s) { return s.key.value == left->key.value; }))
            << i << " is left out";
    }
    EXPECT_EQ(without.size() + hands.size(), all.size()) << "and nothing else is";
}

// Nothing with the arms down, on Luigi, under one of the game's faces, without an icon of the player's own,
// without the picture loaded, once the objects are cleared, or on a defeat screen; and then the hands' own
// objects stay in the frame.
TEST(WinnerRaisedHands, WhenTheyAreNotDrawn) {
    const render::TileAtlas atlas = standInAtlas();
    GameContext             game  = armsUp(SerialRole::MASTER);
    ASSERT_FALSE(render::WinnerRaisedHands(game, withIcon(true), true, atlas, kRamp).empty());

    const auto nothing = [&](const GameContext& g, const TwoPlayerSide& own, bool wearsShoulders,
                             const render::TileAtlas& a, const char* why) {
        EXPECT_TRUE(render::WinnerRaisedHands(g, own, wearsShoulders, a, kRamp).empty()) << why;
        EXPECT_TRUE(render::winnerHandObjects(g, own, wearsShoulders, a).empty()) << why;
    };

    nothing(victory(SerialRole::MASTER), withIcon(true), true, atlas, "standing");
    nothing(armsUp(SerialRole::SLAVE), withIcon(true), true, atlas, "Luigi");
    nothing(game, withIcon(true), false, atlas, "a face");
    nothing(game, withIcon(false), true, atlas, "no icon");

    render::TileAtlas missing = atlas;
    missing.marioRaisedHand.reset();
    nothing(game, withIcon(true), true, missing, "not loaded");

    GameContext lost;
    lost.multiplayer = game.multiplayer;
    sys::initTwoPlayerDefeat(lost);
    nothing(lost, withIcon(true), true, atlas, "defeat");

    sys::clearOamObjects(game);
    nothing(game, withIcon(true), true, atlas, "cleared");
}
