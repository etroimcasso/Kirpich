#include "render/screens/dmg_screen/screen.h"

#include <string>
#include <string_view>

#include "render/components/background_layer.h"
#include "render/components/glyphs.h"
#include "render/components/page_arrows.h"
#include "render/components/piece_preview.h"
#include "render/components/preview_backdrop.h"
#include "render/components/sliding_piece.h"
#include "render/components/sprite_layer.h"
#include "render/screens/dmg_screen/layout.h"
#include "render/components/selector.h"
#include "render/screens/dmg_screen/row_options.h"

namespace kirpich::render {

using namespace dmg_screen;

namespace {

using kirpich::DmgEnabled;
using kirpich::DmgScreenRow;

// What the selection row reads.
[[nodiscard]] constexpr std::string_view enabledValue(DmgEnabled enabled) noexcept {
    switch (enabled) {
        case DmgEnabled::ALL:
            return kAllValue;
        case DmgEnabled::CUSTOM:
            return kCustomValue;
        case DmgEnabled::OFF:
            break;
    }
    return kOffValue;
}

// A row as its selector, reading `option`, with the options the settings give it (dmgRowOptions).
Sprites Row(const kirpich::Settings& s, DmgScreenRow row, std::string_view label, std::string_view option,
            const TileAtlas& atlas, std::uint8_t ramp) {
    const kirpich::DmgRowOptions options = kirpich::dmgRowOptions(s, row);
    return Selector(selectorLayout(row), label, option, options.index, options.count, {.locked = options.locked}, atlas,
                    ramp);
}

// A part's row: `off` or `on`.
Sprites PartRow(const kirpich::Settings& s, DmgScreenRow row, std::string_view label, bool on, const TileAtlas& atlas,
                std::uint8_t ramp) {
    return Row(s, row, label, on ? kOnValue : kOffValue, atlas, ramp);
}

}  // namespace

Layers DmgScreen(const kirpich::DmgScreenState& ui, const kirpich::Settings& s, bool blinkOn,
                 const TileAtlas& atlas) {
    // The palette the game is drawn in: the custom set while a custom palette is in use.
    const std::uint8_t index = kirpich::paletteIndexOf(s);
    // The parts read every part on at ALL and the custom parts otherwise, each row dimmed while it is locked.
    const kirpich::DmgParts parts = kirpich::dmgPartsSelected(s);

    return {
        BackgroundLayer("dmg-backdrop", 0, PreviewBackdrop(atlas, index)),
        SpriteLayer("dmg-content", kContentZ, {
            PageArrows("dmg", /*up=*/true, /*down=*/false, atlas, index),
            Glyphs(kHeading, kHeadingX, kHeadingY, kGlyph, atlas, index),
            Row(s, DmgScreenRow::ENABLED, kEnabledLabel, enabledValue(s.dmg.enabled), atlas, index),
            PartRow(s, DmgScreenRow::TINT, kTintLabel, parts.tint, atlas, index),
            PartRow(s, DmgScreenRow::GHOST, kGhostLabel, parts.ghost, atlas, index),
            PartRow(s, DmgScreenRow::GRID, kGridLabel, parts.grid, atlas, index),
            PartRow(s, DmgScreenRow::SHADOW, kShadowLabel, parts.shadow, atlas, index),
            PartRow(s, DmgScreenRow::TEXTURE, kTextureLabel, parts.texture, atlas, index),
            Row(s, DmgScreenRow::CONTRAST, kContrastLabel, std::to_string(s.dmg.contrast), atlas, index),
            blinkOn ? Glyphs("-", kCursorX, rowY(ui.row), kGlyph, atlas, index) : Sprites{},
            PiecePreview("dmg-preview", atlas, index),
            SlidingPiece("dmg-sliding-piece", kSlidingPieceKind, kSlidingPieceTrackX,
                         kSlidingPieceY, ui.slideOffset, kPiecePreviewZ, atlas, index),
        }),
    };
}

}  // namespace kirpich::render
