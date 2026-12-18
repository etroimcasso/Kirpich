#pragma once

// A player's icon as an uploaded sheet.
//
// The sheet is the icon itself: one 16 x 16 asset whose indices are the icon's pixels, so one sprite of the
// icon's size reads the whole of it from cell 0, and the palette it is drawn through supplies the colors
// (ProfileIcon, render/components/profile_icon.h). A transparent pixel is a hole in the sheet, so whatever the
// icon is drawn over shows through it. It is the one kind of sheet uploaded after startup: the
// host uploads a player's icon when it is loaded and again each time it changes.

#include <retropp/image.h>     // AtlasId
#include <retropp/renderer.h>  // Renderer

#include "state/player_profile.h"  // ProfileIcon

namespace kirpich::render {

struct IconSheet {
    retropp::AtlasId id{};
    bool             uploaded = false;  // `id` names a live sheet; until it does there is nothing to draw
};

// Make `icon` the sheet: upload it with its transparent pixels the one hole, then release the sheet `sheet`
// held before, if any. Throws what Renderer::uploadAtlas throws, leaving `sheet` as it was.
void uploadIcon(retropp::Renderer& renderer, IconSheet& sheet, const kirpich::ProfileIcon& icon);

}  // namespace kirpich::render
