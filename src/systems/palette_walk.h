#pragma once

// The palette walk: every palette the game offers a player, in the order a selector steps through
// them. It is one sequence - the eighty built-in ramps in order, then every present slot of the
// player's custom palettes in slot order - so with slots 1, 4 and 7 saved it runs
// `... 79, 80, C01, C04, C07` as the Palette screen shows it.
//
// A position on the walk is a PaletteChoice. The Palette screen steps the player's settings along it
// (src/systems/palette_settings_screen.h), and anything else that picks one of the game's palettes
// walks the same sequence with the same end stops.

#include <cstdint>
#include <optional>
#include <string>

#include "render/palettes.h"         // ShadeRamp
#include "state/custom_palettes.h"   // CustomPalettes
#include "state/settings.h"          // Settings
#include "systems/walk_place.h"      // WalkPlace

namespace kirpich::systems {

// One stop on the walk: a built-in ramp 0-79, or a present custom slot numbered 1-99.
struct PaletteChoice {
    bool         custom = false;
    std::uint8_t value  = 0;

    friend constexpr bool operator==(const PaletteChoice&, const PaletteChoice&) = default;
};

// Where the settings stand on the walk: the clamped ramp while the custom palette is not in use; the
// slot the working palette is saved in while it is. Nothing while the custom palette is in use and
// saved in no slot - the Palette screen's `C` - or while it is in use with no palettes behind it.
[[nodiscard]] std::optional<PaletteChoice> paletteChoiceOf(const Settings&       settings,
                                                           const CustomPalettes* palettes) noexcept;

// One step of `delta` (negative is left, positive is right) from `from` over the ramps and the present
// slots of `palettes` (none when null). Nothing at an end stop.
//
// From a ramp, a step goes to the next or previous ramp; Right from the last ramp goes to the first
// present slot, and Left from the first ramp is an end stop. From a slot, a step goes to the next or
// previous present slot; Right from the last is an end stop and Left from the first goes to the last
// ramp. From off the walk (nothing), Left goes to the last ramp and Right to the first present slot.
[[nodiscard]] std::optional<PaletteChoice> nextPaletteChoice(std::optional<PaletteChoice> from,
                                                             const CustomPalettes*        palettes,
                                                             int delta) noexcept;

// The stop whose colors these are: the first ramp whose four shades equal them, else the first
// present slot that does, else nothing. Only the four colors are compared, so a ramp's own
// mayBottomOutAtBlack does not keep it from matching, and a ramp wins over a slot holding the same
// colors.
[[nodiscard]] std::optional<PaletteChoice> paletteChoiceOfColors(
    const render::ShadeRamp& shades, const CustomPalettes* palettes) noexcept;

// A stop's four colors, with mayBottomOutAtBlack off: a ramp's from the table, clamped as a stored
// ramp is, and a slot's from `palettes`. A slot number outside 1-99 reads the fresh custom palette.
[[nodiscard]] render::ShadeRamp colorsOf(PaletteChoice choice,
                                         const CustomPalettes& palettes) noexcept;

// Where the settings stand on the walk as a selector reads it (render/components/selector.h): `index` of
// `count` places, a ramp at its own index and each present slot after the ramps, in slot order. Colors on no
// stop - the `C` alone - take a place of their own between the last ramp and the first slot, because Left
// from there goes to the last ramp and Right to the first slot. So the selector's arrows stand exactly where
// nextPaletteChoice can step.
// The place is a WalkPlace (systems/walk_place.h), the layout every walk's selector shares.
using PaletteWalkPlace = WalkPlace;
//
// `kept` is the index the selector keeps (PaletteSettingsState::place): while it is one of the `count` places it is
// the place, so of two slots holding the same colors the selector stands on the one it stepped onto. With nothing
// kept, the place is read from the settings - the first slot holding the palette in use.
[[nodiscard]] PaletteWalkPlace paletteWalkPlace(const Settings& settings, const CustomPalettes* palettes,
                                                std::optional<int> kept = std::nullopt) noexcept;

// The stop at place `index` of the walk as paletteWalkPlace lays it out for `settings`: a ramp, a present slot,
// or nothing - for the off-walk place, or an index past the last place. The Palette screen steps its selector's
// index and lands on the stop this gives.
[[nodiscard]] std::optional<PaletteChoice> paletteChoiceAtPlace(const Settings& settings, const CustomPalettes* palettes,
                                                                int index) noexcept;

// Where position `at` stands on the walk, laid out as paletteWalkPlace lays out the settings' position: every
// stop its own place, a slot by its number, so two slots holding the same colors are two places; nothing - the
// `C` alone - the off-walk place between the last ramp and the first slot. For a selector that holds a position
// on the walk rather than the settings, as the rotation editor's entered number does.
[[nodiscard]] PaletteWalkPlace paletteWalkPlaceOf(std::optional<PaletteChoice> at,
                                                  const CustomPalettes*        palettes) noexcept;

// The stop at place `index` of the walk as paletteWalkPlaceOf lays it out, `offWalk` being whether the position
// it was laid out from is nothing: a ramp, a present slot, or nothing - for the off-walk place, or an index past
// the last place.
[[nodiscard]] std::optional<PaletteChoice> paletteChoiceAtPlaceOf(bool offWalk, const CustomPalettes* palettes,
                                                                  int index) noexcept;

// The place of `stop` on the walk once the settings hold it: every stop its own place, a slot by its number, so
// two slots holding the same colors are two places. What a selector keeps after landing on `stop`.
[[nodiscard]] int palettePlaceOf(const PaletteChoice& stop, const CustomPalettes* palettes) noexcept;

// How a stop reads on a screen: a ramp as its number counted from one (`1` to `80`), a slot as `C`
// and its number as two digits (`C01` to `C99`), and nothing as `C` alone - colors that are on no
// stop of the walk. The Palette screen's selector and the rotation editor's cells both read this.
[[nodiscard]] std::string paletteChoiceText(std::optional<PaletteChoice> choice);

}  // namespace kirpich::systems
