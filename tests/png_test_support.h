#pragma once

// A PNG encoder of the tests' own, for the cases that read PNGs of kinds the port never writes - truecolor, 4- and
// 8-bit grayscale, grayscale with alpha or with a transparent color, 16-bit. It writes the picture's data in one
// stored deflate block, so a picture's rows and filter bytes together stay under 64 KiB.

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace png_test {

inline std::uint32_t crc32(const std::vector<std::uint8_t>& bytes, std::size_t from) {
    std::uint32_t crc = 0xFFFFFFFFu;
    for (std::size_t i = from; i < bytes.size(); ++i) {
        crc ^= bytes[i];
        for (int bit = 0; bit < 8; ++bit) crc = (crc >> 1) ^ (0xEDB88320u & (0u - (crc & 1u)));
    }
    return ~crc;
}

inline void put32(std::vector<std::uint8_t>& out, std::uint32_t value) {
    for (const int shift : {24, 16, 8, 0}) out.push_back(static_cast<std::uint8_t>(value >> shift));
}

inline void chunk(std::vector<std::uint8_t>& png, std::string_view type, const std::vector<std::uint8_t>& data) {
    put32(png, static_cast<std::uint32_t>(data.size()));
    const std::size_t start = png.size();
    png.insert(png.end(), type.begin(), type.end());
    png.insert(png.end(), data.begin(), data.end());
    std::vector<std::uint8_t> covered(png.begin() + static_cast<std::ptrdiff_t>(start), png.end());
    put32(png, crc32(covered, 0));
}

// A PNG of `colorType` at `bitDepth`, `width` x `height`, whose rows are `rows` (each without its filter byte),
// with `before` chunks ahead of the picture's data.
inline std::vector<std::uint8_t> encode(
    std::uint8_t colorType, std::uint8_t bitDepth, int width, int height,
    const std::vector<std::vector<std::uint8_t>>&                        rows,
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

}  // namespace png_test
