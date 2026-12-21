#include "render/screens/palette_rotation/screen.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

#include "render/components/back_button.h"
#include "render/components/backdrop.h"
#include "render/components/background_layer.h"
#include "render/components/glyphs.h"
#include "render/components/page_arrows.h"
#include "render/components/palette_preview.h"
#include "render/components/preview_backdrop.h"
#include "render/components/selector.h"
#include "render/components/sprite_layer.h"
#include "render/palettes.h"          // kRotationRamp
#include "render/rotation_presets.h"  // presetRotationName
#include "render/screens/palette_rotation/layout.h"
#include "render/screens/palette_rotation/level_grid_digits.h"
#include "render/screens/palette_rotation/level_grid_swatches.h"
#include "systems/frame_palette.h"                            // rotationPalettes
#include "systems/rotation_walk.h"                            // rotationWalkPlace

namespace kirpich::render {

using namespace palette_rotation;

static_assert(kirpich::kCustomRotationSlotCount <= 99,
              "a slot past the ninety-ninth has no room in the two digits after the C");

namespace {

using kirpich::PaletteRotation;
using kirpich::RotationScreenRow;

// The word the selector reads for `off` and for each preset; nothing for CUSTOM, which reads its slot.
[[nodiscard]] constexpr std::string_view modeName(PaletteRotation mode) noexcept {
    return mode == PaletteRotation::OFF ? std::string_view{"off"} : presetRotationName(mode);
}

// What the selector reads for the stop it stands on: the mode's name; for a slot, its name, or `C` and its number as
// two digits where it has no name; `C` alone for a rotation saved in no slot.
std::string rotationValueText(std::optional<systems::RotationChoice> stop,
                              const kirpich::CustomRotations&        rotations) {
    if (!stop) {
        return "C";
    }
    if (stop->mode != PaletteRotation::CUSTOM) {
        return std::string{modeName(stop->mode)};
    }
    const std::string name = kirpich::rotationNameText(rotations.slots[stop->slot - 1].name);
    if (!name.empty()) {
        return name;
    }
    return (stop->slot < 10 ? "C0" : "C") + std::to_string(stop->slot);
}

// The item that opens the rotation editor.
Sprites EditorItem(const TileAtlas& atlas, std::uint8_t ramp) {
    return Glyphs(kEditorItem, kLabelX, kEditorY, kGlyph, atlas, ramp);
}

// The colors the grid shows: the mode's ten palettes, or the player's own palette at every level while
// the mode is OFF.
LevelColors levelColors(const kirpich::Settings& s, const kirpich::CustomRotations& rotations,
                        const TileAtlas& atlas) {
    LevelColors out{};
    if (const RotationPalettes* palettes = systems::rotationPalettes(s, rotations.working)) {
        for (std::size_t level = 0; level < out.size(); ++level) {
            const ShadeRamp& p = (*palettes)[level];
            out[level]         = {p.darkest, p.dark, p.light, p.lightest};
        }
        return out;
    }
    out.fill(shadesOf(atlas, kirpich::paletteIndexOf(s)));
    return out;
}

retropp::DrawLayer Menu(const kirpich::RotationScreenState& ui, const kirpich::Settings& s,
                        const kirpich::CustomRotations& rotations, bool blinkOn,
                        const TileAtlas& atlas, std::uint8_t ramp) {
    // Where the selector stands on the walk - its kept place, or where the settings stand - so the arrows stand
    // where a step can go, and the value is the stop at that place.
    const systems::WalkPlace place = systems::rotationWalkPlace(s, &rotations, ui.place);
    return SpriteLayer("rotation-content", kContentZ, {
        Glyphs(kHeading, kHeadingX, kHeadingY, kGlyph, atlas, ramp),
        LevelGridDigits(atlas, ramp),
        EditorItem(atlas, ramp),
        Selector(kSelectorLayout, kSelectorLabel,
                 rotationValueText(systems::rotationChoiceAtPlace(s, &rotations, place.index), rotations),
                 place.index, place.count,
                 /*locked=*/false, atlas, ramp),
        blinkOn ? Glyphs("-", kCursorX, rowY(ui.row), kGlyph, atlas, ramp) : Sprites{},
        PageArrows("rotation", /*up=*/false, /*down=*/true, atlas, ramp),
        BackButton(ui.mouseHere, atlas, ramp),
    }, LayerOptions{.regions = LevelGridSwatches(levelColors(s, rotations, atlas))});
}

// The held preview: the heading, then the words, the pieces and the `level` item, all through the
// level's palette.
retropp::DrawLayer Preview(std::uint8_t level, const TileAtlas& atlas, std::uint8_t preview) {
    return SpriteLayer("rotation-preview", kContentZ, {
        Glyphs(kHeading, kHeadingX, kHeadingY, kGlyph, atlas, preview),
        PalettePreview(atlas, preview, level),
    });
}

}  // namespace

Layers PaletteRotationScreen(const kirpich::RotationScreenState& ui, const kirpich::Settings& s,
                             const kirpich::CustomRotations& rotations, bool blinkOn,
                             const TileAtlas& atlas) {
    // The screen is a menu and draws through the palette the player chose, as every screen outside a
    // round does. The held preview is the one part drawn through the level's palette: the rotation set
    // while a rotation is on, the player's own palette while it is off - which is what every level
    // looks like then.
    const std::uint8_t ramp    = kirpich::paletteIndexOf(s);
    const std::uint8_t preview = s.paletteRotation == PaletteRotation::OFF ? ramp : kRotationRamp;
    return {
        ui.previewing ? BackgroundLayer("rotation-backdrop", 0, PreviewBackdrop(atlas, preview))
                      : BackgroundLayer("rotation-backdrop", 0, Backdrop(atlas, ramp)),
        ui.previewing ? Preview(ui.previewLevel, atlas, preview)
                      : Menu(ui, s, rotations, blinkOn, atlas, ramp),
    };
}

}  // namespace kirpich::render
