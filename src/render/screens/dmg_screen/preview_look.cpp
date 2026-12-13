#include "render/screens/dmg_screen/preview_look.h"

#include <optional>

#include "render/dmg_mode.h"  // dmgModeEffect
#include "render/screens/dmg_screen/layout.h"

namespace kirpich::render {

using namespace dmg_screen;

Regions PreviewLook(const kirpich::Settings& s, retropp::PostProcessStageId stage) {
    std::optional<retropp::ScreenSpaceEffect> look = dmgModeEffect(s, stage);
    if (!look) {
        return {};
    }
    look->scope = retropp::ScreenSpaceEffectScope::Below;

    const auto left   = static_cast<float>(kBandLeft);
    const auto right  = static_cast<float>(kBandRight);
    const auto top    = static_cast<float>(kBandTop);
    const auto bottom = static_cast<float>(kBandBottom);
    return {retropp::Region{
        .key   = retropp::ObjectKey{"dmg-preview-look"},
        .shape = retropp::ShapePoints{
            .points = {{left, top}, {right, top}, {right, bottom}, {left, bottom}}},
        .effects = {*look},
    }};
}

}  // namespace kirpich::render
