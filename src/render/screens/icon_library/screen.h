#pragma once

// The icon library, as the layers it is.
//
// Two layers: the backdrop (Backdrop) and the content, which is the `icon library` heading over the grid of
// icons, each at its own size in the player's colors (ProfileIcon), with the corner brackets
// (SelectionCorners) around the one the cursor is on, and the back arrow (BackButton) at the top left while the
// mouse is here. An empty library has no icons and no brackets. While the screen asks to replace the player's
// icon, the shared YesNoQuestion (`icon-library-question`) is the content instead.
//
// Everything draws through the palette `ramp`; laid out in pixels by layout.h beside this file.

#include <cstdint>

#include <kirpich/game_state.h>

#include "render/icon_library.h"
#include "render/screens/icon_library/icon_library_state.h"
#include "render/tile_atlas.h"
#include "render/types.h"

namespace kirpich::render {

// Whether `state` is the one that draws through IconLibraryScreen: ICON_LIBRARY.
[[nodiscard]] bool iconLibraryShown(kirpich::GameState state) noexcept;

// The screen for its state `ui`, over the host's `library`. `blinkOn` is the shared cursor's blink, which
// the brackets follow.
[[nodiscard]] Layers IconLibraryScreen(const kirpich::IconLibraryState& ui, const IconLibrary& library,
                                       bool blinkOn, const TileAtlas& atlas, std::uint8_t ramp);

}  // namespace kirpich::render
