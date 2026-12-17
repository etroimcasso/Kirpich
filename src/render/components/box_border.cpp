#include "render/components/box_border.h"

#include <string>

namespace kirpich::render {

namespace {

[[nodiscard]] retropp::Region bar(std::string_view keyStem, std::string_view side, float x, float y,
                                  float w, float h, retropp::Rgba8 color) {
    return retropp::Region{
        .key   = retropp::ObjectKey{std::string{keyStem} + std::string{side}},
        .shape = retropp::ShapePoints::rectangle(retropp::Point{x, y}, w, h),
        .effects =
            {
                retropp::ScreenSpaceEffect{.kind = retropp::ScreenSpaceEffectKind::ColorFill,
                                           .fill = color},
            },
    };
}

}  // namespace

Regions BoxBorder(std::string_view keyStem, float x, float y, float w, float h, float thickness,
                  retropp::Rgba8 color) {
    const float sideY = y + thickness;
    const float sideH = h - 2 * thickness;
    return {
        bar(keyStem, "-top", x, y, w, thickness, color),
        bar(keyStem, "-bottom", x, y + h - thickness, w, thickness, color),
        bar(keyStem, "-left", x, sideY, thickness, sideH, color),
        bar(keyStem, "-right", x + w - thickness, sideY, thickness, sideH, color),
    };
}

}  // namespace kirpich::render
