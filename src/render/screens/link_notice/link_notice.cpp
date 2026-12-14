#include "render/screens/link_notice/link_notice.h"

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

Layers LinkNotice(const TileAtlas& atlas, std::uint8_t ramp) {
    // The words are written as every on-screen string in the source is; the font draws them in
    // capitals.
    return {
        BackgroundLayer("link-notice-backdrop", 0, Backdrop(atlas, ramp)),
        SpriteLayer("link-notice", kLinkNoticeZ,
                    {
                        WarningIcon(kLinkNoticeIconX, kLinkNoticeIconY, atlas, ramp),
                        Glyphs("connection", kLinkNoticeTextX, kLinkNoticeIconY,
                               kLinkNoticeGlyphPitch, atlas, ramp),
                        Glyphs("dropped", kLinkNoticeTextX, kLinkNoticeIconY + kLinkNoticeLineStep,
                               kLinkNoticeGlyphPitch, atlas, ramp),
                    }),
    };
}

}  // namespace kirpich::render
