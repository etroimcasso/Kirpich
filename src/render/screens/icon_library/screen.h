#pragma once

// The icon library, as the layers it is.
//
// Two layers: the backdrop (Backdrop) and the content (`icon-library`), which is one of two screens, with the back
// arrow (BackButton) at the top left of either while the mouse is here:
//
//   the sets screen  the `icon library` heading over the rows `built-in` and `custom`, with the cursor `-` before
//                    the one it is on, blinking
//   the grid         the set's name as its heading over the page of its icons that holds the cursor, each at its
//                    own size in the player's colors (ProfileIcon, keyed `library-icon-<slot>`), with the corner
//                    brackets (SelectionCorners) around the icon the cursor is on; the arrow `library-page-up` over
//                    the icons while a page lies above, and `library-page-down` under them while one lies below.
//                    An empty set's page has no icons and no brackets
//
// While the screen asks a question, the shared YesNoQuestion (`icon-library-question`) is the content instead:
// `replace` / `your icon` before a pick replaces the player's drawing, `delete icon?` before a kept icon goes.
//
// Everything draws through the palette `ramp`; laid out in pixels by layout.h beside this file.

#include <cstdint>
#include <span>

#include <kirpich/game_state.h>

#include "render/icon_library.h"
#include "render/icon_sheet.h"
#include "render/screens/icon_library/icon_library_state.h"
#include "render/tile_atlas.h"
#include "render/types.h"

namespace kirpich::render {

// Whether `state` is the one that draws through IconLibraryScreen: ICON_LIBRARY.
[[nodiscard]] bool iconLibraryShown(kirpich::GameState state) noexcept;

// The screen for its state `ui`, over the host's built-in library `builtIn` and the sheets of the player's kept
// icons, `customSheets`, one for each in the order kept. `blinkOn` is the shared cursor's blink, which the brackets
// follow.
[[nodiscard]] Layers IconLibraryScreen(const kirpich::IconLibraryState& ui, const IconLibrary& builtIn,
                                       std::span<const IconSheet> customSheets, bool blinkOn,
                                       const TileAtlas& atlas, std::uint8_t ramp);

}  // namespace kirpich::render
