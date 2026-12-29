#pragma once

// The DMG look: the original handheld's LCD drawn over the whole picture, as one custom post-process
// stage (src/shaders/dmg_mode.frag.hlsl). Five parts, each switched by its own setting (DmgMode in
// src/state/settings.h):
//
//   - the tint maps every color onto the handheld's four greens by brightness;
//   - the ghosting blends each frame with what the panel showed on the one before, darkening quickly and
//     lightening slowly, so anything that moves leaves a fading trail;
//   - the grid lightens the gaps between the Game Boy's pixels toward the panel's backing where the
//     pixel is dark, the dot matrix of the panel;
//   - the shadow gives each pixel its faint shadow a pixel down and to the right;
//   - the texture is the room's light over a panel with no backlight: brighter toward the top-left,
//     dimmer toward the bottom-right, with the backing's fixed grain, one value per composed pixel.
//
// The look's selection governs all five (DmgEnabled, src/state/settings.h): OFF, the frame carries no
// stage at all; ALL, it carries the stage with every part on; CUSTOM, with each part as the player has
// switched it (dmgPartsDrawn).
//
// The grid and the texture's grain need the renderer's Output evaluation grid, because only there does a
// stage see where its fragment falls inside a Game Boy pixel; on the default Viewport grid every
// fragment is a pixel's center. evaluationGridFor says which grid the settings want. The Output grid
// has a cost beyond the look itself: while it is set, the ghost piece's silhouette and every ColorFill
// region (the color swatches on the palette screens) resolve per output pixel rather than per Game Boy
// pixel, so their edges come out smooth rather than stepped. That holds only while the grid or the
// texture is drawn.

#include <cstdint>
#include <optional>

#include <retropp/draw_state.h>  // FrameDrawState, PostProcessStageId, ScreenSpaceEffect
#include <retropp/geometry.h>    // PixelSize
#include <retropp/output.h>      // Canvas, EvaluationGrid

#include "render/palettes.h"  // kShadeRamps, ShadeRamp
#include "state/settings.h"   // Settings, DmgMode

namespace retropp {
class Renderer;
}

namespace kirpich::render {

// What each part is when it is on; the settings say which parts are drawn, these say how strong.
// The ghosting keeps two shares of the panel's last picture, each per tick of game time - much where a
// pixel is lightening, little where it is darkening, the liquid crystal's own asymmetry. The grid is how far a dark pixel's gaps lighten
// toward the backing. The shadow is how dark the pixel a pixel up and to the left casts. The texture's
// light is how far the lit corner is biased light and the far corner dark, and its grain how strong
// the backing's grain is.
inline constexpr float kDmgGhostLightening = 0.8f;
inline constexpr float kDmgGhostDarkening  = 0.3f;
inline constexpr float kDmgGridStrength    = 0.35f;
inline constexpr float kDmgShadowStrength  = 0.25f;
inline constexpr float kDmgLightFalloff    = 0.15f;
inline constexpr float kDmgLightGrain      = 0.15f;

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

// Whether the look draws a part that reads inside a Game Boy pixel - the dot grid, or the texture with
// its grain (dmgPartsDrawn, src/state/settings.h). Those are the parts that change how the renderer
// evaluates (evaluationGridFor).
[[nodiscard]] constexpr bool dmgDrawsInsidePixels(const kirpich::Settings& s) noexcept {
    const kirpich::DmgParts parts = kirpich::dmgPartsDrawn(s);
    return parts.grid || parts.texture;
}

// The grid the renderer evaluates on: the output grid while the look draws its dot grid or its texture,
// so a stage sees the position inside a Game Boy pixel; the viewport grid otherwise, which is the
// engine's default and draws every edge snapped to the Game Boy's pixels.
[[nodiscard]] constexpr retropp::EvaluationGrid evaluationGridFor(const kirpich::Settings& s) noexcept {
    return dmgDrawsInsidePixels(s) ? retropp::EvaluationGrid::Output : retropp::EvaluationGrid::Viewport;
}

// The stage, registered once at startup. The path is spelled in this call's body and nowhere else,
// because the build reads it out of the call. Throws std::runtime_error if the build did not compile
// the shader (the registration was not seen by the scan).
[[nodiscard]] retropp::PostProcessStageId registerDmgModeStage(retropp::Renderer& renderer);

// The effect the frame carries while the look is ALL or CUSTOM - the stage with each part's parameters
// set from dmgPartsDrawn and its contrast from the wheel (dmgContrastShift) - and nothing while it is
// OFF. Pure: the same settings give the same effect.
[[nodiscard]] std::optional<retropp::ScreenSpaceEffect> dmgModeEffect(
    const kirpich::Settings& s, retropp::PostProcessStageId stage);

// Puts the look into `frame`, after the frame has been placed in the picture (placeInPicture,
// render/picture.h), which would otherwise move it with the screen. Under Canvas::Picture, where the
// frame is the picture alone, the look is a whole-frame effect. Under Canvas::Output, where the frame
// covers the whole screen, the look goes in one frame region shaped over the picture - its corner at
// {0, 0}, its size `picture` - that measures its shape, so the stage reads the picture's coordinates
// and size as it does under Canvas::Picture, and the screen around the picture, and the buttons drawn
// there, stay as they are.
void putDmgLook(retropp::FrameDrawState& frame, const retropp::ScreenSpaceEffect& look,
                retropp::PixelSize picture, retropp::Canvas canvas);

}  // namespace kirpich::render
