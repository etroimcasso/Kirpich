// A run of text's underline - behavioral tests over src/render/components/glyphs.h.
//
// Device-free: the atlas is a plain value with distinguishable handles. The line is the port's own, so
// every asserted value comes from the component's stated behavior.

#include <gtest/gtest.h>

#include <cstdint>
#include <string>
#include <utility>

#include "render/components/glyphs.h"
#include "render/glyph_extras.h"
#include "render/tile_atlas.h"

namespace {

using kirpich::render::DimGlyphs;
using kirpich::render::GlyphUnderline;
using kirpich::render::Glyphs;
using kirpich::render::PaletteColor;
using kirpich::render::SelectedGlyphs;
using kirpich::render::Sprites;

constexpr std::uint8_t kRamp = 2;

kirpich::render::TileAtlas makeAtlas() {
    kirpich::render::TileAtlas atlas{
        .font           = static_cast<retropp::AtlasId>(11),
        .copyrightTitle = static_cast<retropp::AtlasId>(22),
        .glyphExtras    = static_cast<retropp::AtlasId>(55),
    };
    auto& set              = atlas.palettes[kRamp];
    set.fontSprite         = static_cast<retropp::PaletteId>(4);
    set.sprite0            = static_cast<retropp::PaletteId>(500);
    set.fontSpriteDim      = static_cast<retropp::PaletteId>(7);
    set.fontSpriteSelected = static_cast<retropp::PaletteId>(9);
    return atlas;
}

const kirpich::render::TileAtlas kAtlas = makeAtlas();

}  // namespace

TEST(Glyphs, ARunHasNoLineUnlessAsked) {
    for (const retropp::Sprite& s : Glyphs("abc", 16, 40, 8, kAtlas, kRamp)) {
        EXPECT_EQ(s.atlas, kAtlas.font);
    }
    EXPECT_EQ(Glyphs("abc", 16, 40, 8, kAtlas, kRamp).size(), 3u);
    EXPECT_EQ(DimGlyphs("abc", 16, 40, 8, kAtlas, kRamp).size(), 3u);
    EXPECT_EQ(SelectedGlyphs("abc", 16, 40, 8, kAtlas, kRamp).size(), 3u);
}

// The line stands under every place, the space's too, seven pixels below the top of the run and at the run's
// own pitch. The characters are what they are without it.
TEST(Glyphs, TheLineRunsUnderEveryPlace) {
    const Sprites plain = Glyphs("a b", 16, 40, 8, kAtlas, kRamp);
    const Sprites lined = Glyphs("a b", 16, 40, 8, kAtlas, kRamp, GlyphUnderline{});
    ASSERT_EQ(plain.size(), 2u) << "a space draws nothing";
    ASSERT_EQ(lined.size(), 5u);
    for (std::size_t i = 0; i < plain.size(); ++i) {
        EXPECT_EQ(lined[i].key.value, plain[i].key.value);
        EXPECT_EQ(lined[i].tile, plain[i].tile);
        EXPECT_EQ(lined[i].y, 40);
    }
    for (int i = 0; i < 3; ++i) {
        const retropp::Sprite& line = lined[static_cast<std::size_t>(2 + i)];
        EXPECT_EQ(line.key.value, "glyph-line-" + std::to_string(16 + 8 * i) + "-40");
        EXPECT_EQ(line.x, 16 + 8 * i);
        EXPECT_EQ(line.y, 47);
        EXPECT_EQ(line.tile, 10);
        EXPECT_EQ(line.atlas, kAtlas.glyphExtras);
    }
}

// The title's line: one row of ink across the top of the cell, and the rest a hole whatever palette it is
// drawn through.
TEST(Glyphs, TheLinesArtIsOneRow) {
    const auto sheet = kirpich::render::glyphExtraSheet();
    for (int row = 0; row < 8; ++row) {
        for (int col = 0; col < 8; ++col) {
            const auto at = static_cast<std::size_t>(row * kirpich::render::kGlyphExtraSheetWidth + 80 + col);
            EXPECT_EQ(sheet[at], row == 0 ? 0 : 1) << row << "," << col;
        }
    }
    EXPECT_EQ(kirpich::render::kGlyphExtraHoles, retropp::TransparentIndices::of({1}));
}

// With no color given the line is the ramp's light shade, the third entry of its object palette, whatever
// ink the run is in.
TEST(Glyphs, TheLineIsTheLightShadeUnlessToldOtherwise) {
    const auto light = static_cast<retropp::PaletteId>(500 + 2);
    EXPECT_EQ(Glyphs("a", 0, 0, 8, kAtlas, kRamp, GlyphUnderline{}).back().palette, light);
    EXPECT_EQ(SelectedGlyphs("a", 0, 0, 8, kAtlas, kRamp, GlyphUnderline{}).back().palette, light);
    EXPECT_EQ(DimGlyphs("a", 0, 0, 8, kAtlas, kRamp, GlyphUnderline{}).back().palette, light);
}

// Any entry of any palette, the game's or not: the line's ink is index 0, so it is drawn through the
// palette store from that entry on. The letters keep the run's own ink.
TEST(Glyphs, TheLineTakesAnyColorOfAnyPalette) {
    const auto elsewhere = static_cast<retropp::PaletteId>(9000);
    for (const std::uint16_t index : {std::uint16_t{0}, std::uint16_t{3}, std::uint16_t{255}}) {
        const Sprites run = Glyphs("a", 0, 0, 8, kAtlas, kRamp,
                                   GlyphUnderline{.color = PaletteColor{elsewhere, index}});
        EXPECT_EQ(run.back().palette, static_cast<retropp::PaletteId>(9000 + index));
        EXPECT_EQ(run.front().palette, kAtlas.palettes[kRamp].fontSprite);
    }
}

// The offset moves the line alone, from where it stands with none, either way on both axes.
TEST(Glyphs, TheLinesOffsetIsSigned) {
    const auto lineAt = [](kirpich::render::PixelOffset offset) {
        const Sprites run = Glyphs("a", 16, 40, 8, kAtlas, kRamp, GlyphUnderline{.offset = offset});
        EXPECT_EQ(run.front().x, 16) << "the letter stays";
        EXPECT_EQ(run.front().y, 40);
        return std::pair{run.back().x, run.back().y};
    };
    EXPECT_EQ(lineAt({}), (std::pair{16, 47}));
    EXPECT_EQ(lineAt({.y = 1}), (std::pair{16, 48}));
    EXPECT_EQ(lineAt({.x = 3, .y = -4}), (std::pair{19, 43}));
    EXPECT_EQ(lineAt({.x = -2}), (std::pair{14, 47}));
}

// ── The exclamation mark ────────────────────────────────────────────────────────────────────────

TEST(Glyphs, AnExclamationMarkDrawsFromTheExtrasSheet) {
    const Sprites mark = Glyphs("!", 8, 16, 8, kAtlas, kRamp);
    ASSERT_EQ(mark.size(), 1u);
    EXPECT_EQ(mark.front().atlas, kAtlas.glyphExtras);
    EXPECT_EQ(mark.front().tile, kirpich::render::kExclamationCell);
    EXPECT_EQ(mark.front().palette, kAtlas.palettes[kRamp].fontSprite);
}

// Its cell holds its art: ink down the bar and on the dot, a hole between them and beside them.
TEST(Glyphs, TheExclamationMarksCellHoldsItsArt) {
    const auto sheet = kirpich::render::glyphExtraSheet();
    const auto at    = [&sheet](int row, int col) {
        return sheet[static_cast<std::size_t>(row * kirpich::render::kGlyphExtraSheetWidth +
                                              kirpich::render::kExclamationCell * 8 + col)];
    };
    EXPECT_EQ(at(0, 3), 0) << "the bar's top";
    EXPECT_EQ(at(4, 4), 0) << "the bar's foot";
    EXPECT_EQ(at(5, 3), 1) << "the gap above the dot";
    EXPECT_EQ(at(6, 3), 0) << "the dot";
    EXPECT_EQ(at(2, 2), 1) << "beside the bar";
}

// ── The glasses ─────────────────────────────────────────────────────────────────────────────────

// The glasses' two cells hold the picture's two halves: each lens's rim inked and its inside a hole, the bridge
// inked across the join, and nothing in the top and bottom rows.
TEST(Glyphs, TheGlassesCellsHoldTheirTwoHalves) {
    const auto sheet = kirpich::render::glyphExtraSheet();
    const auto at    = [&sheet](std::uint16_t cell, int row, int col) {
        return sheet[static_cast<std::size_t>(row * kirpich::render::kGlyphExtraSheetWidth + cell * 8 + col)];
    };
    using kirpich::render::kGlassesLeftCell;
    using kirpich::render::kGlassesRightCell;
    EXPECT_EQ(kGlassesRightCell, kGlassesLeftCell + 1);
    EXPECT_EQ(at(kGlassesLeftCell, 3, 0), 0) << "the left lens's outer rim";
    EXPECT_EQ(at(kGlassesLeftCell, 3, 3), 1) << "inside the left lens";
    EXPECT_EQ(at(kGlassesLeftCell, 2, 7), 0) << "the bridge leaving the left half";
    EXPECT_EQ(at(kGlassesRightCell, 2, 0), 0) << "the bridge reaching the right half";
    EXPECT_EQ(at(kGlassesRightCell, 3, 4), 1) << "inside the right lens";
    EXPECT_EQ(at(kGlassesRightCell, 3, 7), 0) << "the right lens's outer rim";
    for (int col = 0; col < 8; ++col) {
        EXPECT_EQ(at(kGlassesLeftCell, 0, col), 1);
        EXPECT_EQ(at(kGlassesRightCell, 7, col), 1);
    }
}
