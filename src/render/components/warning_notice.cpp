#include "render/components/warning_notice.h"

#include <cstddef>

#include "render/components/glyphs.h"

namespace kirpich::render {

static_assert(warningNoticeFirstY(2) == kWarningNoticeIconY, "two lines start at the icon's top");
static_assert(warningNoticeFirstY(3) == kWarningNoticeIconY - kWarningNoticeLineStep / 2,
              "three lines start half a line above the icon's top");

Sprites WarningNotice(std::span<const std::string_view> lines, const TileAtlas& atlas, std::uint8_t ramp) {
    Sprites   out   = WarningIcon(kWarningNoticeIconX, kWarningNoticeIconY, atlas, ramp);
    const int  first = warningNoticeFirstY(static_cast<int>(lines.size()));
    for (std::size_t line = 0; line < lines.size(); ++line) {
        const Sprites words = Glyphs(lines[line], kWarningNoticeTextX,
                                     first + static_cast<int>(line) * kWarningNoticeLineStep,
                                     kWarningNoticeGlyphPitch, atlas, ramp);
        out.insert(out.end(), words.begin(), words.end());
    }
    return out;
}

}  // namespace kirpich::render
