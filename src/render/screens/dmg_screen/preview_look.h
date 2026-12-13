#pragma once

// The DMG look over the DMG screen's preview, as regions: one region keyed `dmg-preview-look` over
// the preview band (kBandLeft to kBandRight, kBandTop to kBandBottom, layout.h beside this file),
// holding the effect the frame would carry (dmgModeEffect, src/render/dmg_mode.h) at Below scope - so
// the walls, the pieces and the sliding piece under the rectangle take the look together, and what
// lies outside it is drawn plain. Nothing while the look is OFF, so the preview is the plain picture.
//
// It belongs on the content layer's regions: at Below scope it reaches the walls beneath that layer.

#include <retropp/draw_state.h>  // PostProcessStageId

#include "render/types.h"
#include "state/settings.h"

namespace kirpich::render {

// The look for the settings `s`, with `stage` the look's registered stage (registerDmgModeStage).
[[nodiscard]] Regions PreviewLook(const kirpich::Settings& s, retropp::PostProcessStageId stage);

}  // namespace kirpich::render
