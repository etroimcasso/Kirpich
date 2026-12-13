#pragma once

// The DMG look: the original handheld's LCD drawn over the whole picture, as one custom post-process
// stage (src/shaders/dmg_mode.frag.hlsl). Three parts, each switched by its own setting (DmgMode in
// src/state/settings.h):
//
//   - the tint maps every color onto the handheld's four greens by brightness;
//   - the ghosting blends each frame with what the panel showed the tick before, so anything that moves
//     leaves a fading trail;
//   - the grid darkens the gaps between the Game Boy's pixels, the dot matrix of the panel.
//
// The look's selection governs all three (DmgEnabled, src/state/settings.h): OFF, the frame carries no
// stage at all; ALL, it carries the stage with every part on; CUSTOM, with each part as the player has
// switched it (dmgPartsDrawn).
//
// The grid needs the renderer's Output evaluation grid, because only there does a stage see where its
// fragment falls inside a Game Boy pixel; on the default Viewport grid every fragment is a pixel's
// center. evaluationGridFor says which grid the settings want. The Output grid has a cost beyond the
// grid itself: while it is set, the ghost piece's silhouette and every ColorFill region (the color
// swatches on the palette screens) resolve per output pixel rather than per Game Boy pixel, so their
// edges come out smooth rather than stepped. That holds only while the grid is shown.

#include <cstdint>
#include <optional>

#include <retropp/draw_state.h>  // PostProcessStageId, ScreenSpaceEffect
#include <retropp/output.h>      // EvaluationGrid

#include "render/palettes.h"  // kShadeRamps, ShadeRamp
#include "state/settings.h"   // Settings, DmgMode

namespace retropp {
class Renderer;
}

namespace kirpich::render {

// How much of last tick's picture a ghosted frame carries, and how dark the gaps of the grid are drawn.
// Both are the look's, not the player's: the settings switch a part on and off, these say what on is.
inline constexpr float kDmgGhostPersistence = 0.8f;
inline constexpr float kDmgGridStrength     = 0.35f;

// How far the contrast wheel moves the picture at either end of its range: at 0 the picture is this
// share of the way to its lightest tone, at 10 this share of the way to its darkest. The setting picks
// a step on the wheel; this says how far the wheel turns.
inline constexpr float kDmgContrastReach = 0.6f;

// The shader's contrast for a setting on the wheel: 0 at kDmgContrastNeutral, -kDmgContrastReach at the
// bottom, kDmgContrastReach at the top, in even steps between.
[[nodiscard]] constexpr float dmgContrastShift(std::uint8_t contrast) noexcept {
    return (static_cast<float>(kirpich::clampDmgContrast(contrast)) -
            static_cast<float>(kirpich::kDmgContrastNeutral)) /
           static_cast<float>(kirpich::kDmgContrastMax - kirpich::kDmgContrastNeutral) *
           kDmgContrastReach;
}

// The green the tint maps onto: the catalog's own, so the shader and the Palette screen agree on what
// the handheld's green is. Pinned to its lightest shade so a reordered catalog is caught here.
inline constexpr const ShadeRamp& kDmgGreenRamp = kShadeRamps[kDmgGreenRampIndex];
static_assert(kDmgGreenRamp.lightest == retropp::Rgba8{.r = 155, .g = 188, .b = 15, .a = 255},
              "kDmgGreenRamp must be the handheld's green, the catalog's second ramp");

// Whether the look draws the dot grid (dmgPartsDrawn, src/state/settings.h). The grid is the one part
// that changes how the renderer evaluates (evaluationGridFor), so it is asked for by name.
[[nodiscard]] constexpr bool dmgGridShown(const kirpich::Settings& s) noexcept {
    return kirpich::dmgPartsDrawn(s).grid;
}

// The grid the renderer evaluates on: the output grid while the mode draws its dot grid, so a stage
// sees the position inside a Game Boy pixel; the viewport grid otherwise, which is the engine's default
// and draws every edge snapped to the Game Boy's pixels.
[[nodiscard]] constexpr retropp::EvaluationGrid evaluationGridFor(const kirpich::Settings& s) noexcept {
    return dmgGridShown(s) ? retropp::EvaluationGrid::Output : retropp::EvaluationGrid::Viewport;
}

// The stage, registered once at startup. The path is spelled in this call's body and nowhere else,
// because the build reads it out of the call. Throws std::runtime_error if the build did not compile
// the shader (the registration was not seen by the scan).
[[nodiscard]] retropp::PostProcessStageId registerDmgModeStage(retropp::Renderer& renderer);

// The effect the frame carries while the look is ALL or CUSTOM - the stage with each part's parameter
// set from dmgPartsDrawn and its contrast from the wheel (dmgContrastShift) - and nothing while it is
// OFF. Pure: the same settings give the same effect.
[[nodiscard]] std::optional<retropp::ScreenSpaceEffect> dmgModeEffect(
    const kirpich::Settings& s, retropp::PostProcessStageId stage);

}  // namespace kirpich::render
