// The shoulders the big winner of a victory screen wears under a player's own icon: the picture made from a face
// (src/render/shoulders_pixels.h), the file it is saved as (src/assets/winner_pictures.h), the mark the icon library's
// faces carry (src/render/icon_library.h), and the sprite the frame draws (WinnerShoulders,
// src/render/two_player_names.h).
//
// Device-free: the faces are stand-ins built here, and the atlas a plain value with distinguishable handles.

#include <gtest/gtest.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <vector>

#include <retropp/image.h>  // loadPngFromMemory

#include <kirpich/game_state.h>
#include <kirpich/serial_role.h>
#include <kirpich/sprite_id.h>

#include "assets/winner_pictures.h"
#include "render/icon_library.h"
#include "render/shoulders_pixels.h"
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

using kirpich::ProfileIcon;
using kirpich::SerialRole;
using kirpich::SpriteId;
using kirpich::systems::GameContext;
using kirpich::systems::TwoPlayerSide;
namespace render = kirpich::render;
namespace sys    = kirpich::systems;

constexpr std::uint8_t kRamp = 2;

// A face whose every pixel says where it is: shade (x + y) % 4, so a row taken from the wrong place is seen.
ProfileIcon stairFace() {
    ProfileIcon face{};
    for (int y = 0; y < 16; ++y) {
        for (int x = 0; x < 16; ++x) {
            face[static_cast<std::size_t>(y * 16 + x)] = static_cast<std::uint8_t>((x + y) % 4);
        }
    }
    return face;
}

std::uint8_t at(const render::ShouldersPixels& pixels, int x, int y) {
    return pixels[static_cast<std::size_t>(y * render::kShouldersWidth + x)];
}

render::TileAtlas standInAtlas() {
    render::TileAtlas atlas;
    atlas.palettes[kRamp].content = static_cast<retropp::PaletteId>(33);
    atlas.marioShoulders          = static_cast<retropp::AtlasId>(51);
    atlas.luigiShoulders          = static_cast<retropp::AtlasId>(52);
    atlas.luigiArmsUpShoulders    = static_cast<retropp::AtlasId>(53);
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

}  // namespace

// ── The picture ─────────────────────────────────────────────────────────────────────────────────────

// Each row is its face row, the dark shade drawn light, under the row's art; a row with no face row is its art.
TEST(WinnerShoulders, ThePictureIsTheBottomOfTheFace) {
    struct Picture {
        render::Shoulders           who;
        render::ShouldersPose       pose;
        const render::ShouldersArt& art;
    };
    const ProfileIcon face = stairFace();
    for (const Picture& picture : {
             Picture{render::Shoulders::MARIO, render::ShouldersPose::STANDING, render::kMarioShouldersArt},
             Picture{render::Shoulders::LUIGI, render::ShouldersPose::STANDING, render::kLuigiShouldersArt},
             Picture{render::Shoulders::LUIGI, render::ShouldersPose::ARMS_UP, render::kLuigiArmsUpShouldersArt},
         }) {
        const render::ShouldersPixels pixels = render::shouldersFromFace(face, picture.who, picture.pose);
        for (int y = 0; y < 8; ++y) {
            const render::ShouldersRow& row = picture.art[static_cast<std::size_t>(y)];
            for (int x = 0; x < 16; ++x) {
                const char drawn = row.art[static_cast<std::size_t>(x)];
                const int  lent  = (x + row.faceRow) % 4;  // the stair face's pixel on that row
                const int  want  = drawn != '.' ? drawn - '0' : lent == 1 ? 2 : lent;
                EXPECT_EQ(at(pixels, x, y), want) << x << "," << y;
            }
        }
    }
}

// The rows each picture lends: Mario's skip the face's row 12, Luigi's take 11 to 15; above them, Mario's are
// transparent and Luigi's the lightest shade.
TEST(WinnerShoulders, EachPictureLendsItsOwnRows) {
    const auto lends = [](const render::ShouldersArt& art) {
        std::vector<int> rows;
        for (const render::ShouldersRow& row : art) {
            rows.push_back(row.faceRow);
        }
        return rows;
    };
    const int none = render::kNoFaceRow;
    EXPECT_EQ(lends(render::kMarioShouldersArt), (std::vector<int>{none, none, none, none, 11, 13, 14, 15}));
    EXPECT_EQ(lends(render::kLuigiShouldersArt), (std::vector<int>{none, none, none, 11, 12, 13, 14, 15}));
    EXPECT_EQ(lends(render::kLuigiArmsUpShouldersArt), lends(render::kLuigiShouldersArt));

    const render::ShouldersPixels mario =
        render::shouldersFromFace(stairFace(), render::Shoulders::MARIO, render::ShouldersPose::STANDING);
    const render::ShouldersPixels luigi =
        render::shouldersFromFace(stairFace(), render::Shoulders::LUIGI, render::ShouldersPose::STANDING);
    for (int x = 0; x < 16; ++x) {
        for (int y = 0; y < 3; ++y) {
            EXPECT_EQ(at(mario, x, y), kirpich::kTransparentPixel) << x << "," << y;
            EXPECT_EQ(at(luigi, x, y), kirpich::kLightestShade) << x << "," << y;
        }
    }
}

// Where the art names a pixel, the face's pixel is not used.
TEST(WinnerShoulders, TheArtIsDrawnOverTheFace) {
    ProfileIcon dark{};
    dark.fill(0);
    ProfileIcon light{};
    light.fill(kirpich::kLightestShade);
    const render::ShouldersPixels overDark =
        render::shouldersFromFace(dark, render::Shoulders::MARIO, render::ShouldersPose::STANDING);
    const render::ShouldersPixels overLight =
        render::shouldersFromFace(light, render::Shoulders::MARIO, render::ShouldersPose::STANDING);
    EXPECT_EQ(at(overDark, 1, 4), kirpich::kTransparentPixel) << "the art's '4' at the top of the shoulders";
    EXPECT_EQ(at(overLight, 6, 4), 0) << "the art's '0'";
    EXPECT_EQ(at(overDark, 3, 4), 0) << "kept from the face";
    EXPECT_EQ(at(overLight, 3, 4), 3) << "kept from the face";
}

// The two characters' art differ, so each is made from its own.
TEST(WinnerShoulders, MarioAndLuigiAreDrawnApart) {
    const ProfileIcon face = stairFace();
    EXPECT_NE(render::shouldersFromFace(face, render::Shoulders::MARIO, render::ShouldersPose::STANDING),
              render::shouldersFromFace(face, render::Shoulders::LUIGI, render::ShouldersPose::STANDING));
}

// Luigi's arms-up picture is his standing one with the bottom row's two outer pixels transparent; Mario wears
// one picture in both poses.
TEST(WinnerShoulders, LuigisArmsUpPictureOpensTheBottomCorners) {
    const ProfileIcon             face     = stairFace();
    const render::ShouldersPixels standing =
        render::shouldersFromFace(face, render::Shoulders::LUIGI, render::ShouldersPose::STANDING);
    const render::ShouldersPixels armsUp =
        render::shouldersFromFace(face, render::Shoulders::LUIGI, render::ShouldersPose::ARMS_UP);
    for (int y = 0; y < 8; ++y) {
        for (int x = 0; x < 16; ++x) {
            const bool corner = y == 7 && (x == 0 || x == 15);
            if (corner) {
                EXPECT_EQ(at(armsUp, x, y), kirpich::kTransparentPixel) << x << "," << y;
                EXPECT_NE(at(standing, x, y), kirpich::kTransparentPixel) << x << "," << y;
            } else {
                EXPECT_EQ(at(armsUp, x, y), at(standing, x, y)) << x << "," << y;
            }
        }
    }
    EXPECT_EQ(render::shouldersFromFace(face, render::Shoulders::MARIO, render::ShouldersPose::ARMS_UP),
              render::shouldersFromFace(face, render::Shoulders::MARIO, render::ShouldersPose::STANDING));
}

// ── The file ────────────────────────────────────────────────────────────────────────────────────────

// The saved picture reads back as the pixels it was made from, its transparent pixels included, with the four
// greys and a transparent fifth entry as its palette.
TEST(WinnerShoulders, TheFileReadsBackAsThePicture) {
    const render::ShouldersPixels pixels =
        render::shouldersFromFace(stairFace(), render::Shoulders::LUIGI, render::ShouldersPose::ARMS_UP);
    ASSERT_EQ(std::count(pixels.begin(), pixels.end(), kirpich::kTransparentPixel), 2);
    const std::vector<std::uint8_t> png = kirpich::assets::winnerPicturePng(pixels, render::kShouldersWidth, render::kShouldersHeight);

    const retropp::LoadedImage image = retropp::loadPngFromMemory(png);
    ASSERT_EQ(image.width, 16);
    ASSERT_EQ(image.height, 8);
    ASSERT_EQ(image.kind, retropp::ImageColorKind::Indexed);
    ASSERT_EQ(image.indices.size(), pixels.size());
    for (std::size_t i = 0; i < pixels.size(); ++i) {
        EXPECT_EQ(image.indices[i], pixels[i]) << i;
    }
}

// ── The library's mark ──────────────────────────────────────────────────────────────────────────────

// The game's own faces wear no shoulders; any other icon does, one drawn from a face included.
TEST(WinnerShoulders, TheLibrarysFacesWearNone) {
    render::IconLibrary library;
    library.icons          = {stairFace(), kirpich::blankProfileIcon()};
    library.wearsShoulders = {false, false};
    EXPECT_FALSE(render::iconWearsShoulders(library, stairFace()));
    EXPECT_FALSE(render::iconWearsShoulders(library, kirpich::blankProfileIcon()));

    ProfileIcon drawn = stairFace();
    drawn[0]          = kirpich::kTransparentPixel;
    EXPECT_TRUE(render::iconWearsShoulders(library, drawn)) << "a face drawn on is the player's own";
    EXPECT_TRUE(render::iconWearsShoulders(render::IconLibrary{}, stairFace())) << "an empty library marks nothing";

    library.wearsShoulders = {true, false};
    EXPECT_TRUE(render::iconWearsShoulders(library, stairFace())) << "an icon the library lets wear them";
}

// ── The sprite ──────────────────────────────────────────────────────────────────────────────────────

// Standing, the shoulders are under the icon's lower half and over every object, Mario's on the master's copy and
// Luigi's on the slave's; with the arms up they go under the big winner's objects, Luigi's arms-up picture on
// his.
TEST(WinnerShoulders, TheyStandUnderTheIcon) {
    const render::TileAtlas atlas = standInAtlas();
    for (const SerialRole role : {SerialRole::MASTER, SerialRole::SLAVE}) {
        GameContext game  = victory(role);
        const bool  mario = role == SerialRole::MASTER;
        const int   drop  = mario ? 4 : 0;

        const render::Sprites standing = render::WinnerShoulders(game, withIcon(true), true, atlas, kRamp);
        ASSERT_EQ(standing.size(), 1u);
        EXPECT_EQ(standing[0].atlas, mario ? *atlas.marioShoulders : *atlas.luigiShoulders);
        EXPECT_EQ(standing[0].x, 89) << "the icon's";
        EXPECT_EQ(standing[0].y, 65 + drop + 8) << "eight under the icon's top";
        EXPECT_EQ(standing[0].size.width, 16);
        EXPECT_EQ(standing[0].size.height, 8);
        EXPECT_EQ(standing[0].tile, 0);
        EXPECT_EQ(standing[0].palette, atlas.palettes[kRamp].content) << "the icon's palette";
        EXPECT_EQ(standing[0].z, render::kWinnerShouldersZ);
        EXPECT_GT(standing[0].z, 39) << "over every object";
        EXPECT_LT(standing[0].z, render::kWinnerIconZ) << "under the icon";

        nextPose(game);
        const SpriteId pose = game.spriteRenderer.slots[0].spriteId;
        ASSERT_TRUE(pose == SpriteId::JUMPING_LARGE_MARIO_2 || pose == SpriteId::JUMPING_LARGE_LUIGI_2)
            << "the arms are up";
        const render::Sprites armsUp = render::WinnerShoulders(game, withIcon(true), true, atlas, kRamp);
        ASSERT_EQ(armsUp.size(), 1u);
        EXPECT_EQ(armsUp[0].atlas, mario ? *atlas.marioShoulders : *atlas.luigiArmsUpShoulders);
        EXPECT_EQ(armsUp[0].x, 89) << "the icon's";
        EXPECT_EQ(armsUp[0].y, 49 + drop + 8);
        EXPECT_EQ(armsUp[0].size.width, 16);
        EXPECT_EQ(armsUp[0].size.height, 8);
        EXPECT_EQ(armsUp[0].palette, atlas.palettes[kRamp].content) << "the icon's palette";
        EXPECT_EQ(armsUp[0].z, render::kWinnerUnderArmsZ);
        EXPECT_LT(armsUp[0].z, 24) << "under the big winner's lowest object";
        EXPECT_NE(armsUp[0].key.value, standing[0].key.value) << "it arrives, as the body does";

        const render::Sprites icon = render::WinnerIcon(game, withIcon(true), {.id = {}, .uploaded = true}, atlas,
                                                        kRamp);
        ASSERT_EQ(icon.size(), 1u);
        EXPECT_EQ(armsUp[0].y, icon[0].y + render::kShouldersBelowIcon) << "with the icon";
    }
}

// While the icon stands in for the head, the four objects that draw the cartridge's head - the column beside the
// middle in each half, its upper and lower tile - are named, on Mario's screen and on Luigi's, in either pose.
TEST(WinnerShoulders, TheCartridgesHeadIsLeftOutUnderTheIcon) {
    const render::IconSheet sheet{.id = static_cast<retropp::AtlasId>(7), .uploaded = true};
    for (const SerialRole role : {SerialRole::MASTER, SerialRole::SLAVE}) {
        GameContext game = victory(role);
        for (int pose = 0; pose < 2; ++pose) {
            const std::vector<std::size_t> head = render::winnerHeadObjects(game, withIcon(true), sheet);
            ASSERT_EQ(head, (std::vector<std::size_t>{1, 3, 9, 11})) << "pose " << pose;

            const int top = game.engine.oam[1].y;
            for (const std::size_t i : head) {
                const kirpich::OamEntry& entry = game.engine.oam[i];
                const int x = entry.x - render::kSpriteScreenOffsetX;
                EXPECT_TRUE(x == 89 || x == 97) << i << ": the head's two columns";
                EXPECT_TRUE(entry.y == top || entry.y == top + 8) << i << ": its two rows";
            }

            std::vector<retropp::Sprite> all;
            std::vector<retropp::Sprite> without;
            render::composeSprites(game.engine, game.oamSources, game.display.sheet, 0, render::TileAtlas{}, all);
            render::composeSprites(game.engine, game.oamSources, game.display.sheet, 0, render::TileAtlas{},
                                   without, kRamp, head);
            for (const std::size_t i : head) {
                const auto left =
                    render::oamEntrySprite(game.engine, game.oamSources, i, game.display.sheet, 0, {});
                ASSERT_TRUE(left.has_value());
                EXPECT_TRUE(std::none_of(without.begin(), without.end(),
                                         [&](const retropp::Sprite& s) { return s.key.value == left->key.value; }))
                    << i << " is left out";
            }
            EXPECT_EQ(without.size() + head.size(), all.size()) << "and nothing else is";
            nextPose(game);
        }

        EXPECT_TRUE(render::winnerHeadObjects(game, withIcon(false), sheet).empty()) << "no icon";
        EXPECT_TRUE(render::winnerHeadObjects(game, withIcon(true), {}).empty()) << "no sheet uploaded";
        GameContext lost;
        lost.multiplayer = game.multiplayer;
        sys::initTwoPlayerDefeat(lost);
        EXPECT_TRUE(render::winnerHeadObjects(lost, withIcon(true), sheet).empty()) << "defeat";
    }
}

// Nothing without an icon of the player's own, under one of the game's faces, without the picture loaded, once
// the objects are cleared, or on a defeat screen.
TEST(WinnerShoulders, WhenTheyAreNotWorn) {
    const render::TileAtlas atlas = standInAtlas();
    GameContext             game  = victory(SerialRole::MASTER);
    ASSERT_FALSE(render::WinnerShoulders(game, withIcon(true), true, atlas, kRamp).empty());

    EXPECT_TRUE(render::WinnerShoulders(game, withIcon(false), true, atlas, kRamp).empty()) << "no icon";
    EXPECT_TRUE(render::WinnerShoulders(game, withIcon(true), false, atlas, kRamp).empty()) << "a face";

    render::TileAtlas missing = atlas;
    missing.marioShoulders.reset();
    EXPECT_TRUE(render::WinnerShoulders(game, withIcon(true), true, missing, kRamp).empty()) << "not loaded";

    // Luigi's arms-up picture is his alone in that pose: without it he wears none with his arms up, and his
    // standing ones still stand.
    render::TileAtlas noArmsUp = atlas;
    noArmsUp.luigiArmsUpShoulders.reset();
    GameContext luigi = victory(SerialRole::SLAVE);
    EXPECT_FALSE(render::WinnerShoulders(luigi, withIcon(true), true, noArmsUp, kRamp).empty()) << "standing";
    nextPose(luigi);
    EXPECT_TRUE(render::WinnerShoulders(luigi, withIcon(true), true, noArmsUp, kRamp).empty()) << "arms up";
    EXPECT_FALSE(render::WinnerShoulders(luigi, withIcon(true), true, atlas, kRamp).empty()) << "arms up, loaded";

    GameContext lost;
    lost.multiplayer = game.multiplayer;
    sys::initTwoPlayerDefeat(lost);
    EXPECT_TRUE(render::WinnerShoulders(lost, withIcon(true), true, atlas, kRamp).empty()) << "defeat";

    sys::clearOamObjects(game);
    EXPECT_TRUE(render::WinnerShoulders(game, withIcon(true), true, atlas, kRamp).empty()) << "cleared";
}
