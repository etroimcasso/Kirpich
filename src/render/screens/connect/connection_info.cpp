#include "render/screens/connect/connection_info.h"

#include <string>

#include "render/components/glyphs.h"
#include "render/screens/connect/layout.h"

namespace kirpich::render {

Sprites ConnectionInfo(std::string_view address, std::uint16_t port, std::optional<std::string_view> password,
                       const TileAtlas& atlas, std::uint8_t ramp) {
    Sprites    out;
    const auto line = [&](std::string_view text, int y) {
        const Sprites words = Glyphs(text, connect::kLabelX, y, connect::kGlyph, atlas, ramp);
        out.insert(out.end(), words.begin(), words.end());
    };
    line(connect::kAddressLabel, connect::kOwnAddressLabelY);
    line(address, connect::kOwnAddressY);
    line(std::string{connect::kPortLabel} + " " + std::to_string(port), connect::kOwnPortY);
    if (password) {
        line(connect::kPasswordLabel, connect::kOwnPasswordLabelY);
        line(*password, connect::kOwnPasswordY);
    }
    return out;
}

}  // namespace kirpich::render
