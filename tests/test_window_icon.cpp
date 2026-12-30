// The window's icon on Linux - behavioral tests over src/assets/window_icon.h: the picture the game sets, and how a
// PNG becomes the four bytes a pixel SDL takes.
//
// Device-free: no window is made, so setWindowIcon's SDL call is not run here. The game's picture is read from the
// checkout (KIRPICH_PROJECT_ROOT), where scripts/make-app-icons.sh writes it.

#include <gtest/gtest.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <optional>
#include <vector>

#include "assets/png_writer.h"
#include "assets/window_icon.h"
#include "png_test_support.h"

namespace {

using kirpich::assets::PngColor;
using kirpich::assets::WindowIcon;
using kirpich::assets::windowIconFromPng;

// The alpha of the pixel at (x, y).
std::uint8_t alphaAt(const WindowIcon& icon, int x, int y) {
    return icon.rgba[(static_cast<std::size_t>(y) * static_cast<std::size_t>(icon.width) + static_cast<std::size_t>(x)) * 4 + 3];
}

}  // namespace

TEST(WindowIcon, TheGamesPictureIsTwoHundredFiftySixSquareWithItsCornersClear) {
    const std::filesystem::path path =
        std::filesystem::path{KIRPICH_PROJECT_ROOT} / "app-icon" / "linux" / "kirpich-window-icon.png";
    std::ifstream                   file{path, std::ios::binary};
    ASSERT_TRUE(file) << path;
    const std::vector<std::uint8_t> png{std::istreambuf_iterator<char>{file}, std::istreambuf_iterator<char>{}};

    const std::optional<WindowIcon> icon = windowIconFromPng(png);
    ASSERT_TRUE(icon.has_value());
    EXPECT_EQ(icon->width, 256);
    EXPECT_EQ(icon->height, 256);
    EXPECT_EQ(icon->rgba.size(), std::size_t{256 * 256 * 4});
    for (const auto& [x, y] : std::array<std::array<int, 2>, 4>{{{0, 0}, {255, 0}, {0, 255}, {255, 255}}}) {
        EXPECT_EQ(alphaAt(*icon, x, y), 0) << "the corner at " << x << ", " << y << " is clear";
    }
    EXPECT_EQ(alphaAt(*icon, 128, 128), 255) << "the middle is solid";
}

TEST(WindowIcon, ATruecolorPictureKeepsItsChannelsAndItsAlpha) {
    // Two pixels, one row: 8 bits a channel with alpha, then the same colors at 16 bits a channel.
    const std::optional<WindowIcon> eight =
        windowIconFromPng(png_test::encode(6, 8, 2, 1, {{10, 20, 30, 255, 200, 150, 100, 0}}));
    ASSERT_TRUE(eight.has_value());
    EXPECT_EQ(*eight, (WindowIcon{.width = 2, .height = 1, .rgba = {10, 20, 30, 255, 200, 150, 100, 0}}));

    const std::optional<WindowIcon> sixteen = windowIconFromPng(
        png_test::encode(6, 16, 1, 1, {{0x0A, 0xFF, 0x14, 0x00, 0x1E, 0x80, 0x7F, 0xFF}}));
    ASSERT_TRUE(sixteen.has_value());
    EXPECT_EQ(sixteen->rgba, (std::vector<std::uint8_t>{0x0A, 0x14, 0x1E, 0x7F})) << "each channel's high byte";

    const std::optional<WindowIcon> opaque = windowIconFromPng(png_test::encode(2, 8, 1, 1, {{1, 2, 3}}));
    ASSERT_TRUE(opaque.has_value());
    EXPECT_EQ(opaque->rgba, (std::vector<std::uint8_t>{1, 2, 3, 255})) << "a picture with no alpha is solid";
}

TEST(WindowIcon, APalettedPictureIsReadThroughItsPaletteAndItsAlphas) {
    const std::array<PngColor, 2> palette{PngColor{.r = 1, .g = 2, .b = 3, .a = 255},
                                          PngColor{.r = 200, .g = 100, .b = 50, .a = 0}};
    const std::optional<WindowIcon> icon =
        windowIconFromPng(kirpich::assets::writeIndexedPng({0, 1, 1, 0}, 2, 2, palette));
    ASSERT_TRUE(icon.has_value());
    EXPECT_EQ(*icon, (WindowIcon{.width  = 2,
                                 .height = 2,
                                 .rgba   = {1, 2, 3, 255, 200, 100, 50, 0, 200, 100, 50, 0, 1, 2, 3, 255}}));
}

TEST(WindowIcon, WhatIsNotAColorPictureIsNotAnIcon) {
    EXPECT_FALSE(windowIconFromPng(std::vector<std::uint8_t>{})) << "no bytes";
    const std::vector<std::uint8_t> words{'n', 'o', 't', ' ', 'a', ' ', 'p', 'n', 'g'};
    EXPECT_FALSE(windowIconFromPng(words)) << "not a PNG";
    EXPECT_FALSE(windowIconFromPng(kirpich::assets::writeGreyscalePng({0, 1, 2, 3}, 2, 2, 2))) << "grayscale";
    EXPECT_FALSE(windowIconFromPng(png_test::encode(3, 8, 1, 1, {{2}}, {{"PLTE", {0, 0, 0, 255, 255, 255}}})))
        << "an index past the palette";
}
