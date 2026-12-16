#include "render/screens/connect/status_line.h"

#include <cstddef>
#include <string>
#include <string_view>

#include "render/components/glyphs.h"
#include "render/screens/connect/layout.h"

namespace kirpich::render {

using namespace connect;

Sprites StatusLine(kirpich::ConnectStatus status, std::uint32_t tick, int y, const TileAtlas& atlas,
                   std::uint8_t ramp) {
    const std::string_view words = statusWords(status);
    if (words.empty()) {
        return {};
    }
    std::string line{words};
    if (statusWaits(status)) {
        line.append(static_cast<std::size_t>(waitDots(tick)), '.');
    }
    return Glyphs(line, centeredX(words), y, kGlyph, atlas, ramp);
}

}  // namespace kirpich::render
