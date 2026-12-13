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
    if (!s.dmg.on) return std::nullopt;
    return retropp::ScreenSpaceEffect{
        .kind             = retropp::ScreenSpaceEffectKind::Custom,
        .customShader     = stage,
        .tintOn           = s.dmg.tint ? 1.0f : 0.0f,
        .ghostPersistence = s.dmg.ghost ? kDmgGhostPersistence : 0.0f,
        .gridStrength     = s.dmg.grid ? kDmgGridStrength : 0.0f,
        .tintDarkest      = shaderColor(kDmgGreenRamp.darkest),
        .tintDark         = shaderColor(kDmgGreenRamp.dark),
        .tintLight        = shaderColor(kDmgGreenRamp.light),
        .tintLightest     = shaderColor(kDmgGreenRamp.lightest),
    };
}

}  // namespace kirpich::render
