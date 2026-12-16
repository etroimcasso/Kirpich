#include "render/components/glyphs.h"

#include <optional>
#include <string>

#include <kirpich/char_tile.h>

#include "render/glyph_extras.h"  // kAsteriskCell, kColonCell, kOpenParenCell, kCloseParenCell, kUnderscoreCell, kBarCell, kUnderlineCell

namespace kirpich::render {

namespace {

// Text draws above the art it labels.
constexpr int kGlyphZ = 20;

// The font glyph a character draws with, or nothing when the font has no glyph for it.
[[nodiscard]] std::optional<std::uint8_t> glyphIndexFor(char c) noexcept {
    if (c >= 'a' && c <= 'z') {
        return static_cast<std::uint8_t>(static_cast<int>(CharTile::LETTER_A) + (c - 'a'));
    }
    if (c >= 'A' && c <= 'Z') {
        return static_cast<std::uint8_t>(static_cast<int>(CharTile::LETTER_A) + (c - 'A'));
    }
    if (c >= '0' && c <= '9') {
        return static_cast<std::uint8_t>(static_cast<int>(CharTile::DIGIT_0) + (c - '0'));
    }
    if (c == '.') return static_cast<std::uint8_t>(CharTile::PERIOD);
    if (c == '-') return static_cast<std::uint8_t>(CharTile::HYPHEN);
    return std::nullopt;
}

// Which of the ramp's font object palettes a run draws through.
enum class Ink : std::uint8_t {
    INK,       // fontSprite - the darkest shade
    DIM,       // fontSpriteDim - the light shade
    SELECTED,  // fontSpriteSelected - the dark shade
};

[[nodiscard]] retropp::PaletteId fontPaletteFor(Ink ink, const TileAtlas& atlas,
                                                std::uint8_t ramp) noexcept {
    const RampPalettes& palettes = palettesFor(atlas, ramp);
    switch (ink) {
        case Ink::DIM:
            return palettes.fontSpriteDim;
        case Ink::SELECTED:
            return palettes.fontSpriteSelected;
        case Ink::INK:
            break;
    }
    return palettes.fontSprite;
}

// Where a character's art is: a cell of the font, a cell of the extras sheet, or nowhere.
[[nodiscard]] std::optional<ResolvedTile> glyphArt(char c, Ink ink, const TileAtlas& atlas,
                                                   std::uint8_t ramp) noexcept {
    const retropp::PaletteId palette = fontPaletteFor(ink, atlas, ramp);
    if (c == '*') {
        return ResolvedTile{.atlas = atlas.glyphExtras, .cell = kAsteriskCell, .palette = palette};
    }
    if (c == ':') {
        return ResolvedTile{.atlas = atlas.glyphExtras, .cell = kColonCell, .palette = palette};
    }
    if (c == '(') {
        return ResolvedTile{.atlas = atlas.glyphExtras, .cell = kOpenParenCell, .palette = palette};
    }
    if (c == ')') {
        return ResolvedTile{.atlas = atlas.glyphExtras, .cell = kCloseParenCell, .palette = palette};
    }
    if (c == '_') {
        return ResolvedTile{.atlas = atlas.glyphExtras, .cell = kUnderscoreCell, .palette = palette};
    }
    if (c == '|') {
        return ResolvedTile{.atlas = atlas.glyphExtras, .cell = kBarCell, .palette = palette};
    }
    const std::optional<std::uint8_t> glyph = glyphIndexFor(c);
    if (!glyph) {
        return std::nullopt;
    }
    ResolvedTile art = resolveSpriteTile(*glyph, TileSheet::GAMEPLAY, /*palette1=*/false, atlas, ramp);
    art.palette      = palette;
    return art;
}

// The entry of an object palette that is the ramp's light shade, which the title screen's line is drawn
// in.
constexpr std::uint16_t kLightShade = 2;

// The palette that reads `color` at index 0, where the line's art keeps its ink. A PaletteId is its
// palette's place in the renderer's one run of colors, so the palette starting `index` colors further on
// has the wanted color first. The art's other index is a hole in the sheet, so no other color is drawn.
constexpr retropp::PaletteId paletteFrom(PaletteColor color) noexcept {
    return static_cast<retropp::PaletteId>(static_cast<std::uint16_t>(color.palette) + color.index);
}

// The underline of a run of `places` characters.
void addUnderline(Sprites& out, const GlyphUnderline& underline, std::size_t places, int x, int y,
                  int pitch, const TileAtlas& atlas, std::uint8_t ramp) {
    const PaletteColor color = underline.color.value_or(
        PaletteColor{.palette = palettesFor(atlas, ramp).sprite0, .index = kLightShade});
    for (std::size_t i = 0; i < places; ++i) {
        const int at = x + static_cast<int>(i) * pitch;
        out.push_back(retropp::Sprite{
            .key = retropp::ObjectKey{"glyph-line-" + std::to_string(at) + "-" + std::to_string(y)},
            .x       = at + underline.offset.x,
            .y       = y + kUnderlineDrop + underline.offset.y,
            .z       = kGlyphZ,
            .atlas   = atlas.glyphExtras,
            .tile    = kUnderlineCell,
            .palette = paletteFrom(color),
        });
    }
}

// Every form: the run through one of the ramp's font object palettes, and its underline.
Sprites glyphRun(std::string_view text, int x, int y, int pitch, const TileAtlas& atlas,
                 std::uint8_t ramp, Ink ink,
                 const std::optional<GlyphUnderline>& underline) {
    Sprites out;
    out.reserve(underline ? 2 * text.size() : text.size());

    for (std::size_t i = 0; i < text.size(); ++i) {
        const std::optional<ResolvedTile> found = glyphArt(text[i], ink, atlas, ramp);
        if (!found) continue;

        const int          at  = x + static_cast<int>(i) * pitch;
        const ResolvedTile art = *found;
        out.push_back(retropp::Sprite{
            .key     = retropp::ObjectKey{"glyph-" + std::to_string(at) + "-" + std::to_string(y)},
            .x       = at,
            .y       = y,
            .z       = kGlyphZ,
            .atlas   = art.atlas,
            .tile    = art.cell,
            .palette = art.palette,
        });
    }
    if (underline) {
        addUnderline(out, *underline, text.size(), x, y, pitch, atlas, ramp);
    }
    return out;
}

}  // namespace

Sprites Glyphs(std::string_view text, int x, int y, int pitch, const TileAtlas& atlas,
               std::uint8_t ramp, std::optional<GlyphUnderline> underline) {
    return glyphRun(text, x, y, pitch, atlas, ramp, Ink::INK, underline);
}

Sprites DimGlyphs(std::string_view text, int x, int y, int pitch, const TileAtlas& atlas,
                  std::uint8_t ramp, std::optional<GlyphUnderline> underline) {
    return glyphRun(text, x, y, pitch, atlas, ramp, Ink::DIM, underline);
}

Sprites SelectedGlyphs(std::string_view text, int x, int y, int pitch, const TileAtlas& atlas,
                       std::uint8_t ramp, std::optional<GlyphUnderline> underline) {
    return glyphRun(text, x, y, pitch, atlas, ramp, Ink::SELECTED, underline);
}

std::vector<std::string_view> wrapText(std::string_view text, std::size_t width) {
    std::vector<std::string_view> lines;
    std::size_t                   start = 0;

    while (start < text.size()) {
        if (text.size() - start <= width) {
            lines.push_back(text.substr(start));
            break;
        }
        std::size_t cut = text.rfind(' ', start + width);
        if (cut == std::string_view::npos || cut <= start) {
            cut = start + width;  // one long word: cut it at the width
        }
        lines.push_back(text.substr(start, cut - start));
        start = cut < text.size() && text[cut] == ' ' ? cut + 1 : cut;
    }
    return lines;
}

}  // namespace kirpich::render
