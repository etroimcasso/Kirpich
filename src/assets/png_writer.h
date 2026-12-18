#pragma once

#include <cstdint>
#include <span>
#include <vector>

namespace kirpich::assets {

// Encode a greyscale, non-interlaced PNG from row-major index samples.
//
// This is the extractor's save step: the tile data decoded out of the player's ROM has to land on disk as the
// PNG files the engine loads, and this serializes exactly that. Every sample it writes comes from the ROM -
// nothing here authors content.
//
// `bitDepth` is 1 or 2; each value in `indices` is a sample in [0, 2^bitDepth), and there must be
// exactly `width * height` of them. The written stream carries the sample values unscaled (grey
// value == index), which is how the engine's loader reads them back as palette indices.
//
// The deflate stream uses STORED (uncompressed) blocks: the four files are a few KiB each, so
// compression buys nothing and a stored stream keeps the encoder tiny. The zlib wrapper, the
// Adler-32 over the raw scanlines, and the per-chunk CRC-32 are all correct, so any conformant PNG
// decoder - the engine's included - reads the file back to the same samples.
[[nodiscard]] std::vector<std::uint8_t> writeGreyscalePng(
    const std::vector<std::uint8_t>& indices, int width, int height, int bitDepth);

// One entry of an indexed PNG's palette, with its alpha.
struct PngColor {
    std::uint8_t r = 0;
    std::uint8_t g = 0;
    std::uint8_t b = 0;
    std::uint8_t a = 255;
};

// Encode an indexed, non-interlaced PNG, eight bits a sample, from row-major indices: the palette's colors in a
// PLTE chunk and their alphas in a tRNS chunk, then the indices in stored deflate blocks as writeGreyscalePng
// writes them. There must be exactly `width * height` indices, each below `palette.size()`. The engine's loader
// reads the samples back as the palette indices they are. The pictures made for the big winner are saved with it
// (src/assets/winner_pictures.h).
[[nodiscard]] std::vector<std::uint8_t> writeIndexedPng(const std::vector<std::uint8_t>& indices, int width,
                                                        int height, std::span<const PngColor> palette);

}  // namespace kirpich::assets
