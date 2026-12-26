#include "render/screens/palette_settings/screen.h"

#include <string>

#include "render/components/back_button.h"
#include "render/components/backdrop.h"
#include "render/components/background_layer.h"
#include "render/components/glyphs.h"
#include "render/components/cell_grid.h"
#include "render/components/page_arrows.h"
#include "render/components/piece_preview.h"
#include "render/components/selector.h"
#include "render/components/sprite_layer.h"
#include "render/palettes.h"                  // kShadeRampCount
#include "render/screens/palette_settings/layout.h"
#include "render/screens/palette_settings/ramp_swatch.h"
#include "systems/palette_walk.h"             // paletteChoiceOf, paletteChoiceText, paletteWalkPlace

namespace kirpich::render {

using namespace palette_settings;

// The number is counted from one and takes one or two cells; a slot takes the C and two digits, which
// is the whole value field.
static_assert(kShadeRampCount <= 99,
              "a palette past the ninety-ninth has no room in the two cells its number is drawn in");
static_assert(kirpich::kCustomPaletteSlotCount <= 99,
              "a slot past the ninety-ninth has no room in the two cells after the C");

Layers PaletteSettingsScreen(const kirpich::PaletteSettingsState& ui, const kirpich::Settings& s,
                             const kirpich::CustomPalettes& palettes, bool blinkOn, const TileAtlas& atlas) {
    const std::uint8_t index  = kirpich::paletteIndexOf(s);
    const bool         locked = kirpich::paletteLocked(s);
    // Where the selector stands on the walk - its kept place, or where the settings stand - so the arrows stand
    // where a step can go.
    const systems::PaletteWalkPlace place = systems::paletteWalkPlace(s, &palettes, ui.place);
    // The stop at that place: the ramp's number, `C` and the slot as two digits, or `C` alone; the locked value
    // while locked.
    const std::string value =
        locked ? std::string{kLockedValue}
               : systems::paletteChoiceText(systems::paletteChoiceAtPlace(s, &palettes, place.index));

    return {
        BackgroundLayer("palette-backdrop", 0, Backdrop(atlas, index)),
        SpriteLayer("palette-content", kContentZ, {
            Glyphs(kHeading, kHeadingX, kHeadingY, kPitch, atlas, index),
            Selector(kPaletteRowLayout, kPaletteLabel, value, place.index, place.count, {.locked = locked}, atlas,
                     index),
            blinkOn ? Glyphs("-", kCursorX, kCursorY, kPitch, atlas, index) : Sprites{},
            PiecePreview("palette-piece", atlas, index),
            PageArrows("palette", /*up=*/true, /*down=*/true, atlas, index),
            BackButton(ui.mouseHere, atlas, index),
        }, LayerOptions{.regions = RampSwatch(atlas, index)}),
    };
}

}  // namespace kirpich::render
