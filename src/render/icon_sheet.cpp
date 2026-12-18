#include "render/icon_sheet.h"

namespace kirpich::render {

void uploadIcon(retropp::Renderer& renderer, IconSheet& sheet, const kirpich::ProfileIcon& icon) {
    // The icon's own layout - a pixel a byte, row by row - is the index plane an upload takes, and a
    // transparent pixel's number is the sheet's one hole.
    const retropp::AtlasId id = renderer
                                    .uploadAtlas(icon.data(), kProfileIconSide, kProfileIconSide,
                                                 retropp::TransparentIndices::of({kTransparentPixel}))
                                    .atlasId;
    if (sheet.uploaded) {
        renderer.releaseAtlas(sheet.id);
    }
    sheet = IconSheet{.id = id, .uploaded = true};
}

}  // namespace kirpich::render
