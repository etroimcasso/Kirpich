#include "render/screens/get_ready/screen.h"

#include <cstddef>
#include <string>
#include <string_view>

#include "render/components/glyphs.h"
#include "render/screens/get_ready/layout.h"
#include "state/display_state.h"  // TileSheet

namespace kirpich::render {

using namespace get_ready;

namespace {

// The first rule tile's number for each word.
constexpr std::size_t kGetRuleFirst   = 0;
constexpr std::size_t kReadyRuleFirst = kGetRuleFirst + kGetWord.size();

// `word` centered in the field at `y`, over its rule.
void addWord(Sprites& out, int fieldX, std::string_view word, int y, std::size_t firstRule,
             const TileAtlas& atlas, std::uint8_t ramp) {
    const int   x     = fieldWordX(fieldX, word);
    const auto  glyph = Glyphs(word, x, y, kGlyph, atlas, ramp);
    out.insert(out.end(), glyph.begin(), glyph.end());
    const ResolvedTile rule = resolveSpriteTile(kRuleTile, TileSheet::GAMEPLAY, /*palette1=*/false, atlas, ramp);
    for (std::size_t i = 0; i < word.size(); ++i) {
        out.push_back(retropp::Sprite{
            .key     = retropp::ObjectKey{"countdown-" + std::to_string(fieldX) + "-rule-" +
                                          std::to_string(firstRule + i)},
            .x       = x + static_cast<int>(i) * kGlyph,
            .y       = y + kRuleDrop,
            .atlas   = rule.atlas,
            .tile    = rule.cell,
            .palette = rule.palette,
        });
    }
}

}  // namespace

bool countdownShown(kirpich::GameState state) noexcept { return state == kirpich::GameState::GET_READY; }

Sprites FieldCountdown(int fieldX, std::uint8_t count, const TileAtlas& atlas, std::uint8_t ramp) {
    Sprites out;
    addWord(out, fieldX, kGetWord, kGetWordY, kGetRuleFirst, atlas, ramp);
    addWord(out, fieldX, kReadyWord, kReadyWordY, kReadyRuleFirst, atlas, ramp);
    const std::string digit = std::to_string(count);
    const auto        shown = Glyphs(digit, fieldWordX(fieldX, digit), kCountY, kGlyph, atlas, ramp);
    out.insert(out.end(), shown.begin(), shown.end());
    return out;
}

}  // namespace kirpich::render
