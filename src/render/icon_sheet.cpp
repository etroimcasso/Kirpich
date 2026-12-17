#include "render/icon_sheet.h"

namespace kirpich::render {

void uploadIcon(retropp::Renderer& renderer, IconSheet& sheet, const kirpich::ProfileIcon& icon) {
    // The icon's own layout - a shade a byte, row by row - is the index plane an upload takes.
    const retropp::AtlasId id = renderer
                                    .uploadAtlas(icon.data(), kProfileIconSide, kProfileIconSide,
                                                 retropp::TransparentIndices::None)
                                    .atlasId;
    if (sheet.uploaded) {
        renderer.releaseAtlas(sheet.id);
    }
    sheet = IconSheet{.id = id, .uploaded = true};
}

}  // namespace kirpich::render
