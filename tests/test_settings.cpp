// The player's display settings and the document they persist in — behavioral tests over
// src/state/settings.h.
//
// Device-free except the store cases, which run through a hermetic SaveStore rooted at a temporary
// directory. There is no cartridge counterpart to any of this: the settings are the port's own, so
// every asserted value comes from the surface's own stated contract rather than from tetris.asm.

#include <gtest/gtest.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <span>
#include <utility>
#include <vector>

#include <retropp/engine_config.h>
#include <retropp/save_store.h>

#include "render/palettes.h"
#include "state/high_score_persistence.h"
#include "state/settings.h"

namespace {

using kirpich::Settings;

// (1) The clamp brings a scale into the range this build offers, from either side, and leaves a
// value already inside it alone. Every value in the range is swept, not just its ends.
TEST(SettingsValue, ClampBringsAScaleIntoRange) {
    for (int scale = kirpich::kMinWindowScale; scale <= kirpich::kMaxWindowScale; ++scale) {
        EXPECT_EQ(kirpich::clampWindowScale(scale), scale) << "in-range scale " << scale;
    }

    EXPECT_EQ(kirpich::clampWindowScale(0), kirpich::kMinWindowScale);
    EXPECT_EQ(kirpich::clampWindowScale(-3), kirpich::kMinWindowScale);
    EXPECT_EQ(kirpich::clampWindowScale(kirpich::kMaxWindowScale + 1), kirpich::kMaxWindowScale);
    EXPECT_EQ(kirpich::clampWindowScale(255), kirpich::kMaxWindowScale);
}

// (2) The image is the bytes the contract names, in that order: the fullscreen flag as 0 or 1, then
// the scale as itself, then the shade ramp as itself, then the ghost-piece flag, then the new-modes
// flag, then the audio-fix flag, then the show-stats flag, then the custom-palette flag, then the
// palette-rotation mode as its own value, then the name-digits flag, then the fullscreen scaling and
// the fullscreen aspect as their own values, then the DMG look's selection as its own value, its
// custom tint, ghost and grid flags, its contrast as itself, and its custom shadow and texture flags, and
// then the hide-1P-stats flag.
TEST(SettingsValue, ImageIsTheFlagThenTheScaleThenTheRampThenTheFiveSwitches) {
    EXPECT_EQ(kirpich::kSettingsImageBytes, 20u);
    EXPECT_EQ(kirpich::kSettingsImageBytesV1, 3u);
    EXPECT_EQ(kirpich::kSettingsImageBytesV2, 4u);
    EXPECT_EQ(kirpich::kSettingsImageBytesV3, 5u);
    EXPECT_EQ(kirpich::kSettingsImageBytesV4, 6u);
    EXPECT_EQ(kirpich::kSettingsImageBytesV5, 7u);
    EXPECT_EQ(kirpich::kSettingsImageBytesV6, 8u);
    EXPECT_EQ(kirpich::kSettingsImageBytesV7, 9u);
    EXPECT_EQ(kirpich::kSettingsImageBytesV8, 10u);
    EXPECT_EQ(kirpich::kSettingsImageBytesV9, 12u);
    EXPECT_EQ(kirpich::kSettingsImageBytesV10, 17u);
    EXPECT_EQ(kirpich::kSettingsImageBytesV11, 19u);
    EXPECT_EQ(kirpich::kSettingsSchemaVersion, 12u)
        << "the twentieth byte is a new format, so it is a new version rather than a longer version 11";

    // Each version's length is one more than the one before it up to version 8, which is what makes
    // each of those migrations a single appended byte. Version 9 adds two, version 10 five, version
    // 11 two, and version 12 one.
    EXPECT_EQ(kirpich::kSettingsImageBytesV2, kirpich::kSettingsImageBytesV1 + 1);
    EXPECT_EQ(kirpich::kSettingsImageBytesV3, kirpich::kSettingsImageBytesV2 + 1);
    EXPECT_EQ(kirpich::kSettingsImageBytesV4, kirpich::kSettingsImageBytesV3 + 1);
    EXPECT_EQ(kirpich::kSettingsImageBytesV5, kirpich::kSettingsImageBytesV4 + 1);
    EXPECT_EQ(kirpich::kSettingsImageBytesV6, kirpich::kSettingsImageBytesV5 + 1);
    EXPECT_EQ(kirpich::kSettingsImageBytesV7, kirpich::kSettingsImageBytesV6 + 1);
    EXPECT_EQ(kirpich::kSettingsImageBytesV8, kirpich::kSettingsImageBytesV7 + 1);
    EXPECT_EQ(kirpich::kSettingsImageBytesV9, kirpich::kSettingsImageBytesV8 + 2);
    EXPECT_EQ(kirpich::kSettingsImageBytesV10, kirpich::kSettingsImageBytesV9 + 5);
    EXPECT_EQ(kirpich::kSettingsImageBytesV11, kirpich::kSettingsImageBytesV10 + 2);
    EXPECT_EQ(kirpich::kSettingsImageBytes, kirpich::kSettingsImageBytesV11 + 1);

    const auto off = kirpich::encodeSettings(Settings{.fullscreen = false,
                                                      .windowScale = 3,
                                                      .shadeRamp = 0,
                                                      .ghostPiece = false,
                                                      .newModes = false,
                                                      .fixAudio = false,
                                                      .showStats = false,
                                                      .customPalette = false,
                                                      .paletteRotation = kirpich::PaletteRotation::OFF,
                                                      .nameDigits = false,
                                                      .scaling = kirpich::FullscreenScaling::FIT,
                                                      .aspect = kirpich::FullscreenAspect::SQUARE,
                                                      .dmg = {.enabled = kirpich::DmgEnabled::OFF,
                                                              .custom = {.tint = true,
                                                                         .ghost = true,
                                                                         .grid = true,
                                                                         .shadow = true,
                                                                         .texture = true},
                                                              .contrast = 5}});
    EXPECT_EQ(off[0], 0u);
    EXPECT_EQ(off[1], 3u);
    EXPECT_EQ(off[2], 0u);
    EXPECT_EQ(off[3], 0u);
    EXPECT_EQ(off[4], 0u);
    EXPECT_EQ(off[5], 0u);
    EXPECT_EQ(off[6], 0u);
    EXPECT_EQ(off[7], 0u);
    EXPECT_EQ(off[8], 0u);
    EXPECT_EQ(off[9], 0u);
    EXPECT_EQ(off[10], 0u);
    EXPECT_EQ(off[11], 0u);
    EXPECT_EQ(off[12], 0u);
    EXPECT_EQ(off[13], 1u);
    EXPECT_EQ(off[14], 1u);
    EXPECT_EQ(off[15], 1u);
    EXPECT_EQ(off[16], 5u) << "the contrast as itself";
    EXPECT_EQ(off[17], 1u) << "the shadow after the contrast";
    EXPECT_EQ(off[18], 1u) << "the texture after the shadow";
    EXPECT_EQ(off[19], 0u) << "the one-player figures shown";

    const auto on = kirpich::encodeSettings(Settings{.fullscreen = true,
                                                     .windowScale = 6,
                                                     .shadeRamp = 2,
                                                     .ghostPiece = true,
                                                     .newModes = true,
                                                     .fixAudio = true,
                                                     .showStats = true,
                                                     .customPalette = true,
                                                     .paletteRotation = kirpich::PaletteRotation::CUSTOM,
                                                     .nameDigits = true,
                                                     .scaling = kirpich::FullscreenScaling::INTEGER,
                                                     .aspect = kirpich::FullscreenAspect::WIDE,
                                                     .dmg = {.enabled = kirpich::DmgEnabled::CUSTOM,
                                                             .custom = {.tint = false,
                                                                        .ghost = false,
                                                                        .grid = false,
                                                                        .shadow = false,
                                                                        .texture = false},
                                                             .contrast = 9},
                                                     .hideSinglePlayerStats = true});
    EXPECT_EQ(on[0], 1u);
    EXPECT_EQ(on[1], 6u);
    EXPECT_EQ(on[2], 2u);
    EXPECT_EQ(on[3], 1u);
    EXPECT_EQ(on[4], 1u);
    EXPECT_EQ(on[5], 1u);
    EXPECT_EQ(on[6], 1u);
    EXPECT_EQ(on[7], 1u);
    EXPECT_EQ(on[8], 4u);
    EXPECT_EQ(on[9], 1u);
    EXPECT_EQ(on[10], 1u);
    EXPECT_EQ(on[11], 1u);
    EXPECT_EQ(on[12], 2u) << "the DMG selection as its DmgEnabled value";
    EXPECT_EQ(on[13], 0u);
    EXPECT_EQ(on[14], 0u);
    EXPECT_EQ(on[15], 0u);
    EXPECT_EQ(on[16], 9u);
    EXPECT_EQ(on[17], 0u);
    EXPECT_EQ(on[18], 0u);
    EXPECT_EQ(on[19], 1u) << "the one-player figures hidden";
}

// (3) Encode and decode are inverse over every value the screen can produce.
TEST(SettingsValue, CodecRoundTripsEveryReachableValue) {
    for (const bool fullscreen : {false, true}) {
        for (std::uint8_t scale = kirpich::kMinWindowScale; scale <= kirpich::kMaxWindowScale;
             ++scale) {
            for (std::uint8_t ramp = 0; ramp < kirpich::render::kShadeRampCount; ++ramp) {
                for (const bool ghost : {false, true}) {
                    for (const bool fix : {false, true}) {
                        for (const bool custom : {false, true}) {
                            for (std::size_t mode = 0; mode < kirpich::kPaletteRotationCount;
                                 ++mode) {
                                for (const bool digits : {false, true}) {
                                  for (std::size_t fill = 0; fill < kirpich::kFullscreenScalingCount;
                                       ++fill) {
                                    for (std::size_t shape = 0;
                                         shape < kirpich::kFullscreenAspectCount; ++shape) {
                                    // The DMG look, every combination: each of the three
                                    // selections with each set of custom parts - the tint, the
                                    // ghost, the grid, the shadow and the texture - and the
                                    // contrast running through 0-10.
                                    for (unsigned look = 0; look < 96; ++look) {
                                    const unsigned bits = look / 3;
                                    const Settings source{
                                        .fullscreen      = fullscreen,
                                        .windowScale     = scale,
                                        .shadeRamp       = ramp,
                                        .ghostPiece      = ghost,
                                        .fixAudio        = fix,
                                        .customPalette   = custom,
                                        .paletteRotation = static_cast<kirpich::PaletteRotation>(mode),
                                        .nameDigits      = digits,
                                        .scaling = static_cast<kirpich::FullscreenScaling>(fill),
                                        .aspect  = static_cast<kirpich::FullscreenAspect>(shape),
                                        .dmg     = {.enabled = static_cast<kirpich::DmgEnabled>(look % 3),
                                                    .custom  = {.tint  = (bits & 1u) != 0,
                                                                .ghost = (bits & 2u) != 0,
                                                                .grid   = (bits & 4u) != 0,
                                                                .shadow = (bits & 8u) != 0,
                                                                .texture = (bits & 16u) != 0},
                                                    .contrast = static_cast<std::uint8_t>(look % 11)},
                                        // Both values with each DMG selection: 2 and 3 share no factor.
                                        .hideSinglePlayerStats = (look % 2) != 0};
                                    const auto image = kirpich::encodeSettings(source);

                                    Settings decoded{};
                                    ASSERT_TRUE(kirpich::decodeSettings(image, decoded));
                                    EXPECT_TRUE(decoded == source)
                                        << "fullscreen " << fullscreen << " scale " << +scale
                                        << " ramp " << +ramp << " ghost " << ghost << " fix " << fix
                                        << " custom " << custom << " rotation " << mode
                                        << " digits " << digits << " scaling " << fill
                                        << " aspect " << shape << " dmg " << look;
                                    }
                                    }
                                  }
                                }
                            }
                        }
                    }
                }
            }
        }
    }
}

// (4) A scale the build does not offer is clamped on the way in rather than refused, and the flag
// beside it survives — the whole point of clamping instead of rejecting. Any non-zero first byte
// means fullscreen, not just 1.
TEST(SettingsValue, DecodeClampsTheScaleAndKeepsTheFlag) {
    const std::array<std::uint8_t, 3> tooLarge{1, 200, 200};
    Settings                          decoded{};
    ASSERT_TRUE(kirpich::decodeSettings(tooLarge, decoded));
    EXPECT_TRUE(decoded.fullscreen);
    EXPECT_EQ(decoded.windowScale, kirpich::kMaxWindowScale);
    EXPECT_EQ(decoded.shadeRamp, kirpich::render::kShadeRampCount - 1)
        << "a ramp the build does not offer clamps rather than naming nothing";

    const std::array<std::uint8_t, 3> tooSmall{0, 0, 0};
    ASSERT_TRUE(kirpich::decodeSettings(tooSmall, decoded));
    EXPECT_FALSE(decoded.fullscreen);
    EXPECT_EQ(decoded.windowScale, kirpich::kMinWindowScale);

    const std::array<std::uint8_t, 3> oddFlag{0x5A, 2, 0};
    ASSERT_TRUE(kirpich::decodeSettings(oddFlag, decoded));
    EXPECT_TRUE(decoded.fullscreen);
}

// (5) An empty image, or one longer than this build writes, is refused outright and leaves the
// settings exactly as they were. Nothing can be said about bytes this build does not understand.
TEST(SettingsValue, EmptyOrOverlongImageIsRefusedAndWritesNothing) {
    const Settings before{.fullscreen = true, .windowScale = 5, .shadeRamp = 1};

    const std::array<std::uint8_t, kirpich::kSettingsImageBytes + 1> bytes{1, 2, 3, 1, 1,
                                                                            1, 9, 1, 1, 1};
    for (const std::size_t length : {std::size_t{0}, kirpich::kSettingsImageBytes + 1}) {
        Settings target = before;
        EXPECT_FALSE(kirpich::decodeSettings(std::span<const std::uint8_t>{bytes.data(), length},
                                             target));
        EXPECT_TRUE(target == before) << "length " << length;
    }
}

// (5b) A shorter image is read as far as it goes, and every value it does not carry keeps the
// default it already held. That is what lets a document written before a setting existed cost the
// player only that setting rather than all of them.
TEST(SettingsValue, ShorterImageLeavesTheValuesItDoesNotCarry) {
    const std::array<std::uint8_t, 3> full{1, 6, 2};

    // Just the flag: the scale and the ramp stay where they were.
    Settings target{.fullscreen = false, .windowScale = 3, .shadeRamp = 1};
    ASSERT_TRUE(kirpich::decodeSettings(std::span<const std::uint8_t>{full.data(), 1}, target));
    EXPECT_TRUE(target.fullscreen);
    EXPECT_EQ(target.windowScale, 3);
    EXPECT_EQ(target.shadeRamp, 1);

    // The flag and the scale: only the ramp stays.
    target = Settings{.fullscreen = false, .windowScale = 3, .shadeRamp = 1};
    ASSERT_TRUE(kirpich::decodeSettings(std::span<const std::uint8_t>{full.data(), 2}, target));
    EXPECT_TRUE(target.fullscreen);
    EXPECT_EQ(target.windowScale, 6);
    EXPECT_EQ(target.shadeRamp, 1);
}

// (6) The store round trip: absent is an ordinary first run, a written document comes back equal,
// and a damaged one leaves the defaults and stays on disk.
TEST(SettingsValue, StoreRoundTrip) {
    const std::filesystem::path root =
        std::filesystem::temp_directory_path() / "kirpich_settings_store_roundtrip";
    std::filesystem::remove_all(root);

    // Absent document: the defaults stand and the load says so.
    {
        auto     store = retropp::SaveStore::atPath(root);
        Settings loaded{};
        EXPECT_FALSE(kirpich::loadSettings(store, loaded));
        EXPECT_TRUE(loaded == Settings{});
    }

    // Written, then read back.
    {
        auto           store = retropp::SaveStore::atPath(root);
        const Settings saved{.fullscreen  = true,
                             .windowScale = 2,
                             .shadeRamp   = 2,
                             .dmg = {.enabled = kirpich::DmgEnabled::CUSTOM,
                                     .custom  = {.tint = false, .ghost = true, .grid = false,
                                                 .shadow = true, .texture = false}}};
        ASSERT_TRUE(kirpich::saveSettings(saved, store));

        Settings loaded{};
        ASSERT_TRUE(kirpich::loadSettings(store, loaded));
        EXPECT_TRUE(loaded == saved);
    }

    // Damaged document: the load reports it, leaves the defaults, and leaves the file where it is.
    {
        auto store     = retropp::SaveStore::atPath(root);
        bool corrupted = false;
        for (const auto& entry : std::filesystem::directory_iterator(store.basePath())) {
            if (!entry.is_regular_file()) continue;
            std::ofstream(entry.path(), std::ios::binary | std::ios::trunc).put('\x01');
            corrupted = true;
        }
        ASSERT_TRUE(corrupted) << "no settings document on disk to corrupt";

        Settings loaded{};
        EXPECT_FALSE(kirpich::loadSettings(store, loaded));
        EXPECT_TRUE(loaded == Settings{});

        bool stillPresent = false;
        for (const auto& entry : std::filesystem::directory_iterator(store.basePath())) {
            if (entry.is_regular_file()) stillPresent = true;
        }
        EXPECT_TRUE(stillPresent);
    }

    std::filesystem::remove_all(root);
}

// (7) The migration step, on its own: version 2 says one more thing than version 1 did, so the step
// appends exactly one byte and leaves every byte version 1 wrote where it was. Off is what the
// appended byte says, because a document written before the setting existed cannot say otherwise.
TEST(SettingsValue, MigrationsEachAppendOneFlagOff) {
    const std::vector<std::byte> v1{std::byte{1}, std::byte{6}, std::byte{2}};
    const std::vector<std::byte> v2 = kirpich::migrateSettingsV1ToV2(v1);

    ASSERT_EQ(v2.size(), kirpich::kSettingsImageBytesV2);
    EXPECT_EQ(v1.size(), kirpich::kSettingsImageBytesV1);
    EXPECT_EQ(v2[0], v1[0]);
    EXPECT_EQ(v2[1], v1[1]);
    EXPECT_EQ(v2[2], v1[2]);
    EXPECT_EQ(v2[3], std::byte{0});

    // The next steps have the same shape, and the eleven compose: a version 1 document reaches
    // version 12 through all of them, with everything it did carry surviving and everything it
    // predates coming up as its default - off, fit and square for the fullscreen pair, the DMG
    // mode off with its parts on, and the one-player figures shown.
    const std::vector<std::byte> v3 = kirpich::migrateSettingsV2ToV3(v2);

    ASSERT_EQ(v3.size(), kirpich::kSettingsImageBytesV3);
    EXPECT_EQ(v3[0], v1[0]);
    EXPECT_EQ(v3[1], v1[1]);
    EXPECT_EQ(v3[2], v1[2]);
    EXPECT_EQ(v3[3], std::byte{0});
    EXPECT_EQ(v3[4], std::byte{0});

    const std::vector<std::byte> v4 = kirpich::migrateSettingsV3ToV4(v3);

    ASSERT_EQ(v4.size(), kirpich::kSettingsImageBytesV4);
    EXPECT_EQ(v4[0], v1[0]);
    EXPECT_EQ(v4[1], v1[1]);
    EXPECT_EQ(v4[2], v1[2]);
    EXPECT_EQ(v4[3], std::byte{0});
    EXPECT_EQ(v4[4], std::byte{0});
    EXPECT_EQ(v4[5], std::byte{0});

    const std::vector<std::byte> v5 = kirpich::migrateSettingsV4ToV5(v4);

    ASSERT_EQ(v5.size(), kirpich::kSettingsImageBytesV5);
    EXPECT_EQ(v5[0], v1[0]);
    EXPECT_EQ(v5[1], v1[1]);
    EXPECT_EQ(v5[2], v1[2]);
    EXPECT_EQ(v5[3], std::byte{0});
    EXPECT_EQ(v5[4], std::byte{0});
    EXPECT_EQ(v5[5], std::byte{0});
    EXPECT_EQ(v5[6], std::byte{0});

    const std::vector<std::byte> v6 = kirpich::migrateSettingsV5ToV6(v5);

    ASSERT_EQ(v6.size(), kirpich::kSettingsImageBytesV6);
    EXPECT_EQ(v6[0], v1[0]);
    EXPECT_EQ(v6[1], v1[1]);
    EXPECT_EQ(v6[2], v1[2]);
    EXPECT_EQ(v6[3], std::byte{0});
    EXPECT_EQ(v6[4], std::byte{0});
    EXPECT_EQ(v6[5], std::byte{0});
    EXPECT_EQ(v6[6], std::byte{0});
    EXPECT_EQ(v6[7], std::byte{0});

    const std::vector<std::byte> v7 = kirpich::migrateSettingsV6ToV7(v6);

    ASSERT_EQ(v7.size(), kirpich::kSettingsImageBytesV7);
    EXPECT_EQ(v7[0], v1[0]);
    EXPECT_EQ(v7[1], v1[1]);
    EXPECT_EQ(v7[2], v1[2]);
    for (std::size_t i = 3; i < kirpich::kSettingsImageBytesV7; ++i) {
        EXPECT_EQ(v7[i], std::byte{0}) << "byte " << i;
    }

    const std::vector<std::byte> v8 = kirpich::migrateSettingsV7ToV8(v7);

    ASSERT_EQ(v8.size(), kirpich::kSettingsImageBytesV8);
    EXPECT_EQ(v8[0], v1[0]);
    EXPECT_EQ(v8[1], v1[1]);
    EXPECT_EQ(v8[2], v1[2]);
    for (std::size_t i = 3; i < kirpich::kSettingsImageBytesV8; ++i) {
        EXPECT_EQ(v8[i], std::byte{0}) << "byte " << i;
    }

    const std::vector<std::byte> v9 = kirpich::migrateSettingsV8ToV9(v8);

    ASSERT_EQ(v9.size(), kirpich::kSettingsImageBytesV9);
    EXPECT_EQ(v9[0], v1[0]);
    EXPECT_EQ(v9[1], v1[1]);
    EXPECT_EQ(v9[2], v1[2]);
    for (std::size_t i = 3; i < kirpich::kSettingsImageBytesV8; ++i) {
        EXPECT_EQ(v9[i], std::byte{0}) << "byte " << i;
    }
    EXPECT_EQ(v9[10], std::byte{static_cast<std::uint8_t>(kirpich::FullscreenScaling::FIT)});
    EXPECT_EQ(v9[11], std::byte{static_cast<std::uint8_t>(kirpich::FullscreenAspect::SQUARE)});

    const std::vector<std::byte> v10 = kirpich::migrateSettingsV9ToV10(v9);

    ASSERT_EQ(v10.size(), kirpich::kSettingsImageBytesV10);
    for (std::size_t i = 0; i < kirpich::kSettingsImageBytesV9; ++i) {
        EXPECT_EQ(v10[i], v9[i]) << "byte " << i;
    }
    EXPECT_EQ(v10[12], std::byte{0}) << "the DMG look OFF";
    EXPECT_EQ(v10[13], std::byte{1}) << "its tint on";
    EXPECT_EQ(v10[14], std::byte{1}) << "its ghost on";
    EXPECT_EQ(v10[15], std::byte{1}) << "its grid on";
    EXPECT_EQ(v10[16], std::byte{5}) << "its contrast at its middle";

    const std::vector<std::byte> v11 = kirpich::migrateSettingsV10ToV11(v10);

    ASSERT_EQ(v11.size(), kirpich::kSettingsImageBytesV11);
    for (std::size_t i = 0; i < kirpich::kSettingsImageBytesV10; ++i) {
        EXPECT_EQ(v11[i], v10[i]) << "byte " << i;
    }
    EXPECT_EQ(v11[17], std::byte{1}) << "its shadow on";
    EXPECT_EQ(v11[18], std::byte{1}) << "its texture on";

    const std::vector<std::byte> v12 = kirpich::migrateSettingsV11ToV12(v11);

    ASSERT_EQ(v12.size(), kirpich::kSettingsImageBytes);
    for (std::size_t i = 0; i < kirpich::kSettingsImageBytesV11; ++i) {
        EXPECT_EQ(v12[i], v11[i]) << "byte " << i;
    }
    EXPECT_EQ(v12[19], std::byte{0}) << "the one-player figures shown";
}

// (7b) The newest step on its own, against a version 5 image that carries every switch ON. It has to
// append the custom-palette byte off and touch nothing else: a step that resized the payload, or
// wrote its byte over one of the seven already there, would cost the player a setting they had
// chosen - and the ramp byte in particular, which is what the player is drawn through while the
// new flag is off.
TEST(SettingsValue, TheCustomPaletteMigrationAppendsOffAndLeavesTheRestAlone) {
    const std::vector<std::byte> v5{std::byte{1}, std::byte{6}, std::byte{2}, std::byte{1},
                                    std::byte{1}, std::byte{1}, std::byte{1}};
    ASSERT_EQ(v5.size(), kirpich::kSettingsImageBytesV5);

    const std::vector<std::byte> v6 = kirpich::migrateSettingsV5ToV6(v5);

    ASSERT_EQ(v6.size(), kirpich::kSettingsImageBytesV6);
    for (std::size_t i = 0; i < v5.size(); ++i) {
        EXPECT_EQ(v6[i], v5[i]) << "byte " << i << " belonged to version 5 and must survive";
    }
    EXPECT_EQ(v6[kirpich::kSettingsImageBytesV5], std::byte{0})
        << "a document written before a custom palette could be in use was drawn through a ramp";

    // And what that image decodes to: seven values as the player left them, the new one off, and
    // the frame still drawn through the ramp the player chose.
    Settings decoded{};
    const std::span<const std::uint8_t> image(
        reinterpret_cast<const std::uint8_t*>(v6.data()), v6.size());
    ASSERT_TRUE(kirpich::decodeSettings(image, decoded));
    EXPECT_TRUE(decoded.fullscreen);
    EXPECT_EQ(decoded.windowScale, 6);
    EXPECT_EQ(decoded.shadeRamp, 2);
    EXPECT_TRUE(decoded.ghostPiece);
    EXPECT_TRUE(decoded.newModes);
    EXPECT_TRUE(decoded.fixAudio);
    EXPECT_TRUE(decoded.showStats);
    EXPECT_FALSE(decoded.customPalette);
    EXPECT_EQ(kirpich::paletteIndexOf(decoded), 2);
}

// (7c) A settings document written by the shipped 0.9.5 build - version 4, six bytes - loads through
// the shipped loader, with its six values intact and the statistics off.
//
// It is asked what the payload arrived AS, not only what it decoded to. The short-image fallback
// reaches the same decoded values from a six-byte version 5 document, so the decoded values alone
// cannot tell a migration from no migration at all.
TEST(SettingsValue, AVersionFourDocumentFromZeroNinePointFiveMigratesForward) {
    const std::filesystem::path root =
        std::filesystem::temp_directory_path() / "kirpich_settings_v4_migration";
    std::filesystem::remove_all(root);

    {
        auto store = retropp::SaveStore::atPath(root);
        // Windowed, scale 4, ramp 17, ghost on, new modes on, the audio fix on - and no seventh byte,
        // because there was no seventh setting.
        const std::array<std::uint8_t, kirpich::kSettingsImageBytesV4> v4{0, 4, 17, 1, 1, 1};
        ASSERT_TRUE(store.write("settings", 4, std::as_bytes(std::span<const std::uint8_t>(v4))));
    }

    {
        auto     store = retropp::SaveStore::atPath(root);
        Settings loaded{};
        ASSERT_TRUE(kirpich::loadSettings(store, loaded))
            << "a document from the last release must still load";
        EXPECT_FALSE(loaded.fullscreen);
        EXPECT_EQ(loaded.windowScale, 4);
        EXPECT_EQ(loaded.shadeRamp, 17);
        EXPECT_TRUE(loaded.ghostPiece);
        EXPECT_TRUE(loaded.newModes);
        EXPECT_TRUE(loaded.fixAudio);
        EXPECT_FALSE(loaded.showStats) << "a setting the document predates takes its default";
        EXPECT_FALSE(loaded.customPalette) << "a setting the document predates takes its default";

        const auto migrated = store.read("settings");
        ASSERT_TRUE(migrated.has_value());
        EXPECT_EQ(migrated->schemaVersion, kirpich::kSettingsSchemaVersion);
        EXPECT_EQ(migrated->payload.size(), kirpich::kSettingsImageBytes)
            << "a version 4 document must reach the decoder at the current length";
        EXPECT_EQ(loaded.scaling, kirpich::FullscreenScaling::FIT);
        EXPECT_EQ(loaded.aspect, kirpich::FullscreenAspect::SQUARE);
        EXPECT_TRUE(loaded.dmg == kirpich::DmgMode{}) << "the DMG look OFF, its custom parts on";
    }

    std::filesystem::remove_all(root);
}

// (7d) A settings document written by the shipped 0.10 and 0.10.1 builds - version 5, seven bytes -
// loads through the shipped loader with its seven values intact, no custom palette in use, and the
// payload arriving at version 6's length: migrated, not read short.
TEST(SettingsValue, AVersionFiveDocumentFromZeroTenMigratesForward) {
    const std::filesystem::path root =
        std::filesystem::temp_directory_path() / "kirpich_settings_v5_migration";
    std::filesystem::remove_all(root);

    {
        auto store = retropp::SaveStore::atPath(root);
        // Fullscreen, scale 3, ramp 66, ghost on, new modes off, the audio fix on, the statistics on -
        // and no eighth byte, because there was no eighth setting.
        const std::array<std::uint8_t, kirpich::kSettingsImageBytesV5> v5{1, 3, 66, 1, 0, 1, 1};
        ASSERT_TRUE(store.write("settings", 5, std::as_bytes(std::span<const std::uint8_t>(v5))));
    }

    {
        auto     store = retropp::SaveStore::atPath(root);
        Settings loaded{};
        ASSERT_TRUE(kirpich::loadSettings(store, loaded))
            << "a document from the last release must still load";
        EXPECT_TRUE(loaded.fullscreen);
        EXPECT_EQ(loaded.windowScale, 3);
        EXPECT_EQ(loaded.shadeRamp, 66);
        EXPECT_TRUE(loaded.ghostPiece);
        EXPECT_FALSE(loaded.newModes);
        EXPECT_TRUE(loaded.fixAudio);
        EXPECT_TRUE(loaded.showStats);
        EXPECT_FALSE(loaded.customPalette) << "a setting the document predates takes its default";
        EXPECT_EQ(kirpich::paletteIndexOf(loaded), 66) << "still drawn through the chosen ramp";

        const auto migrated = store.read("settings");
        ASSERT_TRUE(migrated.has_value());
        EXPECT_EQ(migrated->schemaVersion, kirpich::kSettingsSchemaVersion);
        EXPECT_EQ(migrated->payload.size(), kirpich::kSettingsImageBytes)
            << "a version 5 document must reach the decoder at the current length";
        EXPECT_EQ(loaded.paletteRotation, kirpich::PaletteRotation::OFF)
            << "a setting the document predates takes its default";
        EXPECT_EQ(loaded.scaling, kirpich::FullscreenScaling::FIT);
        EXPECT_EQ(loaded.aspect, kirpich::FullscreenAspect::SQUARE);
        EXPECT_TRUE(loaded.dmg == kirpich::DmgMode{}) << "the DMG look OFF, its custom parts on";
    }

    std::filesystem::remove_all(root);
}

// (8) A settings document written by a released build - Kirpich 0.9.0 and 0.9.1 wrote version 1,
// three bytes - is migrated on the way in rather than read short. The three values it carries survive
// exactly, and the one it predates comes up off.
//
// This is written as the old build wrote it: a version-1 document with a version-1 payload, straight
// through the store. Reading it back through the shipped loader is the whole assertion.
TEST(SettingsValue, AVersionOneDocumentFromAReleasedBuildMigratesForward) {
    const std::filesystem::path root =
        std::filesystem::temp_directory_path() / "kirpich_settings_v1_migration";
    std::filesystem::remove_all(root);

    {
        auto store = retropp::SaveStore::atPath(root);
        // Fullscreen on, scale 2, ramp 5 - and no fourth byte, because there was no fourth setting.
        const std::array<std::uint8_t, kirpich::kSettingsImageBytesV1> v1{1, 2, 5};
        ASSERT_TRUE(store.write("settings", 1,
                                std::as_bytes(std::span<const std::uint8_t>(v1))));
    }

    {
        auto     store = retropp::SaveStore::atPath(root);
        Settings loaded{};
        ASSERT_TRUE(kirpich::loadSettings(store, loaded))
            << "a document from the last release must still load";
        EXPECT_TRUE(loaded.fullscreen);
        EXPECT_EQ(loaded.windowScale, 2);
        EXPECT_EQ(loaded.shadeRamp, 5);
        EXPECT_FALSE(loaded.ghostPiece) << "a setting the document predates takes its default";

        // …and it got there by being migrated, not by the short-image fallback happening to leave
        // the same answer. The two are indistinguishable from the decoded values alone - both end
        // with the ghost off - so the store is asked what the payload arrived as. loadSettings has
        // already declared the version and registered the step on this store, so this read walks the
        // same chain the load did.
        const auto migrated = store.read("settings");
        ASSERT_TRUE(migrated.has_value());
        EXPECT_EQ(migrated->schemaVersion, kirpich::kSettingsSchemaVersion);
        EXPECT_EQ(migrated->payload.size(), kirpich::kSettingsImageBytes)
            << "a version 1 document must reach the decoder at the current length";
        EXPECT_EQ(loaded.scaling, kirpich::FullscreenScaling::FIT);
        EXPECT_EQ(loaded.aspect, kirpich::FullscreenAspect::SQUARE);
        EXPECT_TRUE(loaded.dmg == kirpich::DmgMode{}) << "the DMG look OFF, its custom parts on";
    }

    // Saved again, it is written at the current version and reads back without migrating.
    {
        auto     store = retropp::SaveStore::atPath(root);
        Settings loaded{};
        ASSERT_TRUE(kirpich::loadSettings(store, loaded));
        loaded.ghostPiece = true;
        ASSERT_TRUE(kirpich::saveSettings(loaded, store));

        const auto doc = store.read("settings");
        ASSERT_TRUE(doc.has_value());
        EXPECT_EQ(doc->schemaVersion, kirpich::kSettingsSchemaVersion);
        EXPECT_EQ(doc->payload.size(), kirpich::kSettingsImageBytes);
    }

    std::filesystem::remove_all(root);
}

// (9) The settings and the top scores share one store, and a store carries ONE current version and
// ONE migration chain for every document in it. So a loader that declares version 2 and registers a
// 1 -> 2 step has changed the terms every other document in that store is read under - and the top
// scores are still at version 1, on the same disk, belonging to the same player.
//
// Each loader declaring its own version immediately before its own read is what keeps them apart.
// This asserts it in the order a launch performs it, because that order is the one that would lose a
// player's scores: settings first (main.cpp), then the boot's read of the tables.
TEST(SettingsValue, LoadingSettingsDoesNotDisturbTheTopScoresInTheSameStore) {
    const std::filesystem::path root =
        std::filesystem::temp_directory_path() / "kirpich_settings_shares_a_store";
    std::filesystem::remove_all(root);

    kirpich::HighScoreState written{};
    written.typeA[0][0].score = 12345;
    using C                   = kirpich::CharTile;
    written.typeA[0][0].name  = {C::LETTER_A, C::LETTER_B, C::LETTER_C,
                                 C::SPACE,    C::SPACE,    C::SPACE};

    {
        auto store = retropp::SaveStore::atPath(root);
        ASSERT_TRUE(kirpich::saveTopScores(written, store));
        ASSERT_TRUE(kirpich::saveSettings(Settings{.shadeRamp = 3}, store));
    }

    {
        auto store = retropp::SaveStore::atPath(root);

        Settings settings{};
        ASSERT_TRUE(kirpich::loadSettings(store, settings));
        EXPECT_EQ(settings.shadeRamp, 3);

        // Now the store is set to the settings' version with the settings' migration registered.
        // The top scores must still read as themselves.
        kirpich::HighScoreState scores{};
        ASSERT_TRUE(kirpich::loadTopScores(store, scores))
            << "the settings' schema version must not follow the top scores into their own read";
        EXPECT_EQ(scores.typeA[0][0].score, 12345u);
        EXPECT_TRUE(scores == written);
    }

    std::filesystem::remove_all(root);
}

// (7) The default the screen and the window both start from is the engine's own window scale, so a
// player who never opens the screen gets the window the engine would have opened anyway.
TEST(SettingsValue, DefaultsAreWindowedAtTheEngineScale) {
    const Settings defaults{};
    EXPECT_FALSE(defaults.fullscreen);
    EXPECT_EQ(defaults.windowScale, kirpich::kDefaultWindowScale);
    EXPECT_EQ(defaults.windowScale, retropp::EngineConfig{}.enhancements.windowScale);
    EXPECT_EQ(defaults.shadeRamp, kirpich::render::kDefaultShadeRamp);
    EXPECT_FALSE(defaults.customPalette);
    EXPECT_EQ(defaults.scaling, kirpich::FullscreenScaling::FIT);
    EXPECT_EQ(defaults.aspect, kirpich::FullscreenAspect::SQUARE);
    EXPECT_TRUE(defaults.dmg == kirpich::DmgMode{});
    EXPECT_EQ(defaults.dmg.enabled, kirpich::DmgEnabled::OFF)
        << "the DMG look is off until a player asks for it";
    EXPECT_TRUE(defaults.dmg.custom.tint);
    EXPECT_TRUE(defaults.dmg.custom.ghost);
    EXPECT_TRUE(defaults.dmg.custom.grid);
}

// (10) The palette index the frame draws through: the custom set while the flag is set, whatever the
// ramp byte says underneath, and the clamped ramp otherwise - swept over every ramp and past the
// table, since a stored byte can hold anything.
TEST(SettingsValue, PaletteIndexIsTheCustomSetOrTheClampedRamp) {
    for (int ramp = 0; ramp <= 255; ++ramp) {
        const auto byte = static_cast<std::uint8_t>(ramp);
        EXPECT_EQ(kirpich::paletteIndexOf(Settings{.shadeRamp = byte, .customPalette = false}),
                  kirpich::render::clampShadeRamp(ramp))
            << "ramp " << ramp;
        EXPECT_EQ(kirpich::paletteIndexOf(Settings{.shadeRamp = byte, .customPalette = true}),
                  kirpich::render::kCustomRamp)
            << "ramp " << ramp;
    }
    EXPECT_EQ(kirpich::render::kCustomRamp, kirpich::render::kShadeRampCount)
        << "the custom set is the one index past the table";
    EXPECT_EQ(kirpich::render::kPaletteChoiceCount, kirpich::render::kShadeRampCount + 2)
        << "the custom set and the rotation set are the two indices past the table";
}

// (11) The newest step on its own, against a version 6 image that carries every switch ON and the
// custom palette in use. It appends the rotation mode off and touches nothing else, and the image it
// makes decodes with the frame still drawn through the custom set.
TEST(SettingsValue, ThePaletteRotationMigrationAppendsOffAndLeavesTheRestAlone) {
    const std::vector<std::byte> v6{std::byte{1}, std::byte{6}, std::byte{2}, std::byte{1},
                                    std::byte{1}, std::byte{1}, std::byte{1}, std::byte{1}};
    ASSERT_EQ(v6.size(), kirpich::kSettingsImageBytesV6);

    const std::vector<std::byte> v7 = kirpich::migrateSettingsV6ToV7(v6);

    ASSERT_EQ(v7.size(), kirpich::kSettingsImageBytesV7);
    for (std::size_t i = 0; i < v6.size(); ++i) {
        EXPECT_EQ(v7[i], v6[i]) << "byte " << i << " belonged to version 6 and must survive";
    }
    EXPECT_EQ(v7[kirpich::kSettingsImageBytesV6], std::byte{0})
        << "a document written before the palette could follow the level kept one palette";

    Settings decoded{};
    const std::span<const std::uint8_t> image(
        reinterpret_cast<const std::uint8_t*>(v7.data()), v7.size());
    ASSERT_TRUE(kirpich::decodeSettings(image, decoded));
    EXPECT_TRUE(decoded.fullscreen);
    EXPECT_EQ(decoded.windowScale, 6);
    EXPECT_EQ(decoded.shadeRamp, 2);
    EXPECT_TRUE(decoded.ghostPiece);
    EXPECT_TRUE(decoded.newModes);
    EXPECT_TRUE(decoded.fixAudio);
    EXPECT_TRUE(decoded.showStats);
    EXPECT_TRUE(decoded.customPalette);
    EXPECT_EQ(decoded.paletteRotation, kirpich::PaletteRotation::OFF);
    EXPECT_EQ(kirpich::paletteIndexOf(decoded), kirpich::render::kCustomRamp);
}

// (12) A settings document written by the shipped 0.10.2 build - version 6, eight bytes - loads
// through the shipped loader with its eight values intact, the palette not following the level, and
// the payload arriving at the current length: migrated, not read short.
TEST(SettingsValue, AVersionSixDocumentFromZeroTenPointTwoMigratesForward) {
    const std::filesystem::path root =
        std::filesystem::temp_directory_path() / "kirpich_settings_v6_migration";
    std::filesystem::remove_all(root);

    {
        auto store = retropp::SaveStore::atPath(root);
        // Windowed, scale 5, ramp 41, ghost off, new modes on, the audio fix off, the statistics on,
        // the custom palette in use - and no ninth byte, because there was no ninth setting.
        const std::array<std::uint8_t, kirpich::kSettingsImageBytesV6> v6{0, 5, 41, 0, 1, 0, 1, 1};
        ASSERT_TRUE(store.write("settings", 6, std::as_bytes(std::span<const std::uint8_t>(v6))));
    }

    {
        auto     store = retropp::SaveStore::atPath(root);
        Settings loaded{};
        ASSERT_TRUE(kirpich::loadSettings(store, loaded))
            << "a document from the last release must still load";
        EXPECT_FALSE(loaded.fullscreen);
        EXPECT_EQ(loaded.windowScale, 5);
        EXPECT_EQ(loaded.shadeRamp, 41);
        EXPECT_FALSE(loaded.ghostPiece);
        EXPECT_TRUE(loaded.newModes);
        EXPECT_FALSE(loaded.fixAudio);
        EXPECT_TRUE(loaded.showStats);
        EXPECT_TRUE(loaded.customPalette);
        EXPECT_EQ(loaded.paletteRotation, kirpich::PaletteRotation::OFF)
            << "a setting the document predates takes its default";

        const auto migrated = store.read("settings");
        ASSERT_TRUE(migrated.has_value());
        EXPECT_EQ(migrated->schemaVersion, kirpich::kSettingsSchemaVersion);
        EXPECT_EQ(migrated->payload.size(), kirpich::kSettingsImageBytes)
            << "a version 6 document must reach the decoder at the current length";
        EXPECT_EQ(loaded.scaling, kirpich::FullscreenScaling::FIT);
        EXPECT_EQ(loaded.aspect, kirpich::FullscreenAspect::SQUARE);
        EXPECT_TRUE(loaded.dmg == kirpich::DmgMode{}) << "the DMG look OFF, its custom parts on";
    }

    std::filesystem::remove_all(root);
}

// (13) A stored mode byte names a mode only when this build has one of that value; anything past the
// last reads as off, both on its own and as the ninth byte of an image.
TEST(SettingsValue, AModeByteThisBuildDoesNotNameReadsAsOff) {
    using kirpich::PaletteRotation;
    EXPECT_EQ(kirpich::paletteRotationOf(0), PaletteRotation::OFF);
    EXPECT_EQ(kirpich::paletteRotationOf(1), PaletteRotation::HOTTER);
    EXPECT_EQ(kirpich::paletteRotationOf(2), PaletteRotation::COLDER);
    EXPECT_EQ(kirpich::paletteRotationOf(3), PaletteRotation::RAINBOW);
    EXPECT_EQ(kirpich::paletteRotationOf(4), PaletteRotation::CUSTOM);
    EXPECT_EQ(kirpich::paletteRotationOf(5), PaletteRotation::OFF);
    EXPECT_EQ(kirpich::paletteRotationOf(255), PaletteRotation::OFF);

    for (const auto& [byte, mode] : {std::pair{std::uint8_t{3}, PaletteRotation::RAINBOW},
                                     std::pair{std::uint8_t{5}, PaletteRotation::OFF},
                                     std::pair{std::uint8_t{255}, PaletteRotation::OFF}}) {
        const std::array<std::uint8_t, kirpich::kSettingsImageBytes> image{0, 4, 0, 0, 0,
                                                                           0, 0, 0, byte};
        Settings decoded{.paletteRotation = PaletteRotation::COLDER};
        ASSERT_TRUE(kirpich::decodeSettings(image, decoded));
        EXPECT_EQ(decoded.paletteRotation, mode) << "byte " << +byte;
    }
}

// (14) The newest step on its own, against a version 7 image that carries every switch ON and a
// rotation in use. It appends the name-digits flag off and touches nothing else: the top-score wheel
// of a document written before digits were offered is the cartridge's.
TEST(SettingsValue, TheV7ToV8StepAppendsTheNameDigitsFlagOff) {
    const std::vector<std::byte> v7{std::byte{1}, std::byte{6}, std::byte{2},
                                    std::byte{1}, std::byte{1}, std::byte{1},
                                    std::byte{1}, std::byte{1}, std::byte{4}};
    ASSERT_EQ(v7.size(), kirpich::kSettingsImageBytesV7);

    const std::vector<std::byte> v8 = kirpich::migrateSettingsV7ToV8(v7);

    ASSERT_EQ(v8.size(), kirpich::kSettingsImageBytesV8);
    for (std::size_t i = 0; i < v7.size(); ++i) {
        EXPECT_EQ(v8[i], v7[i]) << "byte " << i << " belonged to version 7 and must survive";
    }
    EXPECT_EQ(v8[kirpich::kSettingsImageBytesV7], std::byte{0});

    Settings decoded{.nameDigits = true};
    const std::span<const std::uint8_t> image(
        reinterpret_cast<const std::uint8_t*>(v8.data()), v8.size());
    ASSERT_TRUE(kirpich::decodeSettings(image, decoded));
    EXPECT_TRUE(decoded.customPalette);
    EXPECT_EQ(decoded.paletteRotation, kirpich::PaletteRotation::CUSTOM);
    EXPECT_FALSE(decoded.nameDigits);

    // And the store runs it: a version 7 document loads with the flag off at the current length.
    const std::filesystem::path root =
        std::filesystem::temp_directory_path() / "kirpich_settings_v7_migration";
    std::filesystem::remove_all(root);
    {
        auto store = retropp::SaveStore::atPath(root);
        ASSERT_TRUE(store.write("settings", 7, std::span<const std::byte>(v7)));
    }
    {
        auto     store = retropp::SaveStore::atPath(root);
        Settings loaded{.nameDigits = true};
        ASSERT_TRUE(kirpich::loadSettings(store, loaded));
        EXPECT_EQ(loaded.paletteRotation, kirpich::PaletteRotation::CUSTOM);
        EXPECT_FALSE(loaded.nameDigits);
        EXPECT_EQ(loaded.scaling, kirpich::FullscreenScaling::FIT);
        EXPECT_EQ(loaded.aspect, kirpich::FullscreenAspect::SQUARE);
        EXPECT_TRUE(loaded.dmg == kirpich::DmgMode{}) << "the DMG look OFF, its custom parts on";
        const auto migrated = store.read("settings");
        ASSERT_TRUE(migrated.has_value());
        EXPECT_EQ(migrated->schemaVersion, kirpich::kSettingsSchemaVersion);
        EXPECT_EQ(migrated->payload.size(), kirpich::kSettingsImageBytes);
    }
    std::filesystem::remove_all(root);
}

// (15) The V8 -> V9 step on its own, against a version 8 image that carries every switch on and a
// rotation in use. It appends the two fullscreen bytes - FIT, then SQUARE - and touches nothing else,
// and the image it makes decodes to fit with the handheld's square pixel.
TEST(SettingsValue, TheV8ToV9StepAppendsFitAndSquare) {
    const std::vector<std::byte> v8{std::byte{1}, std::byte{6}, std::byte{2}, std::byte{1},
                                    std::byte{1}, std::byte{1}, std::byte{1}, std::byte{1},
                                    std::byte{4}, std::byte{1}};
    ASSERT_EQ(v8.size(), kirpich::kSettingsImageBytesV8);

    const std::vector<std::byte> v9 = kirpich::migrateSettingsV8ToV9(v8);

    ASSERT_EQ(v9.size(), kirpich::kSettingsImageBytesV9);
    for (std::size_t i = 0; i < v8.size(); ++i) {
        EXPECT_EQ(v9[i], v8[i]) << "byte " << i << " belonged to version 8 and must survive";
    }
    EXPECT_EQ(v9[kirpich::kSettingsImageBytesV8], std::byte{0}) << "fit";
    EXPECT_EQ(v9[kirpich::kSettingsImageBytesV8 + 1], std::byte{0}) << "square";

    Settings decoded{.scaling = kirpich::FullscreenScaling::INTEGER,
                     .aspect  = kirpich::FullscreenAspect::WIDE};
    const std::span<const std::uint8_t> image(
        reinterpret_cast<const std::uint8_t*>(v9.data()), v9.size());
    ASSERT_TRUE(kirpich::decodeSettings(image, decoded));
    EXPECT_TRUE(decoded.fullscreen);
    EXPECT_EQ(decoded.paletteRotation, kirpich::PaletteRotation::CUSTOM);
    EXPECT_TRUE(decoded.nameDigits);
    EXPECT_EQ(decoded.scaling, kirpich::FullscreenScaling::FIT);
    EXPECT_EQ(decoded.aspect, kirpich::FullscreenAspect::SQUARE);
}

// (16) A settings document written by the shipped 0.10.3 build - version 8, ten bytes - loads through
// the shipped loader with its ten values intact, fit and square, and the payload arriving at the
// current length: migrated, not read short.
TEST(SettingsValue, AVersionEightDocumentFromZeroTenPointThreeMigratesForward) {
    const std::filesystem::path root =
        std::filesystem::temp_directory_path() / "kirpich_settings_v8_migration";
    std::filesystem::remove_all(root);

    {
        auto store = retropp::SaveStore::atPath(root);
        // Fullscreen, scale 7, ramp 52, ghost on, new modes off, the audio fix on, the statistics off,
        // the custom palette in use, the hotter rotation, digits on - and no eleventh byte.
        const std::array<std::uint8_t, kirpich::kSettingsImageBytesV8> v8{1, 7, 52, 1, 0,
                                                                          1, 0, 1, 1, 1};
        ASSERT_TRUE(store.write("settings", 8, std::as_bytes(std::span<const std::uint8_t>(v8))));
    }

    {
        auto     store = retropp::SaveStore::atPath(root);
        Settings loaded{.scaling = kirpich::FullscreenScaling::INTEGER,
                        .aspect  = kirpich::FullscreenAspect::WIDE};
        ASSERT_TRUE(kirpich::loadSettings(store, loaded))
            << "a document from the last release must still load";
        EXPECT_TRUE(loaded.fullscreen);
        EXPECT_EQ(loaded.windowScale, 7);
        EXPECT_EQ(loaded.shadeRamp, 52);
        EXPECT_TRUE(loaded.ghostPiece);
        EXPECT_FALSE(loaded.newModes);
        EXPECT_TRUE(loaded.fixAudio);
        EXPECT_FALSE(loaded.showStats);
        EXPECT_TRUE(loaded.customPalette);
        EXPECT_EQ(loaded.paletteRotation, kirpich::PaletteRotation::HOTTER);
        EXPECT_TRUE(loaded.nameDigits);
        EXPECT_EQ(loaded.scaling, kirpich::FullscreenScaling::FIT)
            << "a setting the document predates takes its default";
        EXPECT_EQ(loaded.aspect, kirpich::FullscreenAspect::SQUARE)
            << "a setting the document predates takes its default";
        EXPECT_TRUE(loaded.dmg == kirpich::DmgMode{}) << "the DMG look OFF, its custom parts on";

        const auto migrated = store.read("settings");
        ASSERT_TRUE(migrated.has_value());
        EXPECT_EQ(migrated->schemaVersion, kirpich::kSettingsSchemaVersion);
        EXPECT_EQ(migrated->payload.size(), kirpich::kSettingsImageBytes)
            << "a version 8 document must reach the decoder at the current length";
    }

    std::filesystem::remove_all(root);
}

// (17) A stored scaling or aspect byte names a value only when this build has one of that value;
// anything past the last reads as the default, both on its own and as bytes 10 and 11 of an image.
TEST(SettingsValue, AFullscreenByteThisBuildDoesNotNameReadsAsTheDefault) {
    using kirpich::FullscreenAspect;
    using kirpich::FullscreenScaling;
    EXPECT_EQ(kirpich::fullscreenScalingOf(0), FullscreenScaling::FIT);
    EXPECT_EQ(kirpich::fullscreenScalingOf(1), FullscreenScaling::INTEGER);
    EXPECT_EQ(kirpich::fullscreenScalingOf(2), FullscreenScaling::FIT);
    EXPECT_EQ(kirpich::fullscreenScalingOf(255), FullscreenScaling::FIT);
    EXPECT_EQ(kirpich::fullscreenAspectOf(0), FullscreenAspect::SQUARE);
    EXPECT_EQ(kirpich::fullscreenAspectOf(1), FullscreenAspect::WIDE);
    EXPECT_EQ(kirpich::fullscreenAspectOf(2), FullscreenAspect::SQUARE);
    EXPECT_EQ(kirpich::fullscreenAspectOf(255), FullscreenAspect::SQUARE);

    struct Case {
        std::uint8_t      scalingByte;
        std::uint8_t      aspectByte;
        FullscreenScaling scaling;
        FullscreenAspect  aspect;
    };
    for (const Case& c : {Case{1, 1, FullscreenScaling::INTEGER, FullscreenAspect::WIDE},
                          Case{2, 2, FullscreenScaling::FIT, FullscreenAspect::SQUARE},
                          Case{255, 255, FullscreenScaling::FIT, FullscreenAspect::SQUARE}}) {
        const std::array<std::uint8_t, kirpich::kSettingsImageBytes> image{
            0, 4, 0, 0, 0, 0, 0, 0, 0, 0, c.scalingByte, c.aspectByte};
        // Started from the other value of each, so a decode that wrote nothing cannot pass.
        Settings decoded{
            .scaling = c.scaling == FullscreenScaling::FIT ? FullscreenScaling::INTEGER
                                                           : FullscreenScaling::FIT,
            .aspect  = c.aspect == FullscreenAspect::SQUARE ? FullscreenAspect::WIDE
                                                            : FullscreenAspect::SQUARE};
        ASSERT_TRUE(kirpich::decodeSettings(image, decoded));
        EXPECT_EQ(decoded.scaling, c.scaling) << "byte " << +c.scalingByte;
        EXPECT_EQ(decoded.aspect, c.aspect) << "byte " << +c.aspectByte;
    }
}

// (18) The V9 -> V10 step on its own, against a version 9 image that carries every switch on, integer
// scaling and the wide pixel. It appends the DMG look's five bytes - the selection OFF, then the tint,
// the ghost and the grid on, then the contrast at 5 - and touches nothing else, and the image it makes
// decodes to the look OFF with every custom part on and the contrast at its middle.
TEST(SettingsValue, TheV9ToV10StepAppendsTheModeOffAndItsPartsOn) {
    const std::vector<std::byte> v9{std::byte{1}, std::byte{6}, std::byte{2}, std::byte{1},
                                    std::byte{1}, std::byte{1}, std::byte{1}, std::byte{1},
                                    std::byte{4}, std::byte{1}, std::byte{1}, std::byte{1}};
    ASSERT_EQ(v9.size(), kirpich::kSettingsImageBytesV9);

    const std::vector<std::byte> v10 = kirpich::migrateSettingsV9ToV10(v9);

    ASSERT_EQ(v10.size(), kirpich::kSettingsImageBytesV10);
    for (std::size_t i = 0; i < v9.size(); ++i) {
        EXPECT_EQ(v10[i], v9[i]) << "byte " << i << " belonged to version 9 and must survive";
    }
    EXPECT_EQ(v10[kirpich::kSettingsImageBytesV9], std::byte{0}) << "the selection OFF";
    EXPECT_EQ(v10[kirpich::kSettingsImageBytesV9 + 1], std::byte{1}) << "the tint on";
    EXPECT_EQ(v10[kirpich::kSettingsImageBytesV9 + 2], std::byte{1}) << "the ghost on";
    EXPECT_EQ(v10[kirpich::kSettingsImageBytesV9 + 3], std::byte{1}) << "the grid on";
    EXPECT_EQ(v10[kirpich::kSettingsImageBytesV9 + 4], std::byte{5}) << "the contrast at its middle";

    // Started from the opposite of each, so a decode that wrote nothing cannot pass.
    Settings decoded{.dmg = {.enabled  = kirpich::DmgEnabled::ALL,
                             .custom   = {.tint = false, .ghost = false, .grid = false},
                             .contrast = 0}};
    const std::span<const std::uint8_t> image(
        reinterpret_cast<const std::uint8_t*>(v10.data()), v10.size());
    ASSERT_TRUE(kirpich::decodeSettings(image, decoded));
    EXPECT_TRUE(decoded.fullscreen);
    EXPECT_EQ(decoded.paletteRotation, kirpich::PaletteRotation::CUSTOM);
    EXPECT_TRUE(decoded.nameDigits);
    EXPECT_EQ(decoded.scaling, kirpich::FullscreenScaling::INTEGER);
    EXPECT_EQ(decoded.aspect, kirpich::FullscreenAspect::WIDE);
    EXPECT_EQ(decoded.dmg.enabled, kirpich::DmgEnabled::OFF);
    EXPECT_TRUE(decoded.dmg.custom.tint);
    EXPECT_TRUE(decoded.dmg.custom.ghost);
    EXPECT_TRUE(decoded.dmg.custom.grid);
    EXPECT_EQ(decoded.dmg.contrast, kirpich::kDmgContrastNeutral);
}

// (18b) The contrast byte reads as itself from 0 to 10, and a value past the top this build offers is
// clamped to it rather than refused; a sixteen-byte image, written before the contrast was carried,
// leaves the contrast at its default.
TEST(SettingsValue, TheContrastByteReadsAsItselfAndClamps) {
    for (int byte = 0; byte < 256; ++byte) {
        auto image = kirpich::encodeSettings(Settings{});
        image[16]  = static_cast<std::uint8_t>(byte);
        Settings decoded{};
        ASSERT_TRUE(kirpich::decodeSettings(image, decoded));
        EXPECT_EQ(decoded.dmg.contrast, byte <= 10 ? byte : 10) << "byte " << byte;
    }

    const auto full = kirpich::encodeSettings(Settings{.dmg = {.contrast = 2}});
    Settings   shorter{.dmg = {.contrast = 7}};
    ASSERT_TRUE(kirpich::decodeSettings(std::span<const std::uint8_t>{full.data(), 16}, shorter));
    EXPECT_EQ(shorter.dmg.contrast, 7) << "a byte the image does not carry keeps its value";
}

// (19) A settings document written by the shipped 0.10.4 build - version 9, twelve bytes - loads
// through the shipped loader with its twelve values intact, the DMG look OFF with its custom parts on,
// and the payload arriving at the current length: migrated, not read short.
TEST(SettingsValue, AVersionNineDocumentFromZeroTenPointFourMigratesForward) {
    const std::filesystem::path root =
        std::filesystem::temp_directory_path() / "kirpich_settings_v9_migration";
    std::filesystem::remove_all(root);

    {
        auto store = retropp::SaveStore::atPath(root);
        // Windowed, scale 5, ramp 23, ghost on, new modes on, the audio fix off, the statistics on, no
        // custom palette, the colder rotation, digits off, integer scaling, the wide pixel - and no
        // thirteenth byte.
        const std::array<std::uint8_t, kirpich::kSettingsImageBytesV9> v9{0, 5, 23, 1, 1, 0,
                                                                          1, 0, 2, 0, 1, 1};
        ASSERT_TRUE(store.write("settings", 9, std::as_bytes(std::span<const std::uint8_t>(v9))));
    }

    {
        auto     store = retropp::SaveStore::atPath(root);
        Settings loaded{.dmg = {.enabled = kirpich::DmgEnabled::ALL,
                                .custom  = {.tint = false, .ghost = false, .grid = false,
                                            .shadow = false, .texture = false}}};
        ASSERT_TRUE(kirpich::loadSettings(store, loaded))
            << "a document from the last release must still load";
        EXPECT_FALSE(loaded.fullscreen);
        EXPECT_EQ(loaded.windowScale, 5);
        EXPECT_EQ(loaded.shadeRamp, 23);
        EXPECT_TRUE(loaded.ghostPiece);
        EXPECT_TRUE(loaded.newModes);
        EXPECT_FALSE(loaded.fixAudio);
        EXPECT_TRUE(loaded.showStats);
        EXPECT_FALSE(loaded.customPalette);
        EXPECT_EQ(loaded.paletteRotation, kirpich::PaletteRotation::COLDER);
        EXPECT_FALSE(loaded.nameDigits);
        EXPECT_EQ(loaded.scaling, kirpich::FullscreenScaling::INTEGER);
        EXPECT_EQ(loaded.aspect, kirpich::FullscreenAspect::WIDE);
        EXPECT_TRUE(loaded.dmg == kirpich::DmgMode{})
            << "a setting the document predates takes its default";

        const auto migrated = store.read("settings");
        ASSERT_TRUE(migrated.has_value());
        EXPECT_EQ(migrated->schemaVersion, kirpich::kSettingsSchemaVersion);
        EXPECT_EQ(migrated->payload.size(), kirpich::kSettingsImageBytes)
            << "a version 9 document must reach the decoder at the current length";
    }

    std::filesystem::remove_all(root);
}

// (20) The V10 -> V11 step on its own, against a version 10 image with the look CUSTOM, every custom
// part off and the contrast at 9. It appends the shadow and the texture parts on and touches nothing
// else, and the image it makes decodes to both on with the rest as the version 10 image said.
TEST(SettingsValue, TheV10ToV11StepAppendsTheShadowAndTheTextureOn) {
    const std::vector<std::byte> v10{std::byte{1}, std::byte{6}, std::byte{2}, std::byte{1},
                                     std::byte{1}, std::byte{1}, std::byte{1}, std::byte{1},
                                     std::byte{4}, std::byte{1}, std::byte{1}, std::byte{1},
                                     std::byte{2}, std::byte{0}, std::byte{0}, std::byte{0},
                                     std::byte{9}};
    ASSERT_EQ(v10.size(), kirpich::kSettingsImageBytesV10);

    const std::vector<std::byte> v11 = kirpich::migrateSettingsV10ToV11(v10);

    ASSERT_EQ(v11.size(), kirpich::kSettingsImageBytesV11);
    for (std::size_t i = 0; i < v10.size(); ++i) {
        EXPECT_EQ(v11[i], v10[i]) << "byte " << i << " belonged to version 10 and must survive";
    }
    EXPECT_EQ(v11[kirpich::kSettingsImageBytesV10], std::byte{1}) << "the shadow on";
    EXPECT_EQ(v11[kirpich::kSettingsImageBytesV10 + 1], std::byte{1}) << "the texture on";

    // Started from both off, so a decode that wrote nothing cannot pass.
    Settings decoded{.dmg = {.custom = {.shadow = false, .texture = false}}};
    const std::span<const std::uint8_t> image(
        reinterpret_cast<const std::uint8_t*>(v11.data()), v11.size());
    ASSERT_TRUE(kirpich::decodeSettings(image, decoded));
    EXPECT_EQ(decoded.dmg.enabled, kirpich::DmgEnabled::CUSTOM);
    EXPECT_FALSE(decoded.dmg.custom.tint);
    EXPECT_FALSE(decoded.dmg.custom.ghost);
    EXPECT_FALSE(decoded.dmg.custom.grid);
    EXPECT_TRUE(decoded.dmg.custom.shadow);
    EXPECT_TRUE(decoded.dmg.custom.texture);
    EXPECT_EQ(decoded.dmg.contrast, 9);
    EXPECT_EQ(decoded.aspect, kirpich::FullscreenAspect::WIDE);
}

// (21) The V11 -> V12 step on its own, against a version 11 image with every byte that can be one set to one.
// It appends the hide-1P-stats flag off and touches nothing else, and the image it makes decodes to the figures
// shown with the rest as the version 11 image said.
TEST(SettingsValue, TheV11ToV12StepAppendsHideStatsOff) {
    const std::vector<std::byte> v11{std::byte{1}, std::byte{6}, std::byte{2}, std::byte{1}, std::byte{1},
                                     std::byte{1}, std::byte{1}, std::byte{1}, std::byte{4}, std::byte{1},
                                     std::byte{1}, std::byte{1}, std::byte{2}, std::byte{1}, std::byte{1},
                                     std::byte{1}, std::byte{9}, std::byte{1}, std::byte{1}};
    ASSERT_EQ(v11.size(), kirpich::kSettingsImageBytesV11);

    const std::vector<std::byte> v12 = kirpich::migrateSettingsV11ToV12(v11);

    ASSERT_EQ(v12.size(), kirpich::kSettingsImageBytes);
    for (std::size_t i = 0; i < v11.size(); ++i) {
        EXPECT_EQ(v12[i], v11[i]) << "byte " << i << " belonged to version 11 and must survive";
    }
    EXPECT_EQ(v12[kirpich::kSettingsImageBytesV11], std::byte{0}) << "the one-player figures shown";

    // Started from hidden, so a decode that wrote nothing cannot pass.
    Settings decoded{.hideSinglePlayerStats = true};
    const std::span<const std::uint8_t> image(reinterpret_cast<const std::uint8_t*>(v12.data()), v12.size());
    ASSERT_TRUE(kirpich::decodeSettings(image, decoded));
    EXPECT_FALSE(decoded.hideSinglePlayerStats);
    EXPECT_TRUE(decoded.dmg.custom.shadow);
    EXPECT_TRUE(decoded.dmg.custom.texture);
    EXPECT_EQ(decoded.dmg.contrast, 9);

    // A version 11 image read short keeps the flag as it was: the byte is not there to say otherwise.
    Settings shortRead{.hideSinglePlayerStats = true};
    const std::span<const std::uint8_t> v11Image(reinterpret_cast<const std::uint8_t*>(v11.data()), v11.size());
    ASSERT_TRUE(kirpich::decodeSettings(v11Image, shortRead));
    EXPECT_TRUE(shortRead.hideSinglePlayerStats);
}

}  // namespace
