// The DMG look's settings-to-effect derivations - behavioral tests over src/render/dmg_mode.h, the
// selection's derivations in src/state/settings.h, and the palette lock the tint holds
// (paletteLocked, paletteIndexOf, and framePaletteIndex in src/systems/frame_palette.h).
//
// Device-free: no renderer, no stage registration. The stage id is a plain value cast from an
// integer, since dmgModeEffect only carries it through. What the shader draws is judged by eye; what
// is pinned here is what the frame is told to draw.

#include <gtest/gtest.h>

#include <optional>

#include <kirpich/game_state.h>

#include <retropp/draw_state.h>
#include <retropp/geometry.h>
#include <retropp/output.h>

#include "render/dmg_mode.h"
#include "render/palettes.h"
#include "state/custom_rotations.h"
#include "state/settings.h"
#include "systems/frame_palette.h"
#include "systems/game_context.h"

namespace {

using kirpich::DmgEnabled;
using kirpich::DmgMode;
using kirpich::DmgParts;
using kirpich::Settings;
using kirpich::render::dmgModeEffect;

constexpr auto kStage = static_cast<retropp::PostProcessStageId>(7);

// Every combination of the five custom parts, for the selection to be held against.
DmgParts parts(unsigned bits) {
    return {.tint   = (bits & 1u) != 0,
            .ghost  = (bits & 2u) != 0,
            .grid   = (bits & 4u) != 0,
            .shadow = (bits & 8u) != 0,
            .texture = (bits & 16u) != 0};
}

Settings look(DmgEnabled enabled, DmgParts custom = {}) {
    return Settings{.dmg = DmgMode{.enabled = enabled, .custom = custom}};
}

// (1) OFF is off: whatever the custom parts say, the frame carries no stage and draws no part.
TEST(DmgMode, OffCarriesNoEffectWhateverThePartsSay) {
    for (unsigned bits = 0; bits < 32; ++bits) {
        const Settings s = look(DmgEnabled::OFF, parts(bits));
        EXPECT_FALSE(dmgModeEffect(s, kStage).has_value()) << "parts " << bits;
        EXPECT_EQ(kirpich::dmgPartsDrawn(s),
                  (DmgParts{
                      .tint = false, .ghost = false, .grid = false, .shadow = false, .texture = false}));
        EXPECT_TRUE(kirpich::dmgPartsLocked(s));
    }
}

// (2) ALL draws every part, whatever the custom parts say, and leaves them as they are.
TEST(DmgMode, AllDrawsEveryPartWhateverTheCustomPartsSay) {
    using namespace kirpich::render;
    for (unsigned bits = 0; bits < 32; ++bits) {
        const Settings s = look(DmgEnabled::ALL, parts(bits));
        const auto     effect = dmgModeEffect(s, kStage);
        ASSERT_TRUE(effect.has_value()) << "parts " << bits;
        EXPECT_EQ(effect->kind, retropp::ScreenSpaceEffectKind::Custom);
        EXPECT_EQ(effect->customShader, kStage);
        EXPECT_EQ(effect->tintOn, 1.0f) << "parts " << bits;
        EXPECT_EQ(effect->ghostLightening, kDmgGhostLightening) << "parts " << bits;
        EXPECT_EQ(effect->ghostDarkening, kDmgGhostDarkening) << "parts " << bits;
        EXPECT_EQ(effect->gridStrength, kDmgGridStrength) << "parts " << bits;
        EXPECT_EQ(effect->shadowStrength, kDmgShadowStrength) << "parts " << bits;
        EXPECT_EQ(effect->lightFalloff, kDmgLightFalloff) << "parts " << bits;
        EXPECT_EQ(effect->lightGrain, kDmgLightGrain) << "parts " << bits;
        EXPECT_EQ(kirpich::dmgPartsSelected(s), DmgParts{}) << "every part reads on";
        EXPECT_EQ(s.dmg.custom, parts(bits)) << "the custom parts are kept";
        EXPECT_FALSE(kirpich::dmgPartsLocked(s));
    }
}

// (3) CUSTOM carries the stage, and each part's parameters are its custom switch: the tint 1 or 0, the
// ghosting's two shares, the grid, the shadow, and the texture's falloff and grain at their strengths
// or 0. Turning one part off zeroes its own parameters and no other.
TEST(DmgMode, CustomCarriesTheStageWithEachPartAsItsSwitch) {
    using namespace kirpich::render;
    for (unsigned bits = 0; bits < 32; ++bits) {
        const DmgParts custom = parts(bits);
        const Settings s      = look(DmgEnabled::CUSTOM, custom);
        const auto     effect = dmgModeEffect(s, kStage);
        ASSERT_TRUE(effect.has_value()) << "parts " << bits;
        EXPECT_EQ(effect->tintOn, custom.tint ? 1.0f : 0.0f) << "parts " << bits;
        EXPECT_EQ(effect->ghostLightening, custom.ghost ? kDmgGhostLightening : 0.0f) << "parts " << bits;
        EXPECT_EQ(effect->ghostDarkening, custom.ghost ? kDmgGhostDarkening : 0.0f) << "parts " << bits;
        EXPECT_EQ(effect->gridStrength, custom.grid ? kDmgGridStrength : 0.0f) << "parts " << bits;
        EXPECT_EQ(effect->shadowStrength, custom.shadow ? kDmgShadowStrength : 0.0f) << "parts " << bits;
        EXPECT_EQ(effect->lightFalloff, custom.texture ? kDmgLightFalloff : 0.0f) << "parts " << bits;
        EXPECT_EQ(effect->lightGrain, custom.texture ? kDmgLightGrain : 0.0f) << "parts " << bits;
        EXPECT_EQ(kirpich::dmgPartsSelected(s), custom);
        EXPECT_EQ(kirpich::dmgPartsDrawn(s), custom);
    }
    EXPECT_GT(kDmgGhostLightening, 0.0f) << "on must draw something";
    EXPECT_GT(kDmgGhostDarkening, 0.0f) << "on must draw something";
    EXPECT_GT(kDmgGridStrength, 0.0f) << "on must draw something";
    EXPECT_GT(kDmgShadowStrength, 0.0f) << "on must draw something";
    EXPECT_GT(kDmgLightFalloff, 0.0f) << "on must draw something";
    EXPECT_GT(kDmgLightGrain, 0.0f) << "on must draw something";
    EXPECT_LT(kDmgGhostDarkening, kDmgGhostLightening) << "the crystal darkens quickly";
}

// (3c) The grid, the shadow and the texture are each a part of its own. With every part on, turning
// the grid off zeroes the grid and nothing else, turning the shadow off zeroes the shadow and nothing
// else, and turning the texture off zeroes its falloff and its grain and nothing else. The shadow and
// the texture are on by default.
TEST(DmgMode, TheGridTheShadowAndTheTextureArePartsOfTheirOwn) {
    EXPECT_TRUE(DmgParts{}.shadow);
    EXPECT_TRUE(DmgParts{}.texture);

    // The stage's parameters, field by field: the effect type has no equality of its own.
    const auto expectSame = [](const retropp::ScreenSpaceEffect& got,
                               const retropp::ScreenSpaceEffect& want, const char* what) {
        EXPECT_EQ(got.tintOn, want.tintOn) << what;
        EXPECT_EQ(got.ghostLightening, want.ghostLightening) << what;
        EXPECT_EQ(got.ghostDarkening, want.ghostDarkening) << what;
        EXPECT_EQ(got.gridStrength, want.gridStrength) << what;
        EXPECT_EQ(got.contrast, want.contrast) << what;
        EXPECT_EQ(got.shadowStrength, want.shadowStrength) << what;
        EXPECT_EQ(got.lightFalloff, want.lightFalloff) << what;
        EXPECT_EQ(got.lightGrain, want.lightGrain) << what;
        EXPECT_EQ(got.tintDarkest, want.tintDarkest) << what;
        EXPECT_EQ(got.tintDark, want.tintDark) << what;
        EXPECT_EQ(got.tintLight, want.tintLight) << what;
        EXPECT_EQ(got.tintLightest, want.tintLightest) << what;
    };

    const auto every = dmgModeEffect(look(DmgEnabled::CUSTOM, DmgParts{}), kStage);
    ASSERT_TRUE(every.has_value());

    const auto noGrid = dmgModeEffect(look(DmgEnabled::CUSTOM, {.grid = false}), kStage);
    ASSERT_TRUE(noGrid.has_value());
    retropp::ScreenSpaceEffect expected = *every;
    expected.gridStrength = 0.0f;
    expectSame(*noGrid, expected, "the grid off takes the grid, and nothing else");

    const auto noShadow = dmgModeEffect(look(DmgEnabled::CUSTOM, {.shadow = false}), kStage);
    ASSERT_TRUE(noShadow.has_value());
    expected                = *every;
    expected.shadowStrength = 0.0f;
    expectSame(*noShadow, expected, "the shadow off takes the shadow, and nothing else");

    const auto noTexture = dmgModeEffect(look(DmgEnabled::CUSTOM, {.texture = false}), kStage);
    ASSERT_TRUE(noTexture.has_value());
    expected              = *every;
    expected.lightFalloff = 0.0f;
    expected.lightGrain   = 0.0f;
    expectSame(*noTexture, expected, "the texture off takes its falloff and grain, and nothing else");
}

// (3b) The contrast wheel: the shader's contrast is 0 at the middle, the reach toward the lightest tone
// at 0 and toward the darkest at 10, in even steps, and a setting past the top reads as the top. The
// effect carries it at ALL and CUSTOM alike.
TEST(DmgMode, TheContrastWheelSetsTheStagesContrast) {
    using kirpich::render::dmgContrastShift;
    using kirpich::render::kDmgContrastReach;
    EXPECT_EQ(dmgContrastShift(kirpich::kDmgContrastNeutral), 0.0f);
    EXPECT_FLOAT_EQ(dmgContrastShift(kirpich::kDmgContrastMin), -kDmgContrastReach);
    EXPECT_FLOAT_EQ(dmgContrastShift(kirpich::kDmgContrastMax), kDmgContrastReach);
    for (int c = kirpich::kDmgContrastMin; c < kirpich::kDmgContrastMax; ++c) {
        EXPECT_FLOAT_EQ(dmgContrastShift(static_cast<std::uint8_t>(c + 1)) -
                            dmgContrastShift(static_cast<std::uint8_t>(c)),
                        kDmgContrastReach / 5.0f)
            << "step " << c;
    }
    EXPECT_FLOAT_EQ(dmgContrastShift(200), kDmgContrastReach) << "past the top reads as the top";
    EXPECT_GT(kDmgContrastReach, 0.0f);
    EXPECT_LE(kDmgContrastReach, 1.0f);

    for (const DmgEnabled enabled : {DmgEnabled::ALL, DmgEnabled::CUSTOM}) {
        for (std::uint8_t c = kirpich::kDmgContrastMin; c <= kirpich::kDmgContrastMax; ++c) {
            Settings s = look(enabled, {.tint = false});
            s.dmg.contrast = c;
            const auto effect = dmgModeEffect(s, kStage);
            ASSERT_TRUE(effect.has_value());
            EXPECT_EQ(effect->contrast, dmgContrastShift(c)) << "contrast " << +c;
        }
    }
}

// (4) A stored selection byte reads as its value, and a byte this build does not name reads as OFF.
TEST(DmgMode, AStoredSelectionReadsAsItsValue) {
    EXPECT_EQ(kirpich::dmgEnabledOf(0), DmgEnabled::OFF);
    EXPECT_EQ(kirpich::dmgEnabledOf(1), DmgEnabled::ALL);
    EXPECT_EQ(kirpich::dmgEnabledOf(2), DmgEnabled::CUSTOM);
    for (int byte = 3; byte < 256; ++byte) {
        EXPECT_EQ(kirpich::dmgEnabledOf(static_cast<std::uint8_t>(byte)), DmgEnabled::OFF) << byte;
    }
    EXPECT_EQ(kirpich::kDmgEnabledCount, 3u);
}

// (5) The tint's four greens are the catalog's handheld green, each channel out of 255 and fully
// opaque - so the shader and the Palette screen agree on what that green is.
TEST(DmgMode, TheTintIsTheHandheldsGreen) {
    const auto& ramp = kirpich::render::kDmgGreenRamp;
    EXPECT_EQ(ramp.lightest, (retropp::Rgba8{.r = 155, .g = 188, .b = 15, .a = 255}));
    EXPECT_EQ(&ramp, &kirpich::render::kShadeRamps[kirpich::render::kDmgGreenRampIndex]);

    const auto asColor = [](retropp::Rgba8 c) {
        return retropp::Vec4{.x = c.r / 255.0f, .y = c.g / 255.0f, .z = c.b / 255.0f, .w = 1.0f};
    };

    for (const bool tint : {false, true}) {
        const auto effect =
            dmgModeEffect(look(DmgEnabled::CUSTOM, {.tint = tint, .ghost = true, .grid = true}), kStage);
        ASSERT_TRUE(effect.has_value());
        EXPECT_EQ(effect->tintDarkest, asColor(ramp.darkest)) << "tint " << tint;
        EXPECT_EQ(effect->tintDark, asColor(ramp.dark)) << "tint " << tint;
        EXPECT_EQ(effect->tintLight, asColor(ramp.light)) << "tint " << tint;
        EXPECT_EQ(effect->tintLightest, asColor(ramp.lightest)) << "tint " << tint;
    }
}

// (6) The renderer evaluates on the output grid only while the look draws a part that reads inside a
// Game Boy pixel - ALL, or CUSTOM with the grid or the texture on - and on the viewport grid, the
// engine's default, otherwise.
TEST(DmgMode, TheRendererEvaluatesOnTheOutputGridOnlyWhileTheGridOrTheTextureIsDrawn) {
    for (const DmgEnabled enabled : {DmgEnabled::OFF, DmgEnabled::ALL, DmgEnabled::CUSTOM}) {
        for (const bool grid : {false, true}) {
            for (const bool texture : {false, true}) {
                const Settings s =
                    look(enabled, {.tint = true, .ghost = true, .grid = grid, .texture = texture});
                const bool inside =
                    enabled == DmgEnabled::ALL || (enabled == DmgEnabled::CUSTOM && (grid || texture));
                const int e = static_cast<int>(enabled);
                EXPECT_EQ(kirpich::render::dmgDrawsInsidePixels(s), inside)
                    << "enabled " << e << " grid " << grid << " texture " << texture;
                EXPECT_EQ(kirpich::render::evaluationGridFor(s),
                          inside ? retropp::EvaluationGrid::Output : retropp::EvaluationGrid::Viewport)
                    << "enabled " << e << " grid " << grid << " texture " << texture;
            }
        }
    }
}

// (7) While the tint is drawn - ALL, or CUSTOM with the tint on - the palette is locked to the
// handheld's green: the frame draws through it whatever ramp or custom palette was chosen, and the
// choice is kept underneath. With the tint not drawn the frame draws through the player's choice.
TEST(DmgMode, TheTintLocksThePaletteToTheHandheldsGreen) {
    constexpr std::uint8_t kChosenRamp = 7;
    for (const bool customPalette : {false, true}) {
        for (const DmgEnabled enabled : {DmgEnabled::OFF, DmgEnabled::ALL, DmgEnabled::CUSTOM}) {
            for (const bool tint : {false, true}) {
                Settings s{.shadeRamp = kChosenRamp, .customPalette = customPalette};
                s.dmg = DmgMode{.enabled = enabled, .custom = {.tint = tint}};
                const bool locked =
                    enabled == DmgEnabled::ALL || (enabled == DmgEnabled::CUSTOM && tint);
                const std::uint8_t chosen =
                    customPalette ? kirpich::render::kCustomRamp : kChosenRamp;

                EXPECT_EQ(kirpich::paletteLocked(s), locked);
                EXPECT_EQ(kirpich::paletteIndexOf(s),
                          locked ? kirpich::render::kDmgGreenRampIndex : chosen)
                    << "custom " << customPalette << " enabled " << static_cast<int>(enabled)
                    << " tint " << tint;
                EXPECT_EQ(s.shadeRamp, kChosenRamp) << "the chosen ramp is kept";
                EXPECT_EQ(s.customPalette, customPalette) << "the custom choice is kept";
            }
        }
    }
}

// (8) The lock holds a round to the green too, over a palette rotation that would otherwise give the
// round its level's palette.
TEST(DmgMode, TheLockHoldsARoundOverItsRotation) {
    kirpich::systems::GameContext game;
    game.flow.gameState = kirpich::GameState::NORMAL_GAMEPLAY;
    game.flow.level     = 3;
    const kirpich::RotationProgression progression{};

    Settings s{.shadeRamp = 7, .paletteRotation = kirpich::PaletteRotation::HOTTER};
    ASSERT_EQ(kirpich::systems::framePaletteIndex(s, progression, game), kirpich::render::kRotationRamp)
        << "without the look a round follows its rotation";

    s.dmg.enabled = DmgEnabled::ALL;
    EXPECT_EQ(kirpich::systems::framePaletteIndex(s, progression, game),
              kirpich::render::kDmgGreenRampIndex);

    s.dmg = DmgMode{.enabled = DmgEnabled::CUSTOM, .custom = {.tint = false}};
    EXPECT_EQ(kirpich::systems::framePaletteIndex(s, progression, game), kirpich::render::kRotationRamp)
        << "with the tint not drawn the rotation holds";
}


// Under the picture canvas the frame is the picture alone, and the look is a whole-frame effect, as it is on the
// desktop.
TEST(DmgMode, UnderThePictureCanvasTheLookCoversTheFrame) {
    const auto effect = dmgModeEffect(look(DmgEnabled::ALL), kStage);
    ASSERT_TRUE(effect.has_value());
    retropp::FrameDrawState frame;
    kirpich::render::putDmgLook(frame, *effect, {160, 144}, retropp::Canvas::Picture);
    ASSERT_EQ(frame.postEffects.size(), 1u);
    EXPECT_EQ(frame.postEffects.front().customShader, kStage);
    EXPECT_TRUE(frame.regions.empty());
}

// Under the output canvas the look is one region shaped over the picture in force - the Game Boy's and
// two-player play's - that measures its shape, so the stage reads the picture as it does under the
// picture canvas and the room around it, where the buttons are, stays as it is.
TEST(DmgMode, UnderTheOutputCanvasTheLookStaysOnThePicture) {
    const auto effect = dmgModeEffect(look(DmgEnabled::ALL), kStage);
    ASSERT_TRUE(effect.has_value());
    for (const retropp::PixelSize picture : {retropp::PixelSize{160, 144}, retropp::PixelSize{256, 144}}) {
        retropp::FrameDrawState frame;
        kirpich::render::putDmgLook(frame, *effect, picture, retropp::Canvas::Output);
        EXPECT_TRUE(frame.postEffects.empty()) << picture.width;
        ASSERT_EQ(frame.regions.size(), 1u) << picture.width;
        EXPECT_EQ(frame.regions.front().shape,
                  retropp::ShapePoints::rectangle({0.0f, 0.0f}, static_cast<float>(picture.width),
                                                  static_cast<float>(picture.height)))
            << picture.width;
        EXPECT_EQ(frame.regions.front().measure, retropp::RegionMeasure::Shape) << picture.width;
        ASSERT_EQ(frame.regions.front().effects.size(), 1u) << picture.width;
        EXPECT_EQ(frame.regions.front().effects.front().customShader, kStage) << picture.width;
    }
}

}  // namespace
