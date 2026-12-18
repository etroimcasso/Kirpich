#pragma once

// The tile art: uploading the extracted sheets, and turning a board cell's tile index into the
// picture it names.
//
// A tile index is not a picture on its own. The original keeps one tile block and rewrites it when
// it changes screens, so index $30 is one glyph while the copyright art is loaded and a different
// one while the gameplay art is. The port keeps every sheet uploaded at once and resolves the index
// against the regime the simulation is in (kirpich::TileSheet), which is the same answer arrived at
// from the other side.
//
// The relation itself is read out of the two loaders. Both begin with LoadFontTiles
// (tetris.asm:6378-6392), which expands the 39-tile 1bpp font into the first 39 slots of the block,
// so indices $00-$26 mean the same glyph under either regime. They differ after that:
//
//   LoadCopyrightAndTitleScreenTiles (:6394-6398) copies straight on from where the font ended, so
//   the copyright-and-title art occupies $27 upward - its slot i at index $27 + i.
//
//   LoadGameplayTiles (:6368-6376) copies ten tiles from that same art to the same place, then the
//   config-and-gameplay art to index $30. The second copy overlaps the first by one tile and wins,
//   so nine tiles of the copyright art survive at $27-$2F and the gameplay art runs from $30 up.
//
// Those nine surviving tiles are not an accident worth routing around: index $2F is the board's
// empty cell (CharTile::SPACE), and it is the last of them. Carrying them is what lets one blank
// tile mean blank on every screen.
//
// Both loaders copy more than their art holds - the disassembly's own comments call the surplus
// garbage - so an index past the real tiles named a picture nobody authored. Those indices resolve
// to the empty cell here rather than throwing: the original draws whatever the block happens to
// contain, and a screen the port has not finished should look wrong, not crash.

#include <array>
#include <cstdint>
#include <optional>

#include <retropp/image.h>     // AtlasId
#include <retropp/palette.h>   // PaletteId, Rgba8
#include <retropp/renderer.h>  // Renderer

#include "render/palettes.h"      // ShadeRamp, kShadeRampCount
#include "state/display_state.h"  // TileSheet

namespace kirpich::render {

// Which sheet a tile index draws from. Distinct from kirpich::TileSheet, which names a regime: a
// regime chooses between these, and the font belongs to both.
enum class TileSource : std::uint8_t {
    FONT,               // font.png - indices $00-$26 under the two regimes that load a font
    COPYRIGHT_TITLE,    // copyrightandtitlescreen.png
    GAMEPLAY,           // configandgameplay.png
    MULTIPLAYER_BURAN,  // multiplayerandburan.png
};

// Where a tile index's art sits: which sheet, and which cell of it. The cell index is the tile's
// position in the sheet's own reading order, which is what a TileCell's `tile` field means.
struct TileLocation {
    TileSource    source = TileSource::FONT;
    std::uint16_t cell   = 0;

    friend constexpr bool operator==(const TileLocation&, const TileLocation&) = default;
};

// How many real tiles each sheet holds. The sheets are padded out to a whole row of 16, so the
// files are larger than these; a cell past the real count is art nobody drew.
inline constexpr std::uint16_t kFontTileCount             = 39;   // $00-$26
inline constexpr std::uint16_t kCopyrightTitleTileCount   = 119;
inline constexpr std::uint16_t kGameplayTileCount         = 197;
inline constexpr std::uint16_t kMultiplayerBuranTileCount = 207;

// The first index past the font, where each regime's own art begins.
inline constexpr std::uint8_t kContentTileBase = 0x27;

// The index the config-and-gameplay art starts at under the gameplay regime ($8300 / $10).
inline constexpr std::uint8_t kGameplayTileBase = 0x30;

// Tiles of the copyright-and-title art that survive under the gameplay regime, at kContentTileBase.
inline constexpr std::uint16_t kCarriedCopyrightTiles = kGameplayTileBase - kContentTileBase;  // 9

// Resolve a tile index to its art under a regime. Pure - no renderer, no upload, no device. A shade
// ramp does not enter into it: a ramp changes the colours a sample means, never which art a tile
// index names.
[[nodiscard]] TileLocation locateTile(std::uint8_t index, TileSheet sheet) noexcept;

// The uploaded sheets and the palettes their samples index through.
//
// Two palettes, not one, because the two bit depths do not share an index space. The extractor
// writes each sample as its own palette index (docs/contracts/tile-graphics.md): a 2bpp tile yields
// 0-3 and the 1bpp font yields 0-1, and in both cases the decode inverts, so 0 is the darkest shade
// and the top value is white. A four-entry ramp is therefore right for the content sheets and a
// two-entry one for the font; each is the identity for its own sheet.
// Objects need their own palettes, for two reasons that compound.
//
// The first is transparency. An object's lowest colour is not a shade at all - it is see-through,
// which is what lets a sprite be a shape rather than a rectangle. The background has no such colour;
// its lowest value is a real shade. So a sprite drawn through a background palette would come out on
// a solid card, and the palettes cannot be shared.
//
// The second is which entry that is. The decode inverts (docs/contracts/tile-graphics.md), so a
// sample's palette index counts down from the darkest shade while the hardware colour it came from
// counts up - and the see-through colour, being the hardware's lowest, is the port's HIGHEST index.
// It is the last entry of each ramp, never the first.
//
// The game keeps two object palettes and uses both (tetris.asm:296-300): the first is the plain
// ramp, the second re-maps the two middle colours, and the ending's dancers select it for two of
// their performers. The font needs neither variant - its expansion writes only the darkest colour
// and the see-through one (LoadFontTiles, :6383-6387), and both object palettes agree on those two,
// so one font palette serves whichever is selected.
inline constexpr retropp::Rgba8 kShadeTransparent{.r = 0x00, .g = 0x00, .b = 0x00, .a = 0x00};

// The nine palettes one shade ramp produces. A ramp changes what the four shades are; these are the
// nine ways the renderer needs them arranged, and every one of them is rebuilt per ramp.
struct RampPalettes {
    retropp::PaletteId font{};     // two entries: the darkest shade and the lightest
    retropp::PaletteId content{};  // four entries: the whole ramp, darkest first

    // The font again, inked in the light shade rather than the darkest. It is how the config screen
    // says a choice is not the one selected: both labels are drawn, the selected one in ink and the
    // other in grey, which is the distinction the screen's own A-TYPE / B-TYPE labels carry.
    retropp::PaletteId fontDim{};

    // The object palettes. Same ramps, last entry see-through.
    retropp::PaletteId fontSprite{};  // font art drawn as an object; serves both object palettes
    retropp::PaletteId sprite0{};     // the plain ramp
    retropp::PaletteId sprite1{};     // the variant the dancers select

    // The object palettes again, inked in the light shade - what the dim font is to the font. They
    // say an object is present but not active, the way the config screen says a choice is not the
    // selected one. Fading within the ramp rather than swapping to another ramp is what makes the
    // difference hold for every ramp, including one whose darkest shade is black.
    retropp::PaletteId fontSpriteDim{};
    retropp::PaletteId spriteDim{};

    // The font drawn as an object, inked in the dark shade: text that is selected for editing. Darker
    // than the dim font and lighter than the ink, so it reads apart from both on every ramp, a ramp
    // whose darkest shade is black included.
    retropp::PaletteId fontSpriteSelected{};
};

struct TileAtlas {
    retropp::AtlasId font{};
    retropp::AtlasId copyrightTitle{};
    retropp::AtlasId gameplay{};
    // Selected by the two launch scenes, which load it whole over the base of the tile block. The
    // link-cable screens load the same sheet.
    retropp::AtlasId multiplayerBuran{};

    // The glyphs the font lacks (render/glyph_extras.h), in the font's index convention, so they draw
    // through the font palettes. Uploaded from source, not from an extracted sheet.
    retropp::AtlasId glyphExtras{};

    // Four flat cells, cell `i` filled with index `i`, and a checkered one for a transparent pixel
    // (render/solid_cells.h): a grid of single shades, the icon editor's canvas, is drawn from it. Uploaded from
    // source with no see-through index, so every shade shows, the lightest included.
    retropp::AtlasId solid{};

    // The palette the canvas's checkered cell is drawn through: grey and white (kCheckerColors,
    // render/solid_cells.h), the same whatever palette the canvas is shown in. Uploaded once and never changed.
    retropp::PaletteId transparentChecker{};

    // The shoulders the big winner of a victory screen wears under a player's own icon
    // (render/shoulders_pixels.h): Mario's in both poses, Luigi's standing, and Luigi's with his arms up. Each is
    // loaded from the picture src/assets/winner_pictures.h makes beside the extracted sheets, with
    // kTransparentPixel its one hole. Nothing when the picture is missing or will not load, and then the winner
    // wears none in the poses it is for.
    std::optional<retropp::AtlasId> marioShoulders{};
    std::optional<retropp::AtlasId> luigiShoulders{};
    std::optional<retropp::AtlasId> luigiArmsUpShoulders{};

    // The hand the big Mario raises beside a player's own icon (render/raised_hand_pixels.h), loaded the same
    // way from the picture made beside the sheets. Nothing when the picture is missing or will not load, and
    // then the hand's own object is drawn.
    std::optional<retropp::AtlasId> marioRaisedHand{};

    // The lower part of the arm the big Luigi raises beside a player's own icon (render/raised_arm_pixels.h),
    // loaded the same way. Nothing when the picture is missing or will not load, and then that part of the
    // arm is not drawn.
    std::optional<retropp::AtlasId> luigiRaisedArm{};

    // One set per shade ramp, all uploaded at startup. Switching ramps is choosing between them, the
    // same way choosing a tile sheet is: nothing is uploaded or released when a player changes one.
    std::array<RampPalettes, kShadeRampCount> palettes{};

    // The player's custom palette: one more set, uploaded at startup from freshCustomPalette and
    // changed in place by updateCustomPalette whenever the custom palette changes. Index kCustomRamp
    // selects it. `customShades` is what the set currently draws, kept beside the handles for the
    // components that show a palette's colors rather than draw through them (shadesOf).
    RampPalettes custom{};
    ShadeRamp    customShades = freshCustomPalette();

    // The set a round is drawn through while its level's palette is on: one more live set, uploaded
    // at startup from freshCustomPalette and changed in place by updateRotationPalette. The host's
    // per-tick reconcile writes it (src/systems/frame_palette.h); no screen does. Index kRotationRamp
    // selects it, and `rotationShades` is what it currently draws.
    RampPalettes rotation{};
    ShadeRamp    rotationShades = freshCustomPalette();

    // The icon editor's canvas palette: four entries, darkest first, uploaded at startup from
    // freshCustomPalette and changed in place by updatePreviewPalette when the editor steps its preview.
    // One palette rather than a RampPalettes set, because only the canvas and the pixel grid over it are drawn
    // through it and they need one arrangement; no palette index names it, so nothing else can be drawn in it
    // by mistake.
    // `previewShades` is what it currently holds.
    retropp::PaletteId preview{};
    ShadeRamp          previewShades = freshCustomPalette();
};

// The nine palettes one shade ramp produces, as colors: what uploadTileAtlas uploads per ramp and
// what updateCustomPalette and updateRotationPalette write over the two live sets. One builder for
// all of them, so a live set is arranged exactly as a built-in's is.
struct RampPaletteColors {
    std::array<retropp::Rgba8, 2> font{};
    std::array<retropp::Rgba8, 4> content{};
    std::array<retropp::Rgba8, 2> fontDim{};
    std::array<retropp::Rgba8, 2> fontSprite{};
    std::array<retropp::Rgba8, 4> sprite0{};
    std::array<retropp::Rgba8, 4> sprite1{};
    std::array<retropp::Rgba8, 2> fontSpriteDim{};
    std::array<retropp::Rgba8, 4> spriteDim{};
    std::array<retropp::Rgba8, 2> fontSpriteSelected{};

    friend constexpr bool operator==(const RampPaletteColors&, const RampPaletteColors&) = default;
};

[[nodiscard]] RampPaletteColors rampPaletteColors(const ShadeRamp& shades) noexcept;

// The set a palette index draws through: the custom set for kCustomRamp, the rotation set for
// kRotationRamp, otherwise the built-in ramp the index names, clamped into the table as a stored
// number is.
[[nodiscard]] const RampPalettes& palettesFor(const TileAtlas& atlas, std::uint8_t index) noexcept;

// A palette index's four colors, darkest first, for anything that shows them rather than draws
// through them: a live set's current colors for kCustomRamp and kRotationRamp, the table's for a
// built-in.
[[nodiscard]] std::array<retropp::Rgba8, 4> shadesOf(const TileAtlas& atlas,
                                                     std::uint8_t     index) noexcept;

// Give the custom set new colors. The nine handles keep their ids and draw `shades` from the next
// frame on - one call per change, nine palette updates, one submission - and `customShades` records
// what they now hold. Throws what Renderer::updatePalette throws on a GPU failure.
void updateCustomPalette(retropp::Renderer& renderer, TileAtlas& atlas, const ShadeRamp& shades);

// The same for the rotation set: its nine handles draw `shades` from the next frame on, and
// `rotationShades` records what they now hold. Throws what Renderer::updatePalette throws.
void updateRotationPalette(retropp::Renderer& renderer, TileAtlas& atlas, const ShadeRamp& shades);

// Give the canvas palette new colors: it draws `shades` from the next frame on, and `previewShades` records
// them. Throws what Renderer::updatePalette throws.
void updatePreviewPalette(retropp::Renderer& renderer, TileAtlas& atlas, const ShadeRamp& shades);

// The four DMG shades, darkest first - the order the decode's inversion produces. They are the first
// shade ramp (src/render/palettes.h), which is what a build draws in until a player picks another.
inline constexpr retropp::Rgba8 kShadeDarkest  = kShadeRamps[kDefaultShadeRamp].darkest;
inline constexpr retropp::Rgba8 kShadeDark     = kShadeRamps[kDefaultShadeRamp].dark;
inline constexpr retropp::Rgba8 kShadeLight    = kShadeRamps[kDefaultShadeRamp].light;
inline constexpr retropp::Rgba8 kShadeLightest = kShadeRamps[kDefaultShadeRamp].lightest;

// Upload every sheet, the glyphs the font lacks, the solid cells, every ramp's palettes, the two live sets
// and the canvas palette, and load the four pictures made for the big winner (src/assets/winner_pictures.h).
// Call once, after the assets are present. Throws whatever the engine's loaders throw when a sheet is missing
// or will not decode; one of those four pictures that is missing or will not decode is logged as a warning and
// left out.
[[nodiscard]] TileAtlas uploadTileAtlas(retropp::Renderer& renderer);

// A resolved cell: everything a TileCell needs to name a picture.
struct ResolvedTile {
    retropp::AtlasId   atlas{};
    std::uint16_t      cell = 0;
    retropp::PaletteId palette{};

    friend constexpr bool operator==(const ResolvedTile&, const ResolvedTile&) = default;
};

// locateTile, carried through to the uploaded handles. `ramp` picks which palettes the cell is drawn
// through - a built-in ramp's, the custom set's for kCustomRamp, or the rotation set's for
// kRotationRamp; out-of-range values clamp, so a stored ramp can never name nothing.
[[nodiscard]] ResolvedTile resolveTile(std::uint8_t index, TileSheet sheet, const TileAtlas& atlas,
                                       std::uint8_t ramp = kDefaultShadeRamp) noexcept;

// The same, for a tile drawn as an object: same sheet and cell, an object palette instead of a
// background one. `palette1` selects the variant ramp, as the object's own attribute does.
[[nodiscard]] ResolvedTile resolveSpriteTile(std::uint8_t index, TileSheet sheet, bool palette1,
                                             const TileAtlas& atlas,
                                             std::uint8_t ramp = kDefaultShadeRamp) noexcept;

// The same again, faded - the same sheet and cell through the ramp's dim object palette. It is for an
// object that is present but not active, such as a badge not yet earned, and it fades within the
// player's own ramp rather than falling back to another one: a ramp whose darkest shade is black is
// indistinguishable from any other ramp's black, so a difference carried by hue alone is no
// difference at all on those.
[[nodiscard]] ResolvedTile resolveDimSpriteTile(std::uint8_t index, TileSheet sheet,
                                                const TileAtlas& atlas,
                                                std::uint8_t ramp = kDefaultShadeRamp) noexcept;

}  // namespace kirpich::render
