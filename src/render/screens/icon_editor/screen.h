#pragma once

// The icon editor, as the layers it is.
//
// The backdrop (`icon-editor-backdrop`, depth 0) is under one of four pictures:
//
//   drawing     The canvas (Canvas, `icon-canvas`), its pixel grid while that is on (PixelGrid, `icon-grid`),
//               and over them the content (`icon-editor`): the heading
//               `icon editor` with an asterisk after it while the canvas is not saved, the buttons on
//               either side of it (HeaderButtons), the sidebar (Sidebar),
//               and the one cursor that shows where the buttons act - the canvas's (CanvasCursor) while the
//               canvas has the focus, the sidebar's brackets (SidebarMarker) while it does.
//   the menu    The same heading on the edit profile menu's line (`icon-editor-menu`), over `edit`, with
//               `undo` and `redo` under it, `file`, with `save`, `revert` and `exit`, and `help`, with
//               `controls`, the cursor before the row it is on, and the
//               shared back arrow (BackButton) while the mouse is here. A row with nothing to do is dimmed
//               (iconMenuRowCanAct).
//   the help    The controls page (HelpPage, `icon-editor-help`).
//   a question  The shared YesNoQuestion (`icon-editor-question`), titled with the row that raised it: `your
//               icon is` / `not saved`.
//
// Everything draws through the palette `ramp` but the canvas, its cursor and the colored parts of the sidebar's
// icons, which are in the canvas's own (TileAtlas::preview). Laid out in pixels by layout.h beside this file.

#include <cstdint>

#include <kirpich/game_state.h>
#include <retropp/input.h>  // ControllerType

#include "render/screens/icon_editor/icon_editor_state.h"
#include "render/tile_atlas.h"
#include "render/types.h"

namespace kirpich::render {

// Whether `state` is the one that draws through IconEditorScreen: ICON_EDITOR.
[[nodiscard]] bool iconEditorShown(kirpich::GameState state) noexcept;

// The screen for the editor's state `ui`; `blinkOn` is the shared cursor's blink, and `padFamily` the player's
// controller, whose shoulders the controls page names.
[[nodiscard]] Layers IconEditorScreen(const kirpich::IconEditorState& ui, bool blinkOn,
                                      const TileAtlas& atlas, std::uint8_t ramp,
                                      retropp::ControllerType padFamily);

}  // namespace kirpich::render
