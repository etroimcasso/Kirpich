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
        .kind            = retropp::ScreenSpaceEffectKind::Custom,
        .customShader    = stage,
        .tintOn          = parts.tint ? 1.0f : 0.0f,
        .ghostLightening = parts.ghost ? kDmgGhostLightening : 0.0f,
        .ghostDarkening  = parts.ghost ? kDmgGhostDarkening : 0.0f,
        .gridStrength    = parts.grid ? kDmgGridStrength : 0.0f,
        .contrast        = dmgContrastShift(s.dmg.contrast),
        .shadowStrength  = parts.shadow ? kDmgShadowStrength : 0.0f,
        .lightFalloff    = parts.texture ? kDmgLightFalloff : 0.0f,
        .lightGrain      = parts.texture ? kDmgLightGrain : 0.0f,
        .tintDarkest     = shaderColor(kDmgGreenRamp.darkest),
        .tintDark        = shaderColor(kDmgGreenRamp.dark),
        .tintLight       = shaderColor(kDmgGreenRamp.light),
        .tintLightest    = shaderColor(kDmgGreenRamp.lightest),
    };
}

void putDmgLook(retropp::FrameDrawState& frame, const retropp::ScreenSpaceEffect& look,
                retropp::PixelSize picture, retropp::Canvas canvas) {
    if (canvas == retropp::Canvas::Picture) {
        frame.postEffects.push_back(look);
        return;
    }
    frame.regions.push_back(retropp::Region{
        .key     = "dmg-look",
        .shape   = retropp::ShapePoints::rectangle({0.0f, 0.0f}, static_cast<float>(picture.width),
                                                   static_cast<float>(picture.height)),
        .effects = {look},
        .measure = retropp::RegionMeasure::Shape,
    });
}

}  // namespace kirpich::render
