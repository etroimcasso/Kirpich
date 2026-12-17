#pragma once

// The game's two faces as an icon's pixels. Mario's is what the icon editor's canvas holds when the player
// has no icon of their own, and the icon library offers both (libraryIcons, render/icon_library.h).
//
// The faces are the cartridge's art, so their pixels are in no source file. They are read out of the gameplay
// sheet extracted from the player's own cartridge, the one the game draws them from (RoleFace,
// render/components/role_face.h).

#include <array>
#include <optional>

#include <retropp/image.h>  // LoadedImage

#include "data/misc.h"             // OamObject
#include "state/player_profile.h"  // ProfileIcon

namespace kirpich::render {

// The 16 x 16 picture `objects` make, out of a decoded gameplay sheet. Each object names its tile as the
// game does and stands where it stands from the first one, and a mirrored object reads its tile right to
// left. A sheet's index is an icon's shade already, 0 the darkest; an index past the lightest shade reads
// as the lightest.
//
// Nothing when the image holds no indices, when it is too small for a tile named, when an object's tile is
// not on the gameplay sheet, or when an object stands outside the picture.
[[nodiscard]] std::optional<kirpich::ProfileIcon> faceFromSheet(
    const retropp::LoadedImage& sheet, const std::array<OamObject, 4>& objects);

// The gameplay sheet extracted from the player's cartridge, decoded, or nothing when the file is missing or
// will not decode, which is logged as a warning. Reads and decodes the file on every call.
[[nodiscard]] std::optional<retropp::LoadedImage> gameplaySheet();

// Mario's face (kMarioFaceObjects, src/data/misc.h) out of gameplaySheet, or nothing when there is no sheet
// or faceFromSheet finds no face on it. Reads and decodes the file on every call.
[[nodiscard]] std::optional<kirpich::ProfileIcon> marioFacePixels();

}  // namespace kirpich::render
