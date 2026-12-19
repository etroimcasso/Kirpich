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
#include "render/components/selector_row.h"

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

// One part's row: `on` or `off`, with the arrow toward the other value.
Sprites PartRow(DmgScreenRow row, std::string_view label, bool on, bool locked,
                const TileAtlas& atlas, std::uint8_t ramp) {
    return SelectorRow(selectorLayout(row), label, on ? kOnValue : kOffValue, /*left=*/on, /*right=*/!on, locked,
                       atlas, ramp);
}

}  // namespace

Layers DmgScreen(const kirpich::DmgScreenState& ui, const kirpich::Settings& s, bool blinkOn,
                 const TileAtlas& atlas) {
    // The palette the game is drawn in: the custom set while a custom palette is in use.
    const std::uint8_t index = kirpich::paletteIndexOf(s);
    // The parts read every part on at ALL and the custom parts otherwise, and lock while OFF.
    const kirpich::DmgParts parts  = kirpich::dmgPartsSelected(s);
    const bool              locked = kirpich::dmgPartsLocked(s);
    const DmgEnabled        enabled = s.dmg.enabled;

    return {
        BackgroundLayer("dmg-backdrop", 0, PreviewBackdrop(atlas, index)),
        SpriteLayer("dmg-content", kContentZ, {
            PageArrows("dmg", /*up=*/true, /*down=*/false, atlas, index),
            Glyphs(kHeading, kHeadingX, kHeadingY, kGlyph, atlas, index),
            SelectorRow(selectorLayout(DmgScreenRow::ENABLED), kEnabledLabel, enabledValue(enabled),
                        /*left=*/enabled != DmgEnabled::OFF,
                        /*right=*/enabled == DmgEnabled::OFF ||
                            (enabled == DmgEnabled::ALL && kirpich::dmgCustomOffered(s)),
                        /*locked=*/false, atlas, index),
            PartRow(DmgScreenRow::TINT, kTintLabel, parts.tint, locked, atlas, index),
            PartRow(DmgScreenRow::GHOST, kGhostLabel, parts.ghost, locked, atlas, index),
            PartRow(DmgScreenRow::GRID, kGridLabel, parts.grid, locked, atlas, index),
            PartRow(DmgScreenRow::SHADOW, kShadowLabel, parts.shadow, locked, atlas, index),
            PartRow(DmgScreenRow::TEXTURE, kTextureLabel, parts.texture, locked, atlas, index),
            SelectorRow(selectorLayout(DmgScreenRow::CONTRAST), kContrastLabel, std::to_string(s.dmg.contrast),
                        /*left=*/s.dmg.contrast > kirpich::kDmgContrastMin,
                        /*right=*/s.dmg.contrast < kirpich::kDmgContrastMax, locked, atlas, index),
            blinkOn ? Glyphs("-", kCursorX, rowY(ui.row), kGlyph, atlas, index) : Sprites{},
            PiecePreview("dmg-preview", atlas, index),
            SlidingPiece("dmg-sliding-piece", kSlidingPieceKind, kSlidingPieceTrackX,
                         kSlidingPieceY, ui.slideOffset, kPiecePreviewZ, atlas, index),
        }),
    };
}

}  // namespace kirpich::render
