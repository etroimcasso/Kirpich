#pragma once

// The icon editor, as the layers it is.
//
// The backdrop (`icon-editor-backdrop`, depth 0) is under one of six pictures:
//
//   drawing     The canvas (Canvas, `icon-canvas`), its pixel grid while that is on (PixelGrid, `icon-grid`),
//               and over them the content (`icon-editor`): the heading
//               `icon editor` with an asterisk after it while the canvas is not saved, the buttons on
//               either side of it (HeaderButtons), the sidebar (Sidebar),
//               and the one cursor that shows where the buttons act - the canvas's (CanvasCursor) while the
//               canvas has the focus, the sidebar's brackets (SidebarMarker) while it does.
//   the menu    The same heading on the edit profile menu's line (`icon-editor-menu`), the shared back arrow
//               (BackButton) while the mouse is here, and the page the menu is on. The first: `edit`, with
//               `undo`, `redo` and `clear` under it, `file`, with `save`, `revert` and `exit`, and `help`, with
//               `controls`, and an arrow after the heading (`icon-menu-right`). The second: `library`, with
//               `save to library`, `import icon` and `export icon`, and an arrow before the heading
//               (`icon-menu-left`). The cursor stands before the row it is on; a row with nothing to do is dimmed
//               (iconMenuRowCanAct). It stays drawn while a file row's dialog is up over the window.
//   the help    The controls page (HelpPage, `icon-editor-help`).
//   a question  The shared YesNoQuestion (`icon-editor-question`), titled with the row that raised it: `erase` /
//               `the canvas` under `clear`, and `your icon is` / `not saved` under `revert`, `exit` and `import
//               icon`, the last before an import takes the place of an unsaved canvas or leaves it.
//   where to    The shared StackedChoiceQuestion (`icon-editor-question`) an icon read in raises: `import icon` /
//               `import where?`, with `icon editor` over `icon library`.
//   the notice  The warning icon with `could not read` over `that icon` beside it (WarningNotice,
//               `icon-editor-notice`), while a file `import icon` chose holds no icon the game can read.
//
// Everything draws through the palette `ramp` but the canvas, its cursor and the colored parts of the sidebar's
// icons, which are in the canvas's own (TileAtlas::preview). Laid out in pixels by layout.h beside this file.

#include <cstdint>

#include <kirpich/game_state.h>
#include <retropp/input.h>  // ControllerType

#include "render/screens/icon_editor/icon_editor_state.h"
#include "state/custom_icons.h"
#include "render/tile_atlas.h"
#include "render/types.h"

namespace kirpich::render {

// Whether `state` is the one that draws through IconEditorScreen: ICON_EDITOR.
[[nodiscard]] bool iconEditorShown(kirpich::GameState state) noexcept;

// The screen for the editor's state `ui`; `blinkOn` is the shared cursor's blink, `custom` the icons the player has
// kept, which decide whether `save to library` is dimmed (null: it is), and `padFamily` the
// player's controller, whose shoulders the controls page names.
[[nodiscard]] Layers IconEditorScreen(const kirpich::IconEditorState& ui, bool blinkOn,
                                      const TileAtlas& atlas, std::uint8_t ramp,
                                      const kirpich::CustomIcons* custom,
                                      retropp::ControllerType padFamily);

}  // namespace kirpich::render
