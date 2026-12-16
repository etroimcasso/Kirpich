#pragma once

// The icon editor, as the layers it is.
//
// The backdrop (`icon-editor-backdrop`, depth 0) is under one of three pictures:
//
//   drawing     The canvas (Canvas, `icon-canvas`), its pixel grid while that is on (PixelGrid, `icon-grid`),
//               and over them the content (`icon-editor`): the heading
//               `user icon` with an asterisk after it while the canvas is not saved, the sidebar (Sidebar),
//               and the one cursor that shows where the buttons act - the canvas's (CanvasCursor) while the
//               canvas has the focus, the sidebar's brackets (SidebarMarker) while it does.
//   the menu    The same heading on the edit profile menu's line (`icon-editor-menu`), over `save`, `revert`
//               and `exit`, with the cursor before the row it is on. A row with nothing to do is dimmed
//               (iconMenuRowCanAct).
//   a question  The shared YesNoQuestion (`icon-editor-question`), titled with the row that raised it: `your
//               icon is` / `not saved`.
//
// Everything draws through the palette `ramp` but the canvas, its cursor and the colored parts of the sidebar's
// icons, which are in the canvas's own (TileAtlas::preview). Laid out in pixels by layout.h beside this file.

#include <cstdint>

#include <kirpich/game_state.h>

#include "render/screens/icon_editor/icon_editor_state.h"
#include "render/tile_atlas.h"
#include "render/types.h"

namespace kirpich::render {

// Whether `state` is the one that draws through IconEditorScreen: ICON_EDITOR.
[[nodiscard]] bool iconEditorShown(kirpich::GameState state) noexcept;

// The screen for the editor's state `ui`; `blinkOn` is the shared cursor's blink.
[[nodiscard]] Layers IconEditorScreen(const kirpich::IconEditorState& ui, bool blinkOn,
                                      const TileAtlas& atlas, std::uint8_t ramp);

}  // namespace kirpich::render
