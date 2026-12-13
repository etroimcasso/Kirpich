// The DMG look's settings-to-effect derivations - behavioral tests over src/render/dmg_mode.h.
//
// Device-free: no renderer, no stage registration. The stage id is a plain value cast from an
// integer, since dmgModeEffect only carries it through. What the shader draws is judged by eye; what
// is pinned here is what the frame is told to draw.

#include <gtest/gtest.h>

#include <optional>

#include <retropp/draw_state.h>
#include <retropp/geometry.h>
#include <retropp/output.h>

#include "render/dmg_mode.h"
#include "state/settings.h"

namespace {

using kirpich::DmgMode;
using kirpich::Settings;
using kirpich::render::dmgModeEffect;

constexpr auto kStage = static_cast<retropp::PostProcessStageId>(7);

// Every combination of the three parts, for the mode's switch to be held against.
DmgMode parts(unsigned bits, bool on) {
    return {.on = on, .tint = (bits & 1u) != 0, .ghost = (bits & 2u) != 0, .grid = (bits & 4u) != 0};
}

// (1) Off is off: whatever the three parts say, the frame carries no stage while the mode's switch is
// off.
TEST(DmgMode, OffCarriesNoEffectWhateverThePartsSay) {
    for (unsigned bits = 0; bits < 8; ++bits) {
        const Settings s{.dmg = parts(bits, false)};
        EXPECT_FALSE(dmgModeEffect(s, kStage).has_value()) << "parts " << bits;
    }
}

// (2) On, the frame carries the stage, and each part's parameter is its switch: the tint 1 or 0, the
// ghosting and the grid at their strengths or 0. Turning one part off zeroes its own parameter and no
// other.
TEST(DmgMode, OnCarriesTheStageWithEachPartAsItsSwitch) {
    const std::optional<retropp::ScreenSpaceEffect> all =
        dmgModeEffect(Settings{.dmg = parts(7, true)}, kStage);
    ASSERT_TRUE(all.has_value());
    EXPECT_EQ(all->kind, retropp::ScreenSpaceEffectKind::Custom);
    EXPECT_EQ(all->customShader, kStage);
    EXPECT_EQ(all->tintOn, 1.0f);
    EXPECT_EQ(all->ghostPersistence, kirpich::render::kDmgGhostPersistence);
    EXPECT_EQ(all->gridStrength, kirpich::render::kDmgGridStrength);

    const auto noTint =
        dmgModeEffect(Settings{.dmg = {.on = true, .tint = false, .ghost = true, .grid = true}}, kStage);
    ASSERT_TRUE(noTint.has_value());
    EXPECT_EQ(noTint->tintOn, 0.0f);
    EXPECT_EQ(noTint->ghostPersistence, kirpich::render::kDmgGhostPersistence);
    EXPECT_EQ(noTint->gridStrength, kirpich::render::kDmgGridStrength);

    const auto noGhost =
        dmgModeEffect(Settings{.dmg = {.on = true, .tint = true, .ghost = false, .grid = true}}, kStage);
    ASSERT_TRUE(noGhost.has_value());
    EXPECT_EQ(noGhost->tintOn, 1.0f);
    EXPECT_EQ(noGhost->ghostPersistence, 0.0f);
    EXPECT_EQ(noGhost->gridStrength, kirpich::render::kDmgGridStrength);

    const auto noGrid =
        dmgModeEffect(Settings{.dmg = {.on = true, .tint = true, .ghost = true, .grid = false}}, kStage);
    ASSERT_TRUE(noGrid.has_value());
    EXPECT_EQ(noGrid->tintOn, 1.0f);
    EXPECT_EQ(noGrid->ghostPersistence, kirpich::render::kDmgGhostPersistence);
    EXPECT_EQ(noGrid->gridStrength, 0.0f);

    EXPECT_GT(kirpich::render::kDmgGhostPersistence, 0.0f) << "on must draw something";
    EXPECT_GT(kirpich::render::kDmgGridStrength, 0.0f) << "on must draw something";
}

// (3) The tint's four greens are the catalog's handheld green, each channel out of 255 and fully
// opaque - so the shader and the Palette screen agree on what that green is.
TEST(DmgMode, TheTintIsTheHandheldsGreen) {
    const auto& ramp = kirpich::render::kDmgGreenRamp;
    EXPECT_EQ(ramp.lightest, (retropp::Rgba8{.r = 155, .g = 188, .b = 15, .a = 255}));

    const auto asColor = [](retropp::Rgba8 c) {
        return retropp::Vec4{.x = c.r / 255.0f, .y = c.g / 255.0f, .z = c.b / 255.0f, .w = 1.0f};
    };

    for (const bool tint : {false, true}) {
        const auto effect = dmgModeEffect(
            Settings{.dmg = {.on = true, .tint = tint, .ghost = true, .grid = true}}, kStage);
        ASSERT_TRUE(effect.has_value());
        EXPECT_EQ(effect->tintDarkest, asColor(ramp.darkest)) << "tint " << tint;
        EXPECT_EQ(effect->tintDark, asColor(ramp.dark)) << "tint " << tint;
        EXPECT_EQ(effect->tintLight, asColor(ramp.light)) << "tint " << tint;
        EXPECT_EQ(effect->tintLightest, asColor(ramp.lightest)) << "tint " << tint;
    }
}

// (4) The renderer evaluates on the output grid only while the mode draws its dot grid - the mode on
// and the grid part on - and on the viewport grid, the engine's default, otherwise.
TEST(DmgMode, TheRendererEvaluatesOnTheOutputGridOnlyWhileTheGridIsShown) {
    for (const bool on : {false, true}) {
        for (const bool grid : {false, true}) {
            const Settings s{.dmg = {.on = on, .tint = true, .ghost = true, .grid = grid}};
            const bool shown = on && grid;
            EXPECT_EQ(kirpich::render::dmgGridShown(s), shown) << "on " << on << " grid " << grid;
            EXPECT_EQ(kirpich::render::evaluationGridFor(s),
                      shown ? retropp::EvaluationGrid::Output : retropp::EvaluationGrid::Viewport)
                << "on " << on << " grid " << grid;
        }
    }
}

}  // namespace
