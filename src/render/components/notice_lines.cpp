#include "render/components/notice_lines.h"

#include <cstddef>
#include <string>
#include <vector>

#include "render/components/glyphs.h"

namespace kirpich::render {

namespace {

constexpr int kScreenWidth = 160;
constexpr int kGlyph       = 8;

int centeredX(std::string_view line) {
    return (kScreenWidth - static_cast<int>(line.size()) * kGlyph) / 2;
}

std::vector<std::string_view> linesOf(std::span<const std::string_view> passages, int width) {
    std::vector<std::string_view> lines;
    for (const std::string_view passage : passages) {
        const std::vector<std::string_view> wrapped =
            wrapText(passage, static_cast<std::size_t>(width));
        lines.insert(lines.end(), wrapped.begin(), wrapped.end());
    }
    return lines;
}

}  // namespace

Sprites NoticeLines(std::span<const std::string_view> passages, int y, int step, int width, int dots,
                    const TileAtlas& atlas, std::uint8_t ramp) {
    const std::vector<std::string_view> lines = linesOf(passages, width);

    Sprites out;
    for (std::size_t i = 0; i < lines.size(); ++i) {
        std::string words{lines[i]};
        if (i + 1 == lines.size()) {
            words.append(static_cast<std::size_t>(dots), '.');
        }
        const Sprites line =
            Glyphs(words, centeredX(lines[i]), y + static_cast<int>(i) * step, kGlyph, atlas, ramp);
        out.insert(out.end(), line.begin(), line.end());
    }
    return out;
}

int noticeLineCount(std::span<const std::string_view> passages, int width) {
    return static_cast<int>(linesOf(passages, width).size());
}

}  // namespace kirpich::render
