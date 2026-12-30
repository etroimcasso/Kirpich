#include "assets/icon_file.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <cstddef>
#include <cstdlib>
#include <iterator>
#include <stdexcept>
#include <string>
#include <string_view>

#include <SDL3/SDL_error.h>
#include <SDL3/SDL_iostream.h>
#include <SDL3/SDL_stdinc.h>

#include <retropp/image.h>  // loadPngFromMemory

#include <spdlog/spdlog.h>

#include "assets/png_writer.h"  // writeIndexedPng

namespace kirpich::assets {

namespace {

// PNG's color types, the byte after the bit depth in the header.
enum class PngColorType : std::uint8_t {
    GREY            = 0,
    TRUECOLOR       = 2,
    PALETTE         = 3,
    GREY_ALPHA      = 4,
    TRUECOLOR_ALPHA = 6,
};

// What the file's own header says, which the decoded picture does not: the bit depth, the color type, and whether
// a tRNS chunk gives it a transparent color.
struct PngHeader {
    std::uint8_t bitDepth         = 0;
    PngColorType colorType        = PngColorType::GREY;
    bool         transparentColor = false;
};

constexpr std::array<std::uint8_t, 8> kPngSignature{0x89, 'P', 'N', 'G', '\r', '\n', 0x1A, '\n'};

std::uint32_t bigEndian32(std::span<const std::uint8_t> bytes, std::size_t at) {
    return (std::uint32_t{bytes[at]} << 24) | (std::uint32_t{bytes[at + 1]} << 16) |
           (std::uint32_t{bytes[at + 2]} << 8) | std::uint32_t{bytes[at + 3]};
}

bool chunkTypeIs(std::span<const std::uint8_t> bytes, std::size_t at, std::string_view type) {
    return std::equal(type.begin(), type.end(), bytes.begin() + static_cast<std::ptrdiff_t>(at));
}

// The header, read from the signature, the IHDR chunk that must follow it, and the chunks before the picture's
// data, which is where a tRNS chunk stands. Nothing when the bytes do not start as a PNG does.
std::optional<PngHeader> readHeader(std::span<const std::uint8_t> png) {
    constexpr std::size_t kIhdrEnd = 8 + 8 + 13;
    if (png.size() < kIhdrEnd || !std::equal(kPngSignature.begin(), kPngSignature.end(), png.begin()) ||
        bigEndian32(png, 8) != 13 || !chunkTypeIs(png, 12, "IHDR")) {
        return std::nullopt;
    }
    PngHeader header{.bitDepth = png[24], .colorType = static_cast<PngColorType>(png[25])};
    for (std::size_t at = 8; at + 8 <= png.size();) {
        if (chunkTypeIs(png, at + 4, "IDAT") || chunkTypeIs(png, at + 4, "IEND")) {
            break;
        }
        if (chunkTypeIs(png, at + 4, "tRNS")) {
            header.transparentColor = true;
        }
        const std::size_t length = bigEndian32(png, at);
        if (length > png.size() - at - 8) {
            break;
        }
        at += 12 + length;
    }
    return header;
}

// The shade whose grey is nearest `grey`.
std::uint8_t nearestShade(int grey) {
    std::uint8_t best = 0;
    for (std::uint8_t shade = 1; shade < std::size(kIconFileGreys); ++shade) {
        if (std::abs(grey - kIconFileGreys[shade]) < std::abs(grey - kIconFileGreys[best])) {
            best = shade;
        }
    }
    return best;
}

int luminance(int r, int g, int b) { return (299 * r + 587 * g + 114 * b) / 1000; }

// A pixel of a color, by its alpha and then its luminance.
std::uint8_t pixelOf(std::uint8_t r, std::uint8_t g, std::uint8_t b, std::uint8_t a) {
    return a < 128 ? kTransparentPixel : nearestShade(luminance(r, g, b));
}

// A grayscale sample at `bitDepth`, as the grey it is on 0-255; 2-bit samples are the shades themselves.
std::optional<std::uint8_t> greySampleOf(std::uint8_t sample, std::uint8_t bitDepth) {
    switch (bitDepth) {
        case 1: return sample == 0 ? std::uint8_t{0} : kLightestShade;
        case 2: return sample;
        case 4: return nearestShade(sample * 17);
        case 8: return nearestShade(sample);
        default: return std::nullopt;
    }
}

std::string utf8(const std::filesystem::path& path) {
    const std::u8string text = path.u8string();
    return {text.begin(), text.end()};
}

// Whether `name` is a content URI, which Android's document picker answers with in place of a path.
bool isContentUri(std::string_view name) { return name.starts_with("content://"); }

}  // namespace

std::vector<std::uint8_t> iconPng(const ProfileIcon& icon) {
    std::array<PngColor, kTransparentPixel + 1> palette{};
    for (std::size_t shade = 0; shade < std::size(kIconFileGreys); ++shade) {
        const std::uint8_t grey = kIconFileGreys[shade];
        palette[shade]          = PngColor{.r = grey, .g = grey, .b = grey, .a = 255};
    }
    palette[kTransparentPixel] = PngColor{.a = 0};
    return writeIndexedPng(std::vector<std::uint8_t>(icon.begin(), icon.end()), kProfileIconSide, kProfileIconSide,
                           palette);
}

std::optional<ProfileIcon> iconFromPng(std::span<const std::uint8_t> png) {
    const std::optional<PngHeader> header = readHeader(png);
    if (!header || header->colorType == PngColorType::GREY_ALPHA ||
        (header->colorType == PngColorType::GREY && header->transparentColor)) {
        return std::nullopt;
    }

    retropp::LoadedImage image;
    try {
        image = retropp::loadPngFromMemory(png);
    } catch (const std::runtime_error&) {
        return std::nullopt;
    }
    if (image.width != kProfileIconSide || image.height != kProfileIconSide) {
        return std::nullopt;
    }

    ProfileIcon icon = blankProfileIcon();
    for (std::size_t i = 0; i < icon.size(); ++i) {
        if (image.kind == retropp::ImageColorKind::Rgba) {
            // 16 bits a channel: the high byte is the 8-bit value, and 128 x 257 is half an alpha.
            const retropp::Rgba16& color = image.pixels[i];
            icon[i] = color.a < 128 * 257 ? kTransparentPixel
                                          : nearestShade(luminance(color.r >> 8, color.g >> 8, color.b >> 8));
        } else if (header->colorType == PngColorType::PALETTE) {
            const std::uint8_t index = image.indices[i];
            if (index >= image.palette.size()) {
                return std::nullopt;
            }
            const retropp::Rgba8& color = image.palette[index];
            icon[i] = pixelOf(color.r, color.g, color.b, color.a);
        } else {
            const std::optional<std::uint8_t> shade = greySampleOf(image.indices[i], header->bitDepth);
            if (!shade) {
                return std::nullopt;
            }
            icon[i] = *shade;
        }
    }
    return icon;
}

std::filesystem::path withPngSuffix(std::filesystem::path path) {
    if (isContentUri(utf8(path))) {
        return path;
    }
    std::string extension = utf8(path.extension());
    std::transform(extension.begin(), extension.end(), extension.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    if (extension != ".png") {
        path += ".png";
    }
    return path;
}

// Both files go through SDL, which takes the name as UTF-8 and opens what the platform's file dialog hands back: a
// filesystem path on the desktop, a content URI on Android, which the C++ standard library cannot open.

bool writeIconFile(const std::filesystem::path& path, const ProfileIcon& icon) {
    const std::vector<std::uint8_t> bytes = iconPng(icon);
    const std::string               name  = utf8(path);
    SDL_IOStream* const             file  = SDL_IOFromFile(name.c_str(), "wb");
    if (file == nullptr) {
        spdlog::error("The icon could not be written to {}: {}", name, SDL_GetError());
        return false;
    }
    // Closing flushes what is buffered, so a file is written only when the close succeeds too.
    const bool whole  = SDL_WriteIO(file, bytes.data(), bytes.size()) == bytes.size();
    const bool closed = SDL_CloseIO(file);
    if (!whole || !closed) {
        spdlog::error("The icon could not be written to {}: {}", name, SDL_GetError());
        return false;
    }
    return true;
}

std::optional<ProfileIcon> readIconFile(const std::filesystem::path& path) {
    const std::string name = utf8(path);
    std::size_t       size = 0;
    void* const       data = SDL_LoadFile(name.c_str(), &size);
    if (data == nullptr) {
        spdlog::error("The icon file {} could not be read: {}", name, SDL_GetError());
        return std::nullopt;
    }
    const auto* const               first = static_cast<const std::uint8_t*>(data);
    const std::vector<std::uint8_t> bytes{first, first + size};
    SDL_free(data);
    std::optional<ProfileIcon> icon = iconFromPng(bytes);
    if (!icon) {
        spdlog::error("{} holds no 16 x 16 icon the game can read", name);
    }
    return icon;
}

}  // namespace kirpich::assets
