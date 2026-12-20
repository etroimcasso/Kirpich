#include "render/components/body_lines.h"

#include <algorithm>

#include "render/background.h"  // kVisibleCols
#include "render/components/glyphs.h"
#include "render/components/cell_grid.h"  // optionHeadingX, optionPixels, kOptionCell

namespace kirpich::render {

Sprites BodyLines(std::span<const std::string_view> lines, std::size_t firstLine, std::size_t rows,
                  const TileAtlas& atlas, std::uint8_t ramp) {
    Sprites           out;
    const std::size_t shown = std::min(lines.size(), rows);
    for (std::size_t i = 0; i < shown; ++i) {
        const std::string_view line = lines[i].substr(0, kVisibleCols);
        if (line.empty()) {
            continue;
        }
        const Sprites glyphs =
            Glyphs(line, optionHeadingX(line.size()), optionPixels(firstLine + i), kOptionCell, atlas, ramp);
        out.insert(out.end(), glyphs.begin(), glyphs.end());
    }
    return out;
}

}  // namespace kirpich::render
