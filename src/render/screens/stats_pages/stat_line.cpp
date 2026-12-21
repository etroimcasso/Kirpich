#include "render/screens/stats_pages/stat_line.h"

#include <algorithm>

#include "render/components/glyphs.h"
#include "render/components/cell_grid.h"  // optionPixels, kOptionCell
#include "render/screens/stats_pages/stats_pages.h"  // kStatsLabelCol, kStatsValueEndCol

namespace kirpich::render {

namespace {

// Every digit a 32-bit count can reach.
constexpr std::size_t kMaxDigits = 10;

std::size_t fieldDigits(std::uint8_t digitPairs) {
    return std::min(std::size_t{digitPairs} * 2, kMaxDigits);
}

}  // namespace

std::string statNumberText(std::uint32_t value, std::uint8_t digitPairs) {
    std::uint64_t scale = 1;
    for (std::size_t i = 0; i < fieldDigits(digitPairs); ++i) {
        scale *= 10;
    }
    return std::to_string(value % scale);
}

Sprites StatNumber(std::uint32_t value, std::uint8_t digitPairs, std::size_t col, std::size_t line,
                   const TileAtlas& atlas, std::uint8_t ramp) {
    const std::string text = statNumberText(value, digitPairs);
    const std::size_t start = col + fieldDigits(digitPairs) - text.size();
    return Glyphs(text, optionPixels(start), optionPixels(line), kOptionCell, atlas, ramp);
}

Sprites StatLine(std::string_view label, std::uint32_t value, std::uint8_t digitPairs, std::size_t line,
                 const TileAtlas& atlas, std::uint8_t ramp) {
    using systems::kStatsLabelCol;
    using systems::kStatsValueEndCol;

    Sprites out = Glyphs(label, optionPixels(kStatsLabelCol), optionPixels(line), kOptionCell, atlas, ramp);
    const std::size_t width = std::size_t{2} * digitPairs;
    const std::size_t col   = width > kStatsValueEndCol ? 0 : kStatsValueEndCol + 1 - width;
    const Sprites     figure = StatNumber(value, digitPairs, col, line, atlas, ramp);
    out.insert(out.end(), figure.begin(), figure.end());
    return out;
}

Sprites StatTextLine(std::string_view label, std::string_view value, std::size_t line, const TileAtlas& atlas,
                     std::uint8_t ramp) {
    using systems::kStatsLabelCol;
    using systems::kStatsValueEndCol;

    Sprites out = Glyphs(label, optionPixels(kStatsLabelCol), optionPixels(line), kOptionCell, atlas, ramp);
    const std::size_t col = value.size() > kStatsValueEndCol + 1 - kStatsLabelCol
                                ? kStatsLabelCol
                                : kStatsValueEndCol + 1 - value.size();
    const Sprites text = Glyphs(value, optionPixels(col), optionPixels(line), kOptionCell, atlas, ramp);
    out.insert(out.end(), text.begin(), text.end());
    return out;
}

}  // namespace kirpich::render
