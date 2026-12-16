#pragma once

// The buttons on the icon editor's heading line, which the mouse clicks: the menu's at the left, and an arrow for a
// step back and one for a step forward over the sidebar. The open menu has a back arrow where the menu's was.

#include <cstdint>

#include "render/screens/icon_editor/icon_editor_state.h"
#include "render/tile_atlas.h"
#include "render/types.h"

namespace kirpich::render {

// The three as one sprite each, `icon-button-menu`, `icon-button-undo` and `icon-button-redo`. The menu's is drawn
// only while the mouse is over the picture, since nothing else can press it. The arrows are always drawn, and say
// whether there is a step that way: in ink while there is and dim while there is not (iconMenuRowCanAct).
[[nodiscard]] Sprites HeaderButtons(const kirpich::IconEditorState& ui, const TileAtlas& atlas,
                                    std::uint8_t ramp);

// The open menu's back arrow, `icon-button-back`, in the menu button's own place, so the spot that opened the menu
// closes it. Drawn only while the mouse is over the picture, as that button is.
[[nodiscard]] Sprites BackButton(const kirpich::IconEditorState& ui, const TileAtlas& atlas, std::uint8_t ramp);

}  // namespace kirpich::render
