#pragma once

// The player's own options, and the two calls that keep them across launches: how the window is
// opened, which shade ramp the game is drawn in - or that the player's own custom palette is -
// whether a round's palette follows its level, whether the falling piece casts a shadow, whether a
// top-score name can take digits, the switches for what the cartridge never had, how a fullscreen
// picture fills the screen, and whether the picture takes the original handheld's look.
//
// None of them belongs to the machine's state image. They survive the reset chord and they outlive a
// launch, so they live outside GameContext and reach the screens through their wiring rather than
// through the game state.
//
// They persist in their own save document, beside the top scores and under the same identity. The
// document is one byte per value, in the order they are declared below. An absent document is an
// ordinary first run and leaves the defaults; a corrupt one is reported, leaves the defaults, and
// leaves the damaged file where it is.
//
// A value outside the range this build offers is clamped rather than refused. A file written by a
// build that offered more sizes should cost the player that one value, not every value beside it.

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

#include <retropp/save_store.h>

#include "state/platform.h"  // kWindowIsTheScreen

namespace kirpich {

// The window scales the settings screen offers, in screen pixels per Game Boy pixel. The default is
// the engine's own (EnhancementToggles::windowScale), so a player who never opens the screen gets
// the window the engine would have opened anyway.
inline constexpr std::uint8_t kMinWindowScale = 1;
inline constexpr std::uint8_t kMaxWindowScale = 8;
inline constexpr std::uint8_t kDefaultWindowScale = 4;

// How the palette follows the level during a round (src/systems/frame_palette.h). OFF draws every
// frame through paletteIndexOf; the three presets are ten palettes each (src/render/rotation_presets.h);
// CUSTOM is the player's own working rotation (src/state/custom_rotations.h), the one their rotation
// slots are saved from - which slot, if any, is never stored, as the custom palette's slot is not.
enum class PaletteRotation : std::uint8_t { OFF = 0, HOTTER = 1, COLDER = 2, RAINBOW = 3, CUSTOM = 4 };
inline constexpr std::size_t kPaletteRotationCount =
    static_cast<std::size_t>(PaletteRotation::CUSTOM) + 1;

// A stored mode byte as a mode: a value this build does not name reads as OFF. A file written by a
// build that offered more presets costs the player that one value, and off is the game as the
// cartridge drew it.
[[nodiscard]] constexpr PaletteRotation paletteRotationOf(std::uint8_t byte) noexcept {
    return byte < kPaletteRotationCount ? static_cast<PaletteRotation>(byte) : PaletteRotation::OFF;
}

// How a fullscreen picture fills the screen (src/render/display_fill.h). FIT is the largest scale
// that fits, whole or not; INTEGER the largest whole multiple. A window is sized to its picture, so
// this reaches only fullscreen and is locked in a window (scalingLocked, below).
enum class FullscreenScaling : std::uint8_t { FIT = 0, INTEGER = 1 };
inline constexpr std::size_t kFullscreenScalingCount =
    static_cast<std::size_t>(FullscreenScaling::INTEGER) + 1;

// A stored scaling byte as a scaling: a value this build does not name reads as FIT, the default. A
// file written by a build that offered more costs the player that one value.
[[nodiscard]] constexpr FullscreenScaling fullscreenScalingOf(std::uint8_t byte) noexcept {
    return byte < kFullscreenScalingCount ? static_cast<FullscreenScaling>(byte)
                                          : FullscreenScaling::FIT;
}

// The shape of a Game Boy pixel in a window and on a fullscreen picture at FIT: SQUARE is the
// handheld's own pixel, WIDE the pixel that makes the 160 x 144 picture 16:9. Fullscreen at INTEGER,
// and while the two-player picture is up, it is locked (aspectLocked, below) and every pixel is square
// whatever this says.
enum class FullscreenAspect : std::uint8_t { SQUARE = 0, WIDE = 1 };
inline constexpr std::size_t kFullscreenAspectCount =
    static_cast<std::size_t>(FullscreenAspect::WIDE) + 1;

// A stored aspect byte as an aspect: a value this build does not name reads as SQUARE, the default. A
// file written by a build that offered more costs the player that one value.
[[nodiscard]] constexpr FullscreenAspect fullscreenAspectOf(std::uint8_t byte) noexcept {
    return byte < kFullscreenAspectCount ? static_cast<FullscreenAspect>(byte)
                                         : FullscreenAspect::SQUARE;
}

// Whether the DMG look is drawn, and which of its parts: OFF draws none of them, ALL draws every part,
// and CUSTOM draws the parts the player has switched on (DmgMode::custom).
enum class DmgEnabled : std::uint8_t { OFF = 0, ALL = 1, CUSTOM = 2 };
inline constexpr std::size_t kDmgEnabledCount = static_cast<std::size_t>(DmgEnabled::CUSTOM) + 1;

// A stored DMG byte as a DmgEnabled: a value this build does not name reads as OFF, the default. A
// file written by a build that offered more costs the player that one value.
[[nodiscard]] constexpr DmgEnabled dmgEnabledOf(std::uint8_t byte) noexcept {
    return byte < kDmgEnabledCount ? static_cast<DmgEnabled>(byte) : DmgEnabled::OFF;
}

// The DMG look's five parts: the handheld's green, the trail behind whatever moves, the dot grid, each
// pixel's shadow, and the texture - the room's light on an unlit panel, with the backing's grain.
struct DmgParts {
    bool tint    = true;
    bool ghost   = true;
    bool grid    = true;
    bool shadow  = true;
    bool texture = true;

    friend constexpr bool operator==(const DmgParts&, const DmgParts&) = default;
};

// The DMG look's contrast wheel: 0 to 10, 5 the picture as the look draws it. Below 5 the picture
// washes out toward its lightest tone, above 5 it darkens toward its darkest, as the handheld's own
// wheel does (dmgModeEffect, src/render/dmg_mode.h).
inline constexpr std::uint8_t kDmgContrastMin     = 0;
inline constexpr std::uint8_t kDmgContrastMax     = 10;
inline constexpr std::uint8_t kDmgContrastNeutral = 5;

// Bring a contrast into the range this build offers: above the top comes down to it.
[[nodiscard]] constexpr std::uint8_t clampDmgContrast(std::uint8_t contrast) noexcept {
    return contrast > kDmgContrastMax ? kDmgContrastMax : contrast;
}

// The DMG look (src/render/dmg_mode.h): the original LCD's green, its ghosting, its dot grid, its
// pixels' shadow and its texture, as a post-process stage over the whole picture. `enabled` says
// whether it is drawn and which parts; `custom` is the player's own choice of parts, which CUSTOM draws
// and which OFF and ALL keep; `contrast` is the wheel, which applies at ALL and CUSTOM alike and is no
// part of the choice between them. OFF by default, so a player gets the picture the port has always
// drawn until they ask for the handheld's; every custom part on and the wheel at its middle by default.
// Switched on the DMG screen below the Display screen (src/render/screens/dmg_screen/).
struct DmgMode {
    DmgEnabled   enabled  = DmgEnabled::OFF;
    DmgParts     custom;
    std::uint8_t contrast = kDmgContrastNeutral;

    friend constexpr bool operator==(const DmgMode&, const DmgMode&) = default;
};

struct Settings {
    // Whether the player has asked for fullscreen. Where the window is the screen the picture is
    // fullscreen whatever this holds (fullscreenInForce, below), and this is left as it is.
    bool         fullscreen  = false;
    std::uint8_t windowScale = kDefaultWindowScale;

    // Which shade ramp the game is drawn in (src/render/palettes.h). 0 is the grayscale the hardware's
    // own shades map to, so a player who never touches it sees what they always saw.
    std::uint8_t shadeRamp = 0;

    // Whether the falling piece casts a shadow on the row it would land on (src/render/ghost_piece.h).
    // Off by default: it is help the original does not give, so a player gets the game they remember
    // until they ask for something else.
    bool ghostPiece = false;

    // Whether the game types the cartridge never had are offered. Off by default, so the config screen
    // shows the two choices it always showed until a player asks for more.
    bool newModes = false;

    // Whether the cartridge's audio quirk is fixed: its sound driver mutes everything while the
    // demo-number byte is set, nothing clears that byte when an attract demo ends, and the title
    // screen re-cues its song while it is still set - so after one demo the title stays silent for
    // the rest of the session, on hardware and here alike. Off by default: the quirk is the
    // cartridge's own behavior, and a player gets it until they ask for the fix (the fixes screen,
    // settings page two).
    bool fixAudio = false;

    // Whether the statistics the game keeps are offered to the player: the Stats item on the title
    // screen and everything it opens. Off by default, so a player who never asks gets the title
    // screen the cartridge had.
    //
    // It governs what is SHOWN and nothing else. The tables fill either way (systems/stats.h), so a
    // player who turns this on a year in finds their whole history rather than a record that starts
    // today.
    bool showStats = false;

    // Whether the game is drawn through the player's custom palette rather than through `shadeRamp`
    // (src/state/custom_palettes.h). Off by default. `shadeRamp` keeps its value underneath, so a
    // player stepping back off the custom palette lands on the ramp they left; paletteIndexOf below is
    // the one derivation that says which of the two the frame draws through.
    bool customPalette = false;

    // Whether a round is drawn through its level's palette, and through which ten: a preset's, or the
    // player's own working rotation for CUSTOM. Off by default. It reaches only the round's own states:
    // `shadeRamp` and `customPalette` keep their values, and they are what every screen outside a round
    // draws through (src/systems/frame_palette.h).
    PaletteRotation paletteRotation = PaletteRotation::OFF;

    // Whether the top-score name entry's letter wheel carries the digits 0 to 9, after its symbols and
    // ahead of the space (src/systems/high_scores.h). Off by default: the cartridge's wheel has no
    // digits, so a player gets the name entry they remember until they ask for more.
    bool nameDigits = false;

    // How a fullscreen picture fills the screen. Fit by default: a fullscreen picture fills as much of
    // the screen as the game's shape allows. Locked in a window, which is sized to its picture.
    FullscreenScaling scaling = FullscreenScaling::FIT;

    // The shape of a Game Boy pixel in a window and on a fullscreen picture at fit. Square by default,
    // the handheld's own pixel. Locked fullscreen at integer scaling, and in two-player play, where every
    // pixel is square.
    FullscreenAspect aspect = FullscreenAspect::SQUARE;

    // Whether the picture takes the original handheld's look, and which of its parts (DmgMode, above).
    // Off by default.
    DmgMode dmg;

    // Whether the player's one-player figures are kept from the other players: `hide my 1p stats` on the edit
    // profile menu (render/screens/profile/profile.h). While it is set the profile that crosses the link
    // carries them as zeros and says they are hidden (linkedProfile, state/player_profile.h), so another
    // player sees no Single Player page. It hides nothing on the player's own screens. Off by default.
    bool hideSinglePlayerStats = false;

    friend bool operator==(const Settings&, const Settings&) = default;
};

// Whether the picture is fullscreen: the player has asked for it, or the window is the screen
// (`windowIsScreen`, kWindowIsTheScreen in state/platform.h), where there is no other way to be. Every
// display law reads fullscreen through this, so on a device whose window is its screen the picture
// fills it at the player's scaling whatever the stored setting says. The stored setting is left as it
// is.
[[nodiscard]] constexpr bool fullscreenInForce(const Settings& settings,
                                               bool            windowIsScreen = kWindowIsTheScreen) noexcept {
    return settings.fullscreen || windowIsScreen;
}

// Whether the window size is locked: fullscreen, where there is no window to size. While it holds,
// the size keeps the value it holds, the Display screen draws its row dimmed and takes no change on
// it, and the window returns at that size when fullscreen is left.
[[nodiscard]] constexpr bool windowScaleLocked(const Settings& settings,
                                               bool            windowIsScreen = kWindowIsTheScreen) noexcept {
    return fullscreenInForce(settings, windowIsScreen);
}

// Whether the scaling is locked: a window is sized to its picture, so the scaling has nothing to
// choose there. While it holds, the scaling keeps the value it holds, the Display screen draws its
// row dimmed and takes no change on it, and the picture ignores it.
[[nodiscard]] constexpr bool scalingLocked(const Settings& settings,
                                           bool            windowIsScreen = kWindowIsTheScreen) noexcept {
    return !fullscreenInForce(settings, windowIsScreen);
}

// Whether the aspect is locked: fullscreen at integer scaling, where every pixel is square, and while
// the two-player picture is up (`twoPlayerPicture`), which is 16:9 with square pixels already - either
// way the aspect has nothing to choose. In a window the scaling is locked and never reaches the aspect,
// so the Game Boy's picture leaves it open there whatever the scaling holds. While it holds, the aspect
// keeps the value it holds, the Display screen draws its row dimmed and takes no change on it, and the
// picture draws square pixels whatever it says.
[[nodiscard]] constexpr bool aspectLocked(const Settings& settings, bool twoPlayerPicture = false,
                                          bool windowIsScreen = kWindowIsTheScreen) noexcept {
    return twoPlayerPicture ||
           (!scalingLocked(settings, windowIsScreen) && settings.scaling == FullscreenScaling::INTEGER);
}

// Whether CUSTOM is offered: once the player's custom parts differ from every part on, which is what
// ALL already draws. Turning a part off makes them differ; turning every part back on makes them ALL
// again, and CUSTOM is no longer offered.
[[nodiscard]] constexpr bool dmgCustomOffered(const Settings& settings) noexcept {
    return settings.dmg.custom != DmgParts{};
}

// What the DMG look's five parts read: every part on at ALL, the player's custom parts otherwise. The
// DMG screen's part rows show these.
[[nodiscard]] constexpr DmgParts dmgPartsSelected(const Settings& settings) noexcept {
    return settings.dmg.enabled == DmgEnabled::ALL ? DmgParts{} : settings.dmg.custom;
}

// The parts the frame draws: none while the look is OFF, the selected parts otherwise.
[[nodiscard]] constexpr DmgParts dmgPartsDrawn(const Settings& settings) noexcept {
    return settings.dmg.enabled == DmgEnabled::OFF
               ? DmgParts{.tint = false, .ghost = false, .grid = false, .shadow = false, .texture = false}
               : dmgPartsSelected(settings);
}

// Whether the DMG look's five parts and its contrast are locked: while it is OFF, they have nothing to
// say. While it holds, each keeps the value it holds, the DMG screen draws its row dimmed and takes no
// change on it, and the frame carries no stage (dmgModeEffect, src/render/dmg_mode.h).
[[nodiscard]] constexpr bool dmgPartsLocked(const Settings& settings) noexcept {
    return settings.dmg.enabled == DmgEnabled::OFF;
}

// Whether the palette is locked: while the DMG look draws its tint, the picture is the handheld's
// green whatever palette was chosen. While it holds, `shadeRamp` and `customPalette` keep the values
// they hold, the Palette screen reads `dmg`, draws its row dimmed and takes no change on it, and the
// frame draws through the green ramp (paletteIndexOf, below). The player's palette is back the moment
// the tint is not drawn.
[[nodiscard]] constexpr bool paletteLocked(const Settings& settings) noexcept {
    return dmgPartsDrawn(settings).tint;
}

// The palette index the frame draws through: render::kDmgGreenRampIndex while the palette is locked
// (paletteLocked), render::kCustomRamp while the custom palette is in use, the clamped built-in ramp
// otherwise. Every frame read goes through this rather than through `shadeRamp` directly.
[[nodiscard]] std::uint8_t paletteIndexOf(const Settings& settings) noexcept;

// The settings save document: schema version and the image size. The name is spelled as a literal at
// the call sites, as the top-score document's is.
//
// One byte per value, so every version appends to the one before it: version 2 adds the ghost-piece
// flag to version 1's three bytes, version 3 adds the new-modes flag to version 2's four, version 4
// adds the audio-fix flag to version 3's five, version 5 adds the show-stats flag to version 4's six,
// version 6 adds the custom-palette flag to version 5's seven, version 7 adds the palette-rotation
// mode to version 6's eight, version 8 adds the name-digits flag to version 7's nine, version 9 adds
// the fullscreen scaling and the fullscreen aspect to version 8's ten, version 10 adds the DMG look's
// selection, its three custom parts and its contrast to version 9's twelve, version 11 adds the DMG
// look's shadow and texture parts to version 10's seventeen, and version 12 adds the hide-1P-stats flag
// to version 11's nineteen. An older document is migrated on the
// way in, a step at a time, not read short: two formats answering to one version number is what a
// schema version exists to prevent.
//
// A shorter image is still read as far as it goes and the values it does not carry keep their
// defaults, which keeps a truncated file costing one setting rather than all of them. A longer image
// is refused, since nothing can be said about bytes this build does not understand.
inline constexpr std::uint32_t kSettingsSchemaVersion = 12;
inline constexpr std::size_t   kSettingsImageBytes    = 20;

// What each earlier version wrote. Named so each migration and its test say the same number.
inline constexpr std::size_t kSettingsImageBytesV1 = 3;  // the flag, the scale, the ramp
inline constexpr std::size_t kSettingsImageBytesV2 = 4;  // and the ghost-piece flag
inline constexpr std::size_t kSettingsImageBytesV3 = 5;  // and the new-modes flag
inline constexpr std::size_t kSettingsImageBytesV4 = 6;  // and the audio-fix flag
inline constexpr std::size_t kSettingsImageBytesV5 = 7;  // and the show-stats flag
inline constexpr std::size_t kSettingsImageBytesV6 = 8;  // and the custom-palette flag
inline constexpr std::size_t kSettingsImageBytesV7 = 9;  // and the palette-rotation mode
inline constexpr std::size_t kSettingsImageBytesV8 = 10; // and the name-digits flag
inline constexpr std::size_t kSettingsImageBytesV9 = 12; // and the fullscreen scaling and the fullscreen aspect
inline constexpr std::size_t kSettingsImageBytesV10 = 17; // and the DMG look's selection, its three custom parts and its contrast
inline constexpr std::size_t kSettingsImageBytesV11 = 19; // and the DMG look's shadow and texture parts

// Bring a scale into the range this build offers. Values below the floor come up to it and values
// above the ceiling come down to it; the range itself is what a build changes when it offers more.
[[nodiscard]] std::uint8_t clampWindowScale(int scale);

// Encode the settings into the image: the fullscreen flag as 0 or 1, then the scale, then the ramp,
// then the ghost-piece flag, then the new-modes flag, then the audio-fix flag, then the show-stats
// flag, then the custom-palette flag, then the palette-rotation mode as its PaletteRotation value,
// then the name-digits flag, then the fullscreen scaling as its FullscreenScaling value, then the
// fullscreen aspect as its FullscreenAspect value, then the DMG look's selection as its DmgEnabled
// value, then its custom tint, ghost and grid flags, then its contrast, then its custom shadow and
// texture flags, then the hide-1P-stats flag.
[[nodiscard]] std::array<std::uint8_t, kSettingsImageBytes> encodeSettings(const Settings& settings);

// Decode an image into `settings`. Returns false and leaves `settings` untouched when the image is
// empty or longer than this build writes; true otherwise, with any byte the image does not carry
// left at its default. Any non-zero flag byte means on, both the scale and the ramp are clamped on
// the way in, the rotation mode goes through paletteRotationOf, the scaling through
// fullscreenScalingOf, the aspect through fullscreenAspectOf, the DMG selection through dmgEnabledOf,
// and the DMG contrast is clamped.
[[nodiscard]] bool decodeSettings(std::span<const std::uint8_t> image, Settings& settings);

// Bring a version 1 image up to version 2 by appending the ghost-piece flag, off; a version 2 image
// up to version 3 by appending the new-modes flag, off; a version 3 image up to version 4 by
// appending the audio-fix flag, off; a version 4 image up to version 5 by appending the show-stats
// flag, off; a version 5 image up to version 6 by appending the custom-palette flag, off; a version 6
// image up to version 7 by appending the palette-rotation mode, OFF; a version 7 image up to version
// 8 by appending the name-digits flag, off; a version 8 image up to version 9 by appending the
// fullscreen scaling, FIT, and the fullscreen aspect, SQUARE; a version 9 image up to version 10 by
// appending the DMG look's selection, OFF, its three custom parts, on, and its contrast, 5; and a
// version 10 image up to version 11 by appending the DMG look's shadow and texture parts, on; and a
// version 11 image up to version 12 by appending the hide-1P-stats flag, off. A document
// written before a setting existed cannot say anything about it: each flag and the rotation mode come
// up off, which is what they would have been, and the scaling, the aspect and the DMG look come up as
// the defaults this build offers a player who has not chosen.
//
// The store runs them in sequence, so a version 1 document reaches version 12 through all eleven.
//
// Exposed so each migration can be tested for what it does rather than only through a store.
[[nodiscard]] std::vector<std::byte> migrateSettingsV1ToV2(std::vector<std::byte> payload);
[[nodiscard]] std::vector<std::byte> migrateSettingsV2ToV3(std::vector<std::byte> payload);
[[nodiscard]] std::vector<std::byte> migrateSettingsV3ToV4(std::vector<std::byte> payload);
[[nodiscard]] std::vector<std::byte> migrateSettingsV4ToV5(std::vector<std::byte> payload);
[[nodiscard]] std::vector<std::byte> migrateSettingsV5ToV6(std::vector<std::byte> payload);
[[nodiscard]] std::vector<std::byte> migrateSettingsV6ToV7(std::vector<std::byte> payload);
[[nodiscard]] std::vector<std::byte> migrateSettingsV7ToV8(std::vector<std::byte> payload);
[[nodiscard]] std::vector<std::byte> migrateSettingsV8ToV9(std::vector<std::byte> payload);
[[nodiscard]] std::vector<std::byte> migrateSettingsV9ToV10(std::vector<std::byte> payload);
[[nodiscard]] std::vector<std::byte> migrateSettingsV10ToV11(std::vector<std::byte> payload);
[[nodiscard]] std::vector<std::byte> migrateSettingsV11ToV12(std::vector<std::byte> payload);

// Persist the settings as document "settings" at the current schema version. Returns whatever the
// atomic write reports.
bool saveSettings(const Settings& settings, retropp::SaveStore& store);

// Load the settings from the store, migrating an older document forward on the way in. Absent
// document (ordinary first run) -> leave the defaults, return false. Present and valid -> decode,
// return true. Corrupt or wrong length -> log an error, leave the defaults, leave the damaged file
// in place, return false.
//
// Declares this document's schema version and migration chain on the store before reading, because
// both are the store's own rather than per-document: every loader sharing a store must name its own
// version immediately before its own read (src/state/high_score_persistence.h does the same).
bool loadSettings(retropp::SaveStore& store, Settings& settings);

}  // namespace kirpich
