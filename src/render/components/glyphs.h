#pragma once

// A run of text, as sprites - one per character.
//
// Sprites rather than cells, so a run sits where it reads best instead of on the background's
// eight-pixel grid, and so it draws over whatever is behind it: through an object palette only the
// ink lands. It is the same way the Type C rise picker puts its digits inside the box's compartments.
//
// The font has the letters, the digits, a period and a hyphen; an asterisk, a colon, the two
// parentheses, an underscore, a vertical bar, a question mark and an exclamation mark draw from the port's own
// extras sheet
// (render/glyph_extras.h) through the same palettes. A character neither can spell takes its place in
// the run and draws nothing. Each glyph is named for where it sits, so a run keeps its identity between
// frames without being handed a name.

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>
#include <vector>

#include "render/tile_atlas.h"
#include "render/types.h"

namespace kirpich::render {

// One color of one uploaded palette: entry `index` of `palette`, counted from 0. Any palette the renderer
// holds will do, and the color follows it: when the palette's colors change, what names one of them
// changes too. One of the game's own shades is an entry of a set's `content` palette, darkest first:
//
//     PaletteColor{.palette = palettesFor(atlas, ramp).content, .index = 3}   // the ramp's lightest
//
// `index` must be inside the palette. A PaletteId does not carry its length, so an index past the end
// names a color of some other palette.
struct PaletteColor {
    retropp::PaletteId palette{};
    std::uint16_t      index = 0;

    friend constexpr bool operator==(const PaletteColor&, const PaletteColor&) = default;
};

// The palette that reads `color` at index 0, for art that inks one index and leaves the rest see-through. A
// PaletteId is its palette's place in the renderer's one run of colors, so the palette starting `index` colors
// further on begins with the one named.
[[nodiscard]] constexpr retropp::PaletteId paletteFrom(PaletteColor color) noexcept {
    return static_cast<retropp::PaletteId>(static_cast<std::uint16_t>(color.palette) + color.index);
}

// A distance in pixels from where something stands: right and down are positive, left and up negative.
struct PixelOffset {
    int x = 0;
    int y = 0;

    friend constexpr bool operator==(const PixelOffset&, const PixelOffset&) = default;
};

// The underline any of the three forms below can carry: the title screen's line, a tile under every place
// of the run, spaces included, so at a pitch of eight or less it is one unbroken line. It inks one pixel
// row, and each tile is named `glyph-line-<x>-<y>` after the place it belongs to.
//
// Left as it is made, GlyphUnderline{}, it is in the ramp's light shade, as the title's is, and stands
// kUnderlineDrop pixels below the top of the run, touching the letters. `color` draws it in any color of
// any palette instead, and `offset` moves it from there: {.y = 1} leaves the blank row the title's items
// have. Moved up into the run it is drawn over the letters.
struct GlyphUnderline {
    std::optional<PaletteColor> color{};
    PixelOffset                 offset{};

    friend constexpr bool operator==(const GlyphUnderline&, const GlyphUnderline&) = default;
};

// How far below the top of its text the underline stands with no offset: the row under the letters' last.
inline constexpr int kUnderlineDrop = 7;

// `text` in ink, its top-left corner at (x, y) and `pitch` pixels from one character to the next, with
// `underline` under it when one is given.
[[nodiscard]] Sprites Glyphs(std::string_view text, int x, int y, int pitch, const TileAtlas& atlas,
                             std::uint8_t ramp,
                             std::optional<GlyphUnderline> underline = std::nullopt);

// The same run, faded: the ramp's dim object palette, inked in the light shade - the way a locked
// achievement's badge is drawn. It is for text that is present but has nothing to do, such as a menu
// item that cannot act right now. The glyphs are named as Glyphs names them, so a run that dims or
// brightens keeps its identity.
[[nodiscard]] Sprites DimGlyphs(std::string_view text, int x, int y, int pitch,
                                const TileAtlas& atlas, std::uint8_t ramp,
                                std::optional<GlyphUnderline> underline = std::nullopt);

// The same run, selected: the ramp's selected font palette, inked in the dark shade. It is for text
// being edited, such as a value the player has entered. The glyphs are named as Glyphs names them, so
// a run that becomes selected keeps its identity.
[[nodiscard]] Sprites SelectedGlyphs(std::string_view text, int x, int y, int pitch,
                                     const TileAtlas& atlas, std::uint8_t ramp,
                                     std::optional<GlyphUnderline> underline = std::nullopt);

// Break a passage into lines of at most `width` characters, on word boundaries. A word longer than
// the width is cut into pieces of it. The lines point into `text`, so it must outlive them.
[[nodiscard]] std::vector<std::string_view> wrapText(std::string_view text, std::size_t width);

}  // namespace kirpich::render
