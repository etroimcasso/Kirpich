#include "render/screens/link_notice/link_notice.h"

#include <cstddef>

#include "render/components/backdrop.h"
#include "render/components/background_layer.h"
#include "render/components/glyphs.h"
#include "render/components/sprite_layer.h"
#include "render/screens/link_notice/layout.h"
#include "render/screens/link_notice/warning_icon.h"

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
        SpriteLayer("link-notice", kLinkNoticeZ,
                    {
                        WarningIcon(kLinkNoticeIconX, kLinkNoticeIconY, atlas, ramp),
                        Glyphs(lines[0], kLinkNoticeTextX, kLinkNoticeIconY, kLinkNoticeGlyphPitch, atlas, ramp),
                        Glyphs(lines[1], kLinkNoticeTextX, kLinkNoticeIconY + kLinkNoticeLineStep,
                               kLinkNoticeGlyphPitch, atlas, ramp),
                    }),
    };
}

bool removedNoticeShown(kirpich::GameState state) noexcept {
    return state == kirpich::GameState::REMOVED_BY_HOST;
}

Layers RemovedNotice(const TileAtlas& atlas, std::uint8_t ramp) {
    Sprites content = WarningIcon(kLinkNoticeIconX, kLinkNoticeIconY, atlas, ramp);
    for (std::size_t line = 0; line < kRemovedNoticeLines.size(); ++line) {
        const Sprites words = Glyphs(kRemovedNoticeLines[line], kLinkNoticeTextX,
                                     kRemovedNoticeFirstY + static_cast<int>(line) * kLinkNoticeLineStep,
                                     kLinkNoticeGlyphPitch, atlas, ramp);
        content.insert(content.end(), words.begin(), words.end());
    }
    return {
        BackgroundLayer("removed-notice-backdrop", 0, Backdrop(atlas, ramp)),
        SpriteLayer("removed-notice", kLinkNoticeZ, {content}),
    };
}

}  // namespace kirpich::render
