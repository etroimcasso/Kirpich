// The icon as a picture file - behavioral tests over src/assets/icon_file.h: the PNG `export icon` writes, the PNGs
// `import icon` reads and the ones it refuses, the `.png` suffix, and the file written and read back.
//
// Device-free. The PNGs of kinds the port never writes - truecolor, 4- and 8-bit grayscale, grayscale with alpha or
// with a transparent color, 16-bit - are built here by a small encoder of the test's own, with stored deflate
// blocks; the file cases use a temporary directory that is removed afterwards.

#include <gtest/gtest.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <retropp/image.h>

#include "assets/icon_file.h"
#include "assets/png_writer.h"
#include "state/player_profile.h"

namespace {

using kirpich::ProfileIcon;
using kirpich::blankProfileIcon;
using kirpich::kTransparentPixel;
using kirpich::assets::iconFromPng;
using kirpich::assets::iconPng;
using kirpich::assets::PngColor;
using kirpich::assets::withPngSuffix;

constexpr int kSide = kirpich::kProfileIconSide;

// An icon with every shade and transparency in it.
ProfileIcon everyShade() {
    ProfileIcon icon = blankProfileIcon();
    for (std::size_t i = 0; i < icon.size(); ++i) icon[i] = static_cast<std::uint8_t>((i * 7 + i / 16) % 5);
    return icon;
}

// ── A PNG encoder of the test's own ──────────────────────────────────────────────────────────────

std::uint32_t crc32(const std::vector<std::uint8_t>& bytes, std::size_t from) {
    std::uint32_t crc = 0xFFFFFFFFu;
    for (std::size_t i = from; i < bytes.size(); ++i) {
        crc ^= bytes[i];
        for (int bit = 0; bit < 8; ++bit) crc = (crc >> 1) ^ (0xEDB88320u & (0u - (crc & 1u)));
    }
    return ~crc;
}

void put32(std::vector<std::uint8_t>& out, std::uint32_t value) {
    for (const int shift : {24, 16, 8, 0}) out.push_back(static_cast<std::uint8_t>(value >> shift));
}

void chunk(std::vector<std::uint8_t>& png, std::string_view type, const std::vector<std::uint8_t>& data) {
    put32(png, static_cast<std::uint32_t>(data.size()));
    const std::size_t start = png.size();
    png.insert(png.end(), type.begin(), type.end());
    png.insert(png.end(), data.begin(), data.end());
    std::vector<std::uint8_t> covered(png.begin() + static_cast<std::ptrdiff_t>(start), png.end());
    put32(png, crc32(covered, 0));
}

// A PNG of `colorType` at `bitDepth`, `width` x `height`, whose rows are `rows` (each without its filter byte),
// with `before` chunks ahead of the picture's data.
std::vector<std::uint8_t> encode(std::uint8_t colorType, std::uint8_t bitDepth, int width, int height,
                                 const std::vector<std::vector<std::uint8_t>>& rows,
                                 const std::vector<std::pair<std::string, std::vector<std::uint8_t>>>& before = {}) {
    std::vector<std::uint8_t> png{0x89, 'P', 'N', 'G', '\r', '\n', 0x1A, '\n'};
    std::vector<std::uint8_t> header;
    put32(header, static_cast<std::uint32_t>(width));
    put32(header, static_cast<std::uint32_t>(height));
    header.insert(header.end(), {bitDepth, colorType, 0, 0, 0});
    chunk(png, "IHDR", header);
    for (const auto& [type, data] : before) chunk(png, type, data);

    std::vector<std::uint8_t> raw;
    for (const auto& row : rows) {
        raw.push_back(0);
        raw.insert(raw.end(), row.begin(), row.end());
    }
    std::vector<std::uint8_t> zlib{0x78, 0x01, 0x01};
    zlib.push_back(static_cast<std::uint8_t>(raw.size()));
    zlib.push_back(static_cast<std::uint8_t>(raw.size() >> 8));
    zlib.push_back(static_cast<std::uint8_t>(~raw.size()));
    zlib.push_back(static_cast<std::uint8_t>(~raw.size() >> 8));
    zlib.insert(zlib.end(), raw.begin(), raw.end());
    std::uint32_t a = 1;
    std::uint32_t b = 0;
    for (const std::uint8_t byte : raw) {
        a = (a + byte) % 65521;
        b = (b + a) % 65521;
    }
    put32(zlib, (b << 16) | a);
    chunk(png, "IDAT", zlib);
    chunk(png, "IEND", {});
    return png;
}

// A 16 x 16 picture whose every pixel is the same bytes.
std::vector<std::vector<std::uint8_t>> flatRows(const std::vector<std::uint8_t>& pixel, int width = kSide,
                                                int height = kSide) {
    std::vector<std::uint8_t> row;
    for (int x = 0; x < width; ++x) row.insert(row.end(), pixel.begin(), pixel.end());
    return std::vector<std::vector<std::uint8_t>>(static_cast<std::size_t>(height), row);
}

// Sixteen 16-pixel rows of one 8-bit sample a pixel, the sample being the row's own.
std::vector<std::vector<std::uint8_t>> rowsOfSamples(const std::array<std::uint8_t, kSide>& samples) {
    std::vector<std::vector<std::uint8_t>> rows;
    for (const std::uint8_t sample : samples) rows.emplace_back(kSide, sample);
    return rows;
}

ProfileIcon read(const std::vector<std::uint8_t>& png) {
    const std::optional<ProfileIcon> icon = iconFromPng(png);
    EXPECT_TRUE(icon.has_value());
    return icon.value_or(blankProfileIcon());
}

class TempDir {
public:
    // `name` is the case's own, so cases run side by side never share a folder.
    explicit TempDir(std::string_view name)
        : root_(std::filesystem::temp_directory_path() / ("kirpich-icon-file-" + std::string{name})) {
        std::filesystem::remove_all(root_);
        std::filesystem::create_directories(root_);
    }
    ~TempDir() { std::filesystem::remove_all(root_); }
    TempDir(const TempDir&)            = delete;
    TempDir& operator=(const TempDir&) = delete;

    [[nodiscard]] const std::filesystem::path& path() const { return root_; }

private:
    std::filesystem::path root_;
};

}  // namespace

// ── Written ─────────────────────────────────────────────────────────────────────────────────────

TEST(IconFile, AnExportedIconReadsBackPixelForPixel) {
    const ProfileIcon icon = everyShade();
    EXPECT_EQ(iconFromPng(iconPng(icon)), icon);
    EXPECT_EQ(iconFromPng(iconPng(blankProfileIcon())), blankProfileIcon());
}

TEST(IconFile, AnExportIsSixteenSquareInFourGreysAndATransparentFifth) {
    const retropp::LoadedImage image = retropp::loadPngFromMemory(iconPng(everyShade()));
    EXPECT_EQ(image.kind, retropp::ImageColorKind::Indexed);
    EXPECT_EQ(image.width, 16);
    EXPECT_EQ(image.height, 16);
    ASSERT_EQ(image.palette.size(), 5u);
    const std::array<std::uint8_t, 4> greys{0, 85, 170, 255};
    for (std::size_t shade = 0; shade < greys.size(); ++shade) {
        EXPECT_EQ(image.palette[shade], (retropp::Rgba8{greys[shade], greys[shade], greys[shade], 255})) << shade;
    }
    EXPECT_EQ(image.palette[kTransparentPixel].a, 0);
    const ProfileIcon icon = everyShade();
    EXPECT_EQ(image.indices, std::vector<std::uint8_t>(icon.begin(), icon.end()));
}

// ── Read ────────────────────────────────────────────────────────────────────────────────────────

TEST(IconFile, ATwoBitGrayscaleFileHoldsTheShades) {
    std::vector<std::uint8_t> samples(kirpich::kProfileIconPixels);
    for (std::size_t i = 0; i < samples.size(); ++i) samples[i] = static_cast<std::uint8_t>(i % 4);
    const ProfileIcon icon = read(kirpich::assets::writeGreyscalePng(samples, kSide, kSide, 2));
    EXPECT_EQ(std::vector<std::uint8_t>(icon.begin(), icon.end()), samples);
}

TEST(IconFile, AOneBitFileIsBlackAndWhite) {
    std::vector<std::uint8_t> samples(kirpich::kProfileIconPixels);
    for (std::size_t i = 0; i < samples.size(); ++i) samples[i] = static_cast<std::uint8_t>(i % 2);
    const ProfileIcon icon = read(kirpich::assets::writeGreyscalePng(samples, kSide, kSide, 1));
    for (std::size_t i = 0; i < icon.size(); ++i) {
        EXPECT_EQ(icon[i], samples[i] == 0 ? 0 : kirpich::kLightestShade) << i;
    }
}

TEST(IconFile, AnEightBitGrayscaleFileReadsByNearestGrey) {
    const std::array<std::uint8_t, kSide> samples{0, 42, 43, 85, 127, 128, 170, 212, 213, 255, 1, 84, 86, 169, 171, 254};
    const std::array<std::uint8_t, kSide> shades{0, 0, 1, 1, 1, 2, 2, 2, 3, 3, 0, 1, 1, 2, 2, 3};
    const ProfileIcon icon = read(encode(0, 8, kSide, kSide, rowsOfSamples(samples)));
    for (int y = 0; y < kSide; ++y) {
        EXPECT_EQ(icon[static_cast<std::size_t>(y * kSide)], shades[static_cast<std::size_t>(y)]) << samples[y];
        EXPECT_EQ(icon[static_cast<std::size_t>(y * kSide + 15)], shades[static_cast<std::size_t>(y)]);
    }
}

TEST(IconFile, AFourBitGrayscaleFileReadsInSixteenths) {
    // Samples 0-15 are the greys 0, 17, ... 255: 0 to 34 are nearest 0, 51 to 119 nearest 85, 136 to 204 nearest
    // 170, and 221 to 255 nearest 255.
    const std::array<std::uint8_t, kSide> expected{0, 0, 0, 1, 1, 1, 1, 1, 2, 2, 2, 2, 2, 3, 3, 3};
    std::vector<std::vector<std::uint8_t>> rows;
    for (int y = 0; y < kSide; ++y) {
        rows.emplace_back(8, static_cast<std::uint8_t>((y << 4) | y));  // two 4-bit samples a byte
    }
    const ProfileIcon icon = read(encode(0, 4, kSide, kSide, rows));
    for (int y = 0; y < kSide; ++y) {
        EXPECT_EQ(icon[static_cast<std::size_t>(y * kSide + 3)], expected[static_cast<std::size_t>(y)]) << y;
    }
}

// A palette's colors are read by their alpha, then their luminance.
TEST(IconFile, APalettedFileReadsByAlphaThenLuminance) {
    const std::array<PngColor, 6> palette{
        PngColor{.r = 255, .g = 0, .b = 0, .a = 255},      // luminance 76: nearest 85
        PngColor{.r = 0, .g = 255, .b = 0, .a = 255},      // 149: nearest 170
        PngColor{.r = 0, .g = 0, .b = 255, .a = 255},      // 29: nearest 0
        PngColor{.r = 255, .g = 255, .b = 255, .a = 127},  // below half an alpha: transparent
        PngColor{.r = 255, .g = 255, .b = 255, .a = 128},  // half: opaque white
        PngColor{.r = 200, .g = 200, .b = 200, .a = 255},  // 200: nearest 170
    };
    std::vector<std::uint8_t> indices(kirpich::kProfileIconPixels);
    for (std::size_t i = 0; i < indices.size(); ++i) indices[i] = static_cast<std::uint8_t>(i % 6);
    const ProfileIcon icon = read(kirpich::assets::writeIndexedPng(indices, kSide, kSide, palette));
    const std::array<std::uint8_t, 6> shades{1, 2, 0, kTransparentPixel, 3, 2};
    for (std::size_t i = 0; i < icon.size(); ++i) EXPECT_EQ(icon[i], shades[i % 6]) << i;
}

TEST(IconFile, ATruecolorFileReadsByAlphaThenLuminance) {
    struct Case {
        std::vector<std::uint8_t> rgba;
        std::uint8_t              shade;
    };
    for (const Case& c : {Case{{255, 0, 0, 255}, 1}, Case{{0, 255, 0, 255}, 2}, Case{{10, 10, 10, 255}, 0},
                          Case{{255, 255, 255, 127}, kTransparentPixel}, Case{{255, 255, 255, 128}, 3}}) {
        const ProfileIcon icon = read(encode(6, 8, kSide, kSide, flatRows(c.rgba)));
        EXPECT_EQ(icon[0], c.shade) << int{c.rgba[0]} << "," << int{c.rgba[3]};
        EXPECT_EQ(icon[255], c.shade);
    }
    // With no alpha every pixel is opaque.
    EXPECT_EQ(read(encode(2, 8, kSide, kSide, flatRows({250, 250, 250})))[17], 3);
    // Sixteen bits a channel read by their high byte.
    EXPECT_EQ(read(encode(6, 16, kSide, kSide, flatRows({0, 0, 0xFF, 0, 0, 0, 0x7F, 0xFF})))[9], kTransparentPixel);
    EXPECT_EQ(read(encode(6, 16, kSide, kSide, flatRows({0, 0, 0xFF, 0, 0, 0, 0x80, 0x80})))[9], 2);
}

TEST(IconFile, OnlySixteenBySixteenIsAnIcon) {
    for (const auto& [width, height] : {std::pair{15, 16}, std::pair{16, 17}, std::pair{32, 32}, std::pair{8, 8}}) {
        const std::vector<std::uint8_t> samples(static_cast<std::size_t>(width * height), 1);
        EXPECT_FALSE(iconFromPng(kirpich::assets::writeGreyscalePng(samples, width, height, 2)))
            << width << "x" << height;
    }
}

TEST(IconFile, BytesThatAreNoPngAreNoIcon) {
    const std::string text = "not a picture at all, just words in a file";
    EXPECT_FALSE(iconFromPng(std::vector<std::uint8_t>(text.begin(), text.end())));
    EXPECT_FALSE(iconFromPng(std::vector<std::uint8_t>{}));
    std::vector<std::uint8_t> cut = iconPng(everyShade());
    cut.resize(cut.size() / 2);
    EXPECT_FALSE(iconFromPng(cut)) << "a file cut short";
    std::vector<std::uint8_t> outOfRange = encode(3, 8, kSide, kSide, flatRows({3}), {{"PLTE", {0, 0, 0, 255, 255, 255}}});
    EXPECT_FALSE(iconFromPng(outOfRange)) << "an index past the palette";
}

// A grayscale file whose transparency the engine's decoder does not carry is refused rather than misread, and so is
// a 16-bit grayscale file, which it does not decode.
TEST(IconFile, GrayscaleTransparencyAndSixteenBitGrayAreRefused) {
    EXPECT_FALSE(iconFromPng(encode(4, 8, kSide, kSide, flatRows({0, 0})))) << "grayscale with alpha";
    EXPECT_FALSE(iconFromPng(encode(0, 8, kSide, kSide, flatRows({0}), {{"tRNS", {0, 0}}})))
        << "grayscale with a transparent color";
    EXPECT_TRUE(iconFromPng(encode(0, 8, kSide, kSide, flatRows({0}))))
        << "the same file without the tRNS chunk reads";
    EXPECT_FALSE(iconFromPng(encode(0, 16, kSide, kSide, flatRows({0, 0})))) << "16-bit grayscale";
}

// ── The suffix and the file ────────────────────────────────────────────────────────────────────

TEST(IconFile, APathGetsPngUnlessItEndsInIt) {
    EXPECT_EQ(withPngSuffix("icons/mine"), std::filesystem::path{"icons/mine.png"});
    EXPECT_EQ(withPngSuffix("mine.png"), std::filesystem::path{"mine.png"});
    EXPECT_EQ(withPngSuffix("mine.PNG"), std::filesystem::path{"mine.PNG"});
    EXPECT_EQ(withPngSuffix("mine.Png"), std::filesystem::path{"mine.Png"});
    EXPECT_EQ(withPngSuffix("mine.gif"), std::filesystem::path{"mine.gif.png"});
    EXPECT_EQ(withPngSuffix("mine.png.bak"), std::filesystem::path{"mine.png.bak.png"});
}

TEST(IconFile, AContentUriIsAnsweredAsItIs) {
    const std::filesystem::path uri{"content://com.android.externalstorage.documents/document/primary%3ADownload%2Fmine"};
    EXPECT_EQ(withPngSuffix(uri), uri) << "the picker's document, under its own name";
    EXPECT_EQ(withPngSuffix("content/mine"), std::filesystem::path{"content/mine.png"}) << "a folder named content";
}

TEST(IconFile, AFileWrittenReadsBack) {
    const TempDir dir{"written"};
    const auto    path = dir.path() / "icon.png";
    ASSERT_TRUE(kirpich::assets::writeIconFile(path, everyShade()));
    EXPECT_EQ(kirpich::assets::readIconFile(path), everyShade());

    ASSERT_TRUE(kirpich::assets::writeIconFile(path, blankProfileIcon())) << "a second write replaces the first";
    EXPECT_EQ(kirpich::assets::readIconFile(path), blankProfileIcon());

    std::ifstream file{path, std::ios::binary};
    const std::vector<std::uint8_t> bytes{std::istreambuf_iterator<char>{file}, std::istreambuf_iterator<char>{}};
    EXPECT_EQ(bytes, iconPng(blankProfileIcon())) << "the file is the PNG, as it is";
}

TEST(IconFile, ANameOutsideAsciiIsWrittenAndReadBack) {
    const TempDir dir{"outside-ascii"};
    const auto    path = dir.path() / std::filesystem::path{u8"кирпич.png"};
    ASSERT_TRUE(kirpich::assets::writeIconFile(path, everyShade()));
    EXPECT_TRUE(std::filesystem::exists(path)) << "the file has the name it was given";
    EXPECT_EQ(kirpich::assets::readIconFile(path), everyShade());
}

TEST(IconFile, WhatCannotBeWrittenOrReadAnswersSo) {
    const TempDir dir{"unwritable"};
    EXPECT_FALSE(kirpich::assets::writeIconFile(dir.path() / "no such folder" / "icon.png", everyShade()));
    EXPECT_FALSE(kirpich::assets::readIconFile(dir.path() / "missing.png"));

    const auto words = dir.path() / "words.png";
    std::ofstream{words} << "a text file with a picture's name";
    EXPECT_FALSE(kirpich::assets::readIconFile(words));
}
