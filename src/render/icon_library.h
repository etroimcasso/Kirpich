#pragma once

// The icons a player can take as their own without drawing one, and the sheets of the ones they have kept.
//
// The built-in icons are the cartridge's art, so no picture is in a source file: each is read out of the gameplay
// sheet extracted from the player's own cartridge (render/face_pixels.h). The host loads them once, at startup.
// The icons a player keeps are theirs (CustomIcons, state/custom_icons.h), and the host keeps a sheet for each in
// step with them (syncCustomIconSheets). The icon library screen offers both (render/screens/icon_library/
// icon_library.h) and draws them from their sheets.

#include <vector>

#include <retropp/image.h>     // LoadedImage
#include <retropp/renderer.h>  // Renderer

#include "render/icon_sheet.h"
#include "state/custom_icons.h"    // CustomIcons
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
// shoulders. Empty when there is no sheet to read, which gameplaySheet logs. The screen's grid holds kLibraryCapacity
// icons (render/screens/icon_library/layout.h); any past it are dropped, with a warning. Throws what
// Renderer::uploadAtlas throws.
[[nodiscard]] IconLibrary loadIconLibrary(retropp::Renderer& renderer);

// Keep `sheets` in step with `icons`, one sheet an icon in the same order. With at least as many icons as sheets,
// a sheet is uploaded for each icon past the ones `sheets` has; with fewer - an icon has gone - every sheet is
// released and every icon uploaded again, since which one went is not known here. The host calls it after the
// load and after every change to the icons. The kept icons wear shoulders under the big winner, as any icon the
// player drew does (iconWearsShoulders). Throws what Renderer::uploadAtlas throws, with `sheets` holding the
// icons uploaded until then.
void syncCustomIconSheets(retropp::Renderer& renderer, std::vector<IconSheet>& sheets,
                          const kirpich::CustomIcons& icons);

}  // namespace kirpich::render
