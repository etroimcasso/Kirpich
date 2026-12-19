#include "render/screens/get_ready/screen.h"

#include <string>

#include "render/components/background_layer.h"
#include "render/components/backdrop.h"
#include "render/components/glyphs.h"
#include "render/components/sprite_layer.h"
#include "render/screens/get_ready/layout.h"

namespace kirpich::render {

using namespace get_ready;

bool getReadyShown(kirpich::GameState state) noexcept {
    return state == kirpich::GameState::GET_READY || state == kirpich::GameState::INIT_2P_GAME;
}

Layers GetReadyScreen(const kirpich::GetReadyState& state, const TileAtlas& atlas, std::uint8_t ramp) {
    const auto centered = [&atlas, ramp](std::string_view text, int y) {
        return Glyphs(text, centeredX(text), y, kGlyph, atlas, ramp);
    };
    const std::string count = std::to_string(state.count);
    return {
        BackgroundLayer("get-ready-backdrop", 0, Backdrop(atlas, ramp)),
        state.count == 0 ? SpriteLayer("get-ready", kGetReadyContentZ, {centered(kGoWord, kGoY)})
                         : SpriteLayer("get-ready", kGetReadyContentZ,
                                       {centered(kGetReadyWord, kGetReadyY), centered(count, kCountY)}),
    };
}

}  // namespace kirpich::render
