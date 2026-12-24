#pragma once

// The icon library, as the layers it is.
//
// Two layers: the backdrop (Backdrop) and the content, which is the `icon library` heading over the selector
// (Selector) reading `built-in` or `custom`, over the grid of the chosen library's icons, each at its own size in
// the player's colors (ProfileIcon), with the corner brackets (SelectionCorners) around the icon the cursor is on,
// or around the selector's word while the cursor is there, and the back arrow (BackButton) at the top left while
// the mouse is here. An empty library has no icons, and its brackets are only the selector's. While the screen asks
// a question, the shared YesNoQuestion (`icon-library-question`) is the content instead: `replace` / `your icon`
// before a pick replaces the player's drawing, `delete icon?` before a kept icon goes.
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
