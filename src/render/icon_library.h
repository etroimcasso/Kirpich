#pragma once

// The icons a player can take as their own without drawing one.
//
// They are the cartridge's art, so no picture is in a source file: each is read out of the gameplay sheet
// extracted from the player's own cartridge (render/face_pixels.h). The host loads the library once, at
// startup. The icon library screen offers the icons (render/screens/icon_library/icon_library.h) and draws
// them from their sheets.

#include <vector>

#include <retropp/image.h>     // LoadedImage
#include <retropp/renderer.h>  // Renderer

#include "render/icon_sheet.h"
#include "state/player_profile.h"  // ProfileIcon

namespace kirpich::render {

struct IconLibrary {
    std::vector<kirpich::ProfileIcon> icons;   // in the order the screen shows them
    std::vector<IconSheet>            sheets;  // each icon uploaded, in the same order

    // Whether the big winner wears its shoulders under each icon (WinnerShoulders,
    // render/two_player_names.h), in the same order. The game's own faces carry their shoulders in their bottom
    // rows already, so neither wears them.
    std::vector<bool> wearsShoulders;
};

// Whether the big winner wears its shoulders under `icon`: false for an icon the library marks as wearing none,
// true for every other, an icon the player drew among them.
[[nodiscard]] bool iconWearsShoulders(const IconLibrary& library, const kirpich::ProfileIcon& icon);

// The library's icons out of a decoded gameplay sheet: Mario's face, then Luigi's (kMarioFaceObjects,
// kLuigiFaceObjects; src/data/misc.h). A face the sheet does not hold (faceFromSheet) empties the library,
// so the icons it offers are always the whole set or none.
[[nodiscard]] std::vector<kirpich::ProfileIcon> libraryIcons(const retropp::LoadedImage& sheet);

// libraryIcons over gameplaySheet (render/face_pixels.h), with each icon uploaded and marked as wearing no
// shoulders. Empty when there is no sheet to read, which gameplaySheet logs. The screen's grid holds kLibraryCapacity icons
// (render/screens/icon_library/layout.h); any past it are dropped, with a warning. Throws what
// Renderer::uploadAtlas throws.
[[nodiscard]] IconLibrary loadIconLibrary(retropp::Renderer& renderer);

}  // namespace kirpich::render
