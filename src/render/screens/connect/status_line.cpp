#include "render/screens/connect/status_line.h"

#include <string_view>

#include "render/components/glyphs.h"
#include "render/screens/connect/layout.h"

namespace kirpich::render {

using namespace connect;

Sprites StatusLine(kirpich::ConnectStatus status, int y, const TileAtlas& atlas, std::uint8_t ramp) {
    const std::string_view words = statusWords(status);
    if (words.empty()) {
        return {};
    }
    return Glyphs(words, centeredX(words), y, kGlyph, atlas, ramp);
}

}  // namespace kirpich::render
