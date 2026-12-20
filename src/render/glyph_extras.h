#pragma once

// Glyphs the font lacks, and a few small pictures, drawn here and uploaded as a sheet of their own.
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
//   cell 9  the vertical bar, which stands between one of a game's rules and the next;
//   cell 10 the underline a run of text can carry (GlyphUnderline, render/components/glyphs.h): the
//           title screen's own line, the cell's first pixel row inked from edge to edge. No character maps
//           to it;
//   cells 11-14  a question mark, a 16x16 picture in four quarters as the warning icon is (kQuestionArt):
//           the picture of a player who has not said who they are. render/components/question_mark.h
//           draws it;
//   cells 15-30  the icon editor's four tool icons, each a 16x16 picture in four quarters as the two above
//           are: the pencil (15-18), the eyedropper (19-22), the fill (23-26) and the palette (27-30).
//           render/screens/icon_editor/tool_icon.h draws them;
//   cells 31-34  the icon of the same sidebar's pixel grid, in four quarters;
//   cell 35 one tile of that grid: the cell's right and bottom edges, so a whole grid of them rules a line
//           between each pixel of the canvas and the next (render/screens/icon_editor/canvas.h);
//   cell 36 the icon editor's menu button,
//   cell 37 its undo arrow, which is its redo arrow mirrored, and
//   cell 38 the back arrow at the top left of a screen (render/components/back_button.h);
//   cell 39 the question mark a run of text can carry, as the first-launch screen's question does. It is a
//           character, where cells 11-14 are a picture;
//   cell 40 the exclamation mark, as the room's end-of-match screens say `you won!`;
//   cells 41-42  the glasses a watcher of a room's match sees in the bar between the two fields, a 16x8 picture
//           in two halves, left then right (kGlassesArt). render/screens/room/spectate_screen.h draws them.
//
// Index 1 is a hole in the sheet itself (kGlyphExtraHoles), not only in the palettes a glyph is drawn
// through, so a cell can be drawn through any palette and show nothing but its ink.
//
// To add a glyph: draw its art here, give it the next cell, raise kGlyphExtraCount, add it to
// glyphExtraSheet, and map its character in render/components/glyphs.cpp.

#include <array>
#include <cstddef>
#include <cstdint>
#include <string_view>

#include <retropp/image.h>  // TransparentIndices

namespace kirpich::render {

inline constexpr int kGlyphExtraSide = 8;

// How many cells the sheet holds.
inline constexpr int kGlyphExtraCount = 43;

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

inline constexpr GlyphArt kUnderlineArt{{
    "########",
    "........",
    "........",
    "........",
    "........",
    "........",
    "........",
    "........",
}};

// The warning icon: the settings screen's arrow turned to point up, hollowed to an outline two pixels
// thick, with an exclamation mark in the hollow. Sixteen rows of sixteen.
inline constexpr int kWarningIconSide = 2 * kGlyphExtraSide;

// A 16x16 picture, which the sheet holds as four quarters.
using PictureArt = std::array<std::string_view, 2 * kGlyphExtraSide>;

inline constexpr PictureArt kWarningIconArt{{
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

// The question mark: two-and-three-pixel strokes, in the size of a player's icon.
inline constexpr PictureArt kQuestionArt{{
    "................",
    ".....######.....",
    "....########....",
    "...###....###...",
    "...###....###...",
    "..........###...",
    ".........###....",
    "........###.....",
    ".......###......",
    ".......###......",
    ".......###......",
    "................",
    ".......###......",
    ".......###......",
    ".......###......",
    "................",
}};

// The icon editor's four tools, in the order its sidebar lists them: a pencil, an eyedropper, a pouring paint
// bucket, and a painter's palette.
inline constexpr PictureArt kPencilArt{{
    "............##..",
    "...........#..#.",
    "..........#.#..#",
    ".........#...#.#",
    "........#.....#.",
    ".......#.....#..",
    "......#.....#...",
    ".....#.....#....",
    "....#.....#.....",
    "...#.....#......",
    "..#.....#.......",
    "..#....#........",
    "..#...#.........",
    "..#.##..........",
    "..##............",
    "................",
}};

inline constexpr PictureArt kDropperArt{{
    "............###.",
    "...........#####",
    "..........######",
    "......##.######.",
    ".......#######..",
    "........#####...",
    ".......#.####...",
    "......#...####..",
    ".....#...#..#...",
    "....#...#.......",
    "...#...#........",
    "..#...#.........",
    "..#..#..........",
    ".#.##...........",
    ".##.............",
    "................",
}};

inline constexpr PictureArt kFillArt{{
    "......##........",
    ".....#..#.......",
    ".....#..#.......",
    ".....#.###......",
    ".....##.#.#.....",
    "....##..#..#....",
    "...#.......##...",
    "..#........####.",
    ".###########...#",
    "..########.#...#",
    "...######..#...#",
    "....####...#...#",
    ".....##....#...#",
    "............#.#.",
    ".............#..",
    "................",
}};

//
// The sidebar colors parts of all four (render/screens/icon_editor/sidebar.h), and the art leaves those parts
// blank inside their outlines. The pencil's tip, what the dropper holds and the paint the bucket pours take the
// shade being drawn with (ToolPaint). Of the palette's five dots, four take the colors of the palette the canvas is shown under
// (PaletteDots): the fourth is the
// ringed one, which its ring keeps in sight when its color is the background's. The fifth is ink.
inline constexpr PictureArt kPaletteArt{{
    "................",
    ".....######.....",
    "...##......##...",
    "..#..........#..",
    ".#............#.",
    ".#............#.",
    "#..........##..#",
    "#.........#..#.#",
    "#.........#..#.#",
    "#..##......##.#.",
    ".#.##...######..",
    ".#.....#........",
    "..#....#........",
    "...##...#.......",
    ".....####.......",
    "................",
}};

// The pixel grid's icon, and one tile of the grid it turns on.
inline constexpr PictureArt kGridArt{{
    "................",
    ".#############..",
    ".#...#...#...#..",
    ".#...#...#...#..",
    ".#...#...#...#..",
    ".#############..",
    ".#...#...#...#..",
    ".#...#...#...#..",
    ".#...#...#...#..",
    ".#############..",
    ".#...#...#...#..",
    ".#...#...#...#..",
    ".#...#...#...#..",
    ".#############..",
    "................",
    "................",
}};

inline constexpr GlyphArt kGridTileArt{{
    ".......#",
    ".......#",
    ".......#",
    ".......#",
    ".......#",
    ".......#",
    ".......#",
    "########",
}};

// The icon editor's buttons for the mouse: a menu's three lines, an arrow turning back on itself for undo, and a
// straight one for back.
inline constexpr GlyphArt kMenuButtonArt{{
    "........",
    "#######.",
    "........",
    "#######.",
    "........",
    "#######.",
    "........",
    "........",
}};

inline constexpr GlyphArt kUndoArrowArt{{
    "..#.....",
    ".##.....",
    "#######.",
    ".##....#",
    "..#....#",
    ".......#",
    "...####.",
    "........",
}};

inline constexpr GlyphArt kBackArrowArt{{
    "...#....",
    "..##....",
    ".#######",
    "########",
    ".#######",
    "..##....",
    "...#....",
    "........",
}};

// The question mark as a character, in the font's two-pixel strokes.
inline constexpr GlyphArt kQuestionGlyphArt{{
    "........",
    "..####..",
    ".##..##.",
    "....##..",
    "...##...",
    "........",
    "...##...",
    "........",
}};

// The exclamation mark, in the same strokes: a bar two pixels wide over a two-pixel dot.
inline constexpr GlyphArt kExclamationArt{{
    "...##...",
    "...##...",
    "...##...",
    "...##...",
    "...##...",
    "........",
    "...##...",
    "........",
}};

// A picture two cells wide and one high: eight rows of sixteen.
using WideArt = std::array<std::string_view, kGlyphExtraSide>;

// The spectator's glasses: two round lenses joined by a bridge. Eight rows of sixteen.
inline constexpr WideArt kGlassesArt{{
    "................",
    ".#####....#####.",
    "#.....####.....#",
    "#.....#..#.....#",
    "#.....#..#.....#",
    "#.....#..#.....#",
    ".#####....#####.",
    "................",
}};

// One half of a wide picture as an 8x8 piece of art: `half` is 0 for the left and 1 for the right.
[[nodiscard]] constexpr GlyphArt wideHalf(const WideArt& picture, std::size_t half) noexcept {
    GlyphArt art{};
    for (std::size_t row = 0; row < static_cast<std::size_t>(kGlyphExtraSide); ++row) {
        art[row] = picture[row].substr(half * kGlyphExtraSide, kGlyphExtraSide);
    }
    return art;
}

// One quarter of a picture as an 8x8 piece of art: `quarterRow` and `quarterCol` are 0 or 1.
[[nodiscard]] constexpr GlyphArt pictureQuarter(const PictureArt& picture, std::size_t quarterRow,
                                                std::size_t quarterCol) noexcept {
    GlyphArt art{};
    for (std::size_t row = 0; row < static_cast<std::size_t>(kGlyphExtraSide); ++row) {
        art[row] = picture[quarterRow * kGlyphExtraSide + row].substr(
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
inline constexpr std::uint16_t kUnderlineCell          = 10;
inline constexpr std::uint16_t kQuestionTopLeftCell     = 11;
inline constexpr std::uint16_t kQuestionTopRightCell    = 12;
inline constexpr std::uint16_t kQuestionBottomLeftCell  = 13;
inline constexpr std::uint16_t kQuestionBottomRightCell = 14;

// Each tool icon's first cell, its top left quarter; the other three follow it, left to right and then down.
inline constexpr std::uint16_t kPencilFirstCell  = 15;
inline constexpr std::uint16_t kDropperFirstCell = 19;
inline constexpr std::uint16_t kFillFirstCell    = 23;
inline constexpr std::uint16_t kPaletteFirstCell = 27;
inline constexpr std::uint16_t kGridFirstCell    = 31;
inline constexpr std::uint16_t kGridTileCell     = 35;
inline constexpr std::uint16_t kMenuButtonCell   = 36;
inline constexpr std::uint16_t kUndoArrowCell    = 37;
inline constexpr std::uint16_t kBackArrowCell    = 38;
inline constexpr std::uint16_t kQuestionGlyphCell = 39;
inline constexpr std::uint16_t kExclamationCell   = 40;
inline constexpr std::uint16_t kGlassesLeftCell   = 41;
inline constexpr std::uint16_t kGlassesRightCell  = 42;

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

// The index the sheet's art leaves see-through: its background.
inline constexpr retropp::TransparentIndices kGlyphExtraHoles = retropp::TransparentIndices::of({1});

using GlyphSheet = std::array<std::uint8_t, kGlyphExtraSheetWidth * kGlyphExtraSheetHeight>;

[[nodiscard]] constexpr GlyphSheet glyphExtraSheet() noexcept {
    const std::array<GlyphPlane, kGlyphExtraCount> planes{
        asteriskIndices(),
        colonIndices(),
        openParenIndices(),
        closeParenIndices(),
        glyphIndices(pictureQuarter(kWarningIconArt, 0, 0)),
        glyphIndices(pictureQuarter(kWarningIconArt, 0, 1)),
        glyphIndices(pictureQuarter(kWarningIconArt, 1, 0)),
        glyphIndices(pictureQuarter(kWarningIconArt, 1, 1)),
        glyphIndices(kUnderscoreArt),
        glyphIndices(kBarArt),
        glyphIndices(kUnderlineArt),
        glyphIndices(pictureQuarter(kQuestionArt, 0, 0)),
        glyphIndices(pictureQuarter(kQuestionArt, 0, 1)),
        glyphIndices(pictureQuarter(kQuestionArt, 1, 0)),
        glyphIndices(pictureQuarter(kQuestionArt, 1, 1)),
        glyphIndices(pictureQuarter(kPencilArt, 0, 0)),
        glyphIndices(pictureQuarter(kPencilArt, 0, 1)),
        glyphIndices(pictureQuarter(kPencilArt, 1, 0)),
        glyphIndices(pictureQuarter(kPencilArt, 1, 1)),
        glyphIndices(pictureQuarter(kDropperArt, 0, 0)),
        glyphIndices(pictureQuarter(kDropperArt, 0, 1)),
        glyphIndices(pictureQuarter(kDropperArt, 1, 0)),
        glyphIndices(pictureQuarter(kDropperArt, 1, 1)),
        glyphIndices(pictureQuarter(kFillArt, 0, 0)),
        glyphIndices(pictureQuarter(kFillArt, 0, 1)),
        glyphIndices(pictureQuarter(kFillArt, 1, 0)),
        glyphIndices(pictureQuarter(kFillArt, 1, 1)),
        glyphIndices(pictureQuarter(kPaletteArt, 0, 0)),
        glyphIndices(pictureQuarter(kPaletteArt, 0, 1)),
        glyphIndices(pictureQuarter(kPaletteArt, 1, 0)),
        glyphIndices(pictureQuarter(kPaletteArt, 1, 1)),
        glyphIndices(pictureQuarter(kGridArt, 0, 0)),
        glyphIndices(pictureQuarter(kGridArt, 0, 1)),
        glyphIndices(pictureQuarter(kGridArt, 1, 0)),
        glyphIndices(pictureQuarter(kGridArt, 1, 1)),
        glyphIndices(kGridTileArt),
        glyphIndices(kMenuButtonArt),
        glyphIndices(kUndoArrowArt),
        glyphIndices(kBackArrowArt),
        glyphIndices(kQuestionGlyphArt),
        glyphIndices(kExclamationArt),
        glyphIndices(wideHalf(kGlassesArt, 0)),
        glyphIndices(wideHalf(kGlassesArt, 1)),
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
         {kAsteriskArt, kColonArt, kOpenParenArt, kCloseParenArt, kUnderscoreArt, kBarArt,
          kUnderlineArt, kGridTileArt, kMenuButtonArt, kUndoArrowArt, kBackArrowArt,
          kQuestionGlyphArt, kExclamationArt}) {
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
    for (const PictureArt& art : {kWarningIconArt, kQuestionArt, kPencilArt, kDropperArt, kFillArt, kPaletteArt, kGridArt}) {
        for (const std::string_view row : art) {
            if (row.size() != art.size()) return false;
            for (const char c : row) {
                if (c != '#' && c != '.') return false;
            }
        }
    }
    return true;
}(), "every row of a picture's art is sixteen characters of '#' and '.'");

static_assert([] {
    for (const std::string_view row : kGlassesArt) {
        if (row.size() != 2 * kGlyphExtraSide) return false;
        for (const char c : row) {
            if (c != '#' && c != '.') return false;
        }
    }
    return true;
}(), "every row of a wide picture's art is sixteen characters of '#' and '.'");

static_assert(kGlassesRightCell + 1 == kGlyphExtraCount, "every cell is inside the sheet");

}  // namespace kirpich::render
