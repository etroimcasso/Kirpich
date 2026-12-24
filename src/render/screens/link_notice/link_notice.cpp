#include "render/screens/link_notice/link_notice.h"

#include "render/components/backdrop.h"
#include "render/components/background_layer.h"
#include "render/components/sprite_layer.h"
#include "render/components/warning_notice.h"
#include "render/screens/link_notice/layout.h"

namespace kirpich::render {

bool linkNoticeShown(kirpich::GameState state) noexcept {
    return state == kirpich::GameState::LINK_DROPPED;
}

Layers LinkNotice(const TileAtlas& atlas, std::uint8_t ramp, bool roomClosed) {
    // The words are written as every on-screen string in the source is; the font draws them in
    // capitals.
    const auto& lines = roomClosed ? kRoomClosedNoticeLines : kDroppedNoticeLines;
    return {
        BackgroundLayer("link-notice-backdrop", 0, Backdrop(atlas, ramp)),
        SpriteLayer("link-notice", kLinkNoticeZ, {WarningNotice(lines, atlas, ramp)}),
    };
}

bool removedNoticeShown(kirpich::GameState state) noexcept {
    return state == kirpich::GameState::REMOVED_BY_HOST;
}

Layers RemovedNotice(const TileAtlas& atlas, std::uint8_t ramp) {
    return {
        BackgroundLayer("removed-notice-backdrop", 0, Backdrop(atlas, ramp)),
        SpriteLayer("removed-notice", kLinkNoticeZ, {WarningNotice(kRemovedNoticeLines, atlas, ramp)}),
    };
}

}  // namespace kirpich::render
