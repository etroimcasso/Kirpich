#include "render/dmg_mode.h"

#include <retropp/geometry.h>  // Vec4
#include <retropp/renderer.h>

namespace kirpich::render {

namespace {

// A ramp color as the shader takes it: each channel out of 255, fully opaque.
constexpr retropp::Vec4 shaderColor(retropp::Rgba8 c) noexcept {
    return {.x = static_cast<float>(c.r) / 255.0f,
            .y = static_cast<float>(c.g) / 255.0f,
            .z = static_cast<float>(c.b) / 255.0f,
            .w = 1.0f};
}

}  // namespace

retropp::PostProcessStageId registerDmgModeStage(retropp::Renderer& renderer) {
    return renderer.registerPostProcessStage("shaders/dmg_mode.frag.hlsl");
}

std::optional<retropp::ScreenSpaceEffect> dmgModeEffect(const kirpich::Settings& s,
                                                        retropp::PostProcessStageId stage) {
    if (s.dmg.enabled == kirpich::DmgEnabled::OFF) return std::nullopt;
    const kirpich::DmgParts parts = kirpich::dmgPartsDrawn(s);
    return retropp::ScreenSpaceEffect{
        .kind             = retropp::ScreenSpaceEffectKind::Custom,
        .customShader     = stage,
        .tintOn           = parts.tint ? 1.0f : 0.0f,
        .ghostPersistence = parts.ghost ? kDmgGhostPersistence : 0.0f,
        .gridStrength     = parts.grid ? kDmgGridStrength : 0.0f,
        .contrast         = dmgContrastShift(s.dmg.contrast),
        .tintDarkest      = shaderColor(kDmgGreenRamp.darkest),
        .tintDark         = shaderColor(kDmgGreenRamp.dark),
        .tintLight        = shaderColor(kDmgGreenRamp.light),
        .tintLightest     = shaderColor(kDmgGreenRamp.lightest),
    };
}

}  // namespace kirpich::render
