// The player's icon as a picture - behavioral tests over the flat cells the canvas is drawn from
// (src/render/solid_cells.h), the icon's one sprite (src/render/components/profile_icon.h), and the faces read
// out of a tile sheet, one at a time (src/render/face_pixels.h) and as the icon library's
// (src/render/icon_library.h).
//
// Device-free: the sheets are built here, and the atlas is a plain value with distinguishable handles.

#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>

#include "data/misc.h"  // kMarioFaceObjects, kLuigiFaceObjects
#include "render/components/profile_icon.h"
#include "render/face_pixels.h"
#include "render/icon_library.h"
#include "render/solid_cells.h"
#include "render/tile_atlas.h"

namespace {

using kirpich::render::faceFromSheet;

// A gameplay sheet as the extractor writes one, sixteen tiles to a row, every pixel the lightest shade but for
// the face's two tiles: each of their pixels is its own column modulo 3, and the lower tile's top row is the
// darkest.
retropp::LoadedImage faceSheet() {
    retropp::LoadedImage sheet{.kind = retropp::ImageColorKind::Indexed, .width = 128, .height = 104};
    sheet.indices.assign(std::size_t{128} * 104, 3);
    for (const int tile : {0xAE - 0x30, 0xAF - 0x30}) {
        for (int row = 0; row < 8; ++row) {
            for (int col = 0; col < 8; ++col) {
                const bool dark = tile == 0xAF - 0x30 && row == 0;
                const auto at = static_cast<std::size_t>((tile / 16 * 8 + row) * 128 + tile % 16 * 8 + col);
                sheet.indices[at] = static_cast<std::uint8_t>(dark ? 0 : col % 3);
            }
        }
    }
    return sheet;
}

}  // namespace

TEST(ProfileIcon, EachSolidCellIsItsOwnShadeThroughout) {
    const auto sheet = kirpich::render::solidCellSheet();
    ASSERT_EQ(sheet.size(), 320u) << "five cells of 8 x 8";
    for (int y = 0; y < 8; ++y) {
        for (int x = 0; x < 32; ++x) {
            EXPECT_EQ(sheet[static_cast<std::size_t>(y * 40 + x)], x / 8) << x << "," << y;
        }
    }
}

// The transparent pixel's cell: squares of four, index 0 at the top left and index 1 beside it, which its own
// palette draws grey and white.
TEST(ProfileIcon, TheTransparentCellIsCheckered) {
    const auto sheet = kirpich::render::solidCellSheet();
    EXPECT_EQ(kirpich::render::kTransparentCell, kirpich::kTransparentPixel) << "a pixel's number is its cell";
    const auto pixel = [&](int x, int y) { return sheet[static_cast<std::size_t>(y * 40 + 32 + x)]; };
    EXPECT_EQ(pixel(0, 0), 0);
    EXPECT_EQ(pixel(3, 3), 0);
    EXPECT_EQ(pixel(4, 0), 1);
    EXPECT_EQ(pixel(0, 4), 1);
    EXPECT_EQ(pixel(4, 4), 0);
    EXPECT_EQ(pixel(7, 7), 0);

    using kirpich::render::kCheckerColors;
    EXPECT_EQ(kCheckerColors[0], (retropp::Rgba8{.r = 192, .g = 192, .b = 192, .a = 255})) << "grey";
    EXPECT_EQ(kCheckerColors[1], (retropp::Rgba8{.r = 255, .g = 255, .b = 255, .a = 255})) << "white";
}

TEST(ProfileIcon, IsOneSpriteOverItsSheetInTheViewersShades) {
    kirpich::render::TileAtlas atlas;
    atlas.palettes[3].content = static_cast<retropp::PaletteId>(2003);
    const kirpich::render::IconSheet sheet{.id = static_cast<retropp::AtlasId>(77), .uploaded = true};

    const auto icon = kirpich::render::ProfileIcon("me", 72, 28, sheet, atlas, 3);
    ASSERT_EQ(icon.size(), 1u);
    EXPECT_EQ(icon[0].key.value, "me");
    EXPECT_EQ(icon[0].x, 72);
    EXPECT_EQ(icon[0].y, 28);
    EXPECT_EQ(icon[0].size.width, 16);
    EXPECT_EQ(icon[0].size.height, 16);
    EXPECT_EQ(icon[0].atlas, sheet.id);
    EXPECT_EQ(icon[0].tile, 0);
    EXPECT_EQ(icon[0].palette, atlas.palettes[3].content) << "opaque: the content palette has no hole";
}

TEST(ProfileIcon, WithNothingUploadedDrawsNothing) {
    EXPECT_TRUE(kirpich::render::ProfileIcon("me", 0, 0, {}, {}, 0).empty());
}

// The upper tile over the lower one, each beside its mirror image.
TEST(ProfileIcon, TheFaceIsReadQuarterByQuarter) {
    const auto face = faceFromSheet(faceSheet(), kirpich::kMarioFaceObjects);
    ASSERT_TRUE(face.has_value());
    for (int y = 0; y < 16; ++y) {
        for (int x = 0; x < 16; ++x) {
            const int from = x < 8 ? x : 15 - x;
            EXPECT_EQ((*face)[static_cast<std::size_t>(y * 16 + x)], y == 8 ? 0 : from % 3) << x << "," << y;
        }
    }
}

TEST(ProfileIcon, AnIndexPastTheLightestShadeReadsAsTheLightest) {
    retropp::LoadedImage sheet = faceSheet();
    for (std::uint8_t& index : sheet.indices) index = 9;
    const auto face = faceFromSheet(sheet, kirpich::kMarioFaceObjects);
    ASSERT_TRUE(face.has_value());
    EXPECT_TRUE(std::all_of(face->begin(), face->end(), [](std::uint8_t p) { return p == kirpich::kLightestShade; }))
        << "a face has no transparent pixels";
}

TEST(ProfileIcon, AnImageThatCannotHoldTheFaceGivesNone) {
    EXPECT_FALSE(faceFromSheet({}, kirpich::kMarioFaceObjects).has_value()) << "no image";

    retropp::LoadedImage small = faceSheet();
    small.height               = 56;
    small.indices.resize(std::size_t{128} * 56);
    EXPECT_FALSE(faceFromSheet(small, kirpich::kMarioFaceObjects).has_value()) << "the tiles are below it";

    retropp::LoadedImage color = faceSheet();
    color.kind                 = retropp::ImageColorKind::Rgba;
    EXPECT_FALSE(faceFromSheet(color, kirpich::kMarioFaceObjects).has_value());

    auto elsewhere    = kirpich::kMarioFaceObjects;
    elsewhere[3].tile = 0x05;  // a letter, which is on the font's sheet
    EXPECT_FALSE(faceFromSheet(faceSheet(), elsewhere).has_value());

    auto outside = kirpich::kMarioFaceObjects;
    outside[1].x = static_cast<std::uint8_t>(outside[0].x + 9);
    EXPECT_FALSE(faceFromSheet(faceSheet(), outside).has_value());
}

// Mario's face and then Luigi's, each read as faceFromSheet reads it, or no library at all. Luigi's two tiles are
// painted one shade here, so the two faces cannot be taken for each other.
TEST(ProfileIcon, TheLibraryIsMariosFaceThenLuigis) {
    retropp::LoadedImage sheet = faceSheet();
    for (const kirpich::OamObject& object : kirpich::kLuigiFaceObjects) {
        const int tile = object.tile - 0x30;
        for (int row = 0; row < 8; ++row) {
            for (int col = 0; col < 8; ++col) {
                sheet.indices[static_cast<std::size_t>((tile / 16 * 8 + row) * 128 + tile % 16 * 8 + col)] =
                    static_cast<std::uint8_t>(col < 4 ? 1 : 2);
            }
        }
    }
    const auto icons = kirpich::render::libraryIcons(sheet);
    ASSERT_EQ(icons.size(), 2u);
    EXPECT_EQ(icons[0], faceFromSheet(sheet, kirpich::kMarioFaceObjects));
    EXPECT_EQ(icons[1], faceFromSheet(sheet, kirpich::kLuigiFaceObjects));
    for (int x = 0; x < 16; ++x) {
        EXPECT_EQ(icons[1][static_cast<std::size_t>(x)], x < 4 || x >= 12 ? 1 : 2) << "mirrored at " << x;
    }

    EXPECT_TRUE(kirpich::render::libraryIcons({}).empty());
}
