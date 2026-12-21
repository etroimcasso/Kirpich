#include "systems/text_input.h"

#include "render/screens/connect/connect.h"                  // connectFieldFocused
#include "render/screens/palette_editor/palette_editor.h"    // paletteEditorEntering
#include "render/screens/profile/profile.h"                  // profileNaming
#include "render/screens/rotation_editor/rotation_editor.h"  // rotationEditorNaming
#include "systems/high_scores.h"                             // topScoreNaming

namespace kirpich::systems {

bool textFieldFocused(const GameContext& game) noexcept {
    return connectFieldFocused(game) || rotationEditorNaming(game) || profileNaming(game) ||
           paletteEditorEntering(game) || topScoreNaming(game);
}

}  // namespace kirpich::systems
