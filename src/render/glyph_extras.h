#pragma once

// Glyphs the font lacks, and one small picture, drawn here and uploaded as a sheet of their own.
//
// The game's font has letters, digits, a period and a hyphen. A glyph the port needs beyond those is
// an 8x8 picture in the art below, '#' for ink and '.' for nothing, and becomes an index plane in the
// font's own convention: index 0 is the ink and index 1 is the background, so a glyph drawn through
// a font palette inks exactly as a letter does. uploadTileAtlas uploads the sheet once
// (TileAtlas::glyphExtras); Glyphs draws a character from it the way it draws one from the font.
//
// The sheet is the cells side by side, 8x8 each, cell `i` at column `i * kGlyphExtraSide`:
//
//   cell 0  the asterisk, which a screen's title carries while what the screen edits is unsaved;
//   cell 1  the colon, which stands between a label and its value, as in the rotation editor's
//           `0: 12`;
//   cell 2  the opening parenthesis and
//   cell 3  the closing one, which enclose the settings screen's `(rotating)`;
//   cells 4-7  the dropped-link notice's warning icon, a 16x16 picture in four quarters - top left,
//           top right, bottom left, bottom right - drawn as one piece of art (kWarningIconArt) and
//           split into the four cells. It is a picture, not a character: no character maps to it,
//           and render/screens/link_notice/warning_icon.h draws it;
//   cell 8  the underscore, which marks each place of a text field nothing is written in. It is the
//           bottom row inked short of both edges, so two side by side stand apart as underscores do;
//   cell 9  the vertical bar, which stands between one of a game's rules and the next.
//
// To add a glyph: draw its art here, give it the next cell, raise kGlyphExtraCount, add it to
// glyphExtraSheet, and map its character in render/components/glyphs.cpp.

#include <array>
#include <cstddef>
#include <cstdint>
#include <string_view>

namespace kirpich::render {

inline constexpr int kGlyphExtraSide = 8;

// How many cells the sheet holds.
inline constexpr int kGlyphExtraCount = 10;

using GlyphArt = std::array<std::string_view, kGlyphExtraSide>;

inline constexpr GlyphArt kAsteriskArt{{
    "........",
    "...#....",
    ".#.#.#..",
    "..###...",
    ".#.#.#..",
    "...#....",
    "........",
    "........",
}};

inline constexpr GlyphArt kColonArt{{
    "........",
    "........",
    "...##...",
    "...##...",
    "........",
    "...##...",
    "...##...",
    "........",
}};

inline constexpr GlyphArt kOpenParenArt{{
    "....##..",
    "...##...",
    "..##....",
    "..##....",
    "..##....",
    "...##...",
    "....##..",
    "........",
}};

inline constexpr GlyphArt kCloseParenArt{{
    "..##....",
    "...##...",
    "....##..",
    "....##..",
    "....##..",
    "...##...",
    "..##....",
    "........",
}};

inline constexpr GlyphArt kUnderscoreArt{{
    "........",
    "........",
    "........",
    "........",
    "........",
    "........",
    "........",
    ".######.",
}};

inline constexpr GlyphArt kBarArt{{
    "...##...",
    "...##...",
    "...##...",
    "...##...",
    "...##...",
    "...##...",
    "...##...",
    "...##...",
}};

// The warning icon: the settings screen's arrow turned to point up, hollowed to an outline two pixels
// thick, with an exclamation mark in the hollow. Sixteen rows of sixteen.
inline constexpr int kWarningIconSide = 2 * kGlyphExtraSide;

inline constexpr std::array<std::string_view, kWarningIconSide> kWarningIconArt{{
    ".......##.......",
    "......####......",
    ".....##..##.....",
    ".....##..##.....",
    "....##....##....",
    "....##.##.##....",
    "...##..##..##...",
    "...##..##..##...",
    "..##...##...##..",
    "..##...##...##..",
    ".##....##....##.",
    ".##..........##.",
    "##.....##.....##",
    "##.....##.....##",
    "################",
    "################",
}};

// One quarter of the icon as an 8x8 piece of art: `quarterRow` and `quarterCol` are 0 or 1.
[[nodiscard]] constexpr GlyphArt warningIconQuarter(std::size_t quarterRow,
                                                    std::size_t quarterCol) noexcept {
    GlyphArt art{};
    for (std::size_t row = 0; row < static_cast<std::size_t>(kGlyphExtraSide); ++row) {
        art[row] = kWarningIconArt[quarterRow * kGlyphExtraSide + row].substr(
            quarterCol * kGlyphExtraSide, kGlyphExtraSide);
    }
    return art;
}

// Each cell's place in the sheet.
inline constexpr std::uint16_t kAsteriskCell          = 0;
inline constexpr std::uint16_t kColonCell             = 1;
inline constexpr std::uint16_t kOpenParenCell         = 2;
inline constexpr std::uint16_t kCloseParenCell        = 3;
inline constexpr std::uint16_t kWarningTopLeftCell    = 4;
inline constexpr std::uint16_t kWarningTopRightCell   = 5;
inline constexpr std::uint16_t kWarningBottomLeftCell = 6;
inline constexpr std::uint16_t kWarningBottomRightCell = 7;
inline constexpr std::uint16_t kUnderscoreCell         = 8;
inline constexpr std::uint16_t kBarCell                = 9;

// One glyph's index plane, row by row: 0 where the art has '#', 1 elsewhere.
using GlyphPlane = std::array<std::uint8_t, kGlyphExtraSide * kGlyphExtraSide>;

[[nodiscard]] constexpr GlyphPlane glyphIndices(const GlyphArt& art) noexcept {
    GlyphPlane plane{};
    for (std::size_t row = 0; row < art.size(); ++row) {
        for (std::size_t col = 0; col < art[row].size(); ++col) {
            plane[row * kGlyphExtraSide + col] = art[row][col] == '#' ? 0 : 1;
        }
    }
    return plane;
}

[[nodiscard]] constexpr GlyphPlane asteriskIndices() noexcept {
    return glyphIndices(kAsteriskArt);
}

[[nodiscard]] constexpr GlyphPlane colonIndices() noexcept {
    return glyphIndices(kColonArt);
}

[[nodiscard]] constexpr GlyphPlane openParenIndices() noexcept {
    return glyphIndices(kOpenParenArt);
}

[[nodiscard]] constexpr GlyphPlane closeParenIndices() noexcept {
    return glyphIndices(kCloseParenArt);
}

// The sheet's width and height in pixels, and the whole sheet as one index plane, row by row: every
// glyph's plane side by side, cell `i` starting at column `i * kGlyphExtraSide`.
inline constexpr int kGlyphExtraSheetWidth  = kGlyphExtraCount * kGlyphExtraSide;
inline constexpr int kGlyphExtraSheetHeight = kGlyphExtraSide;

using GlyphSheet = std::array<std::uint8_t, kGlyphExtraSheetWidth * kGlyphExtraSheetHeight>;

[[nodiscard]] constexpr GlyphSheet glyphExtraSheet() noexcept {
    const std::array<GlyphPlane, kGlyphExtraCount> planes{
        asteriskIndices(),
        colonIndices(),
        openParenIndices(),
        closeParenIndices(),
        glyphIndices(warningIconQuarter(0, 0)),
        glyphIndices(warningIconQuarter(0, 1)),
        glyphIndices(warningIconQuarter(1, 0)),
        glyphIndices(warningIconQuarter(1, 1)),
        glyphIndices(kUnderscoreArt),
        glyphIndices(kBarArt),
    };
    GlyphSheet sheet{};
    for (std::size_t cell = 0; cell < planes.size(); ++cell) {
        for (std::size_t row = 0; row < static_cast<std::size_t>(kGlyphExtraSide); ++row) {
            for (std::size_t col = 0; col < static_cast<std::size_t>(kGlyphExtraSide); ++col) {
                sheet[row * kGlyphExtraSheetWidth + cell * kGlyphExtraSide + col] =
                    planes[cell][row * kGlyphExtraSide + col];
            }
        }
    }
    return sheet;
}

static_assert([] {
    for (const GlyphArt& art :
         {kAsteriskArt, kColonArt, kOpenParenArt, kCloseParenArt, kUnderscoreArt, kBarArt}) {
        for (const std::string_view row : art) {
            if (row.size() != kGlyphExtraSide) return false;
            for (const char c : row) {
                if (c != '#' && c != '.') return false;
            }
        }
    }
    return true;
}(), "every row of a glyph's art is eight characters of '#' and '.'");

static_assert([] {
    for (const std::string_view row : kWarningIconArt) {
        if (row.size() != static_cast<std::size_t>(kWarningIconSide)) return false;
        for (const char c : row) {
            if (c != '#' && c != '.') return false;
        }
    }
    return true;
}(), "every row of the warning icon's art is sixteen characters of '#' and '.'");

static_assert(kBarCell + 1 == kGlyphExtraCount, "every cell is inside the sheet");

}  // namespace kirpich::render
