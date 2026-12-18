#include "render/screens/first_launch/screen.h"

#include <array>
#include <cstddef>
#include <string_view>

#include "render/components/backdrop.h"
#include "render/components/background_layer.h"
#include "render/components/glyphs.h"
#include "render/components/notice_lines.h"
#include "render/components/sprite_layer.h"
#include "render/screens/first_launch/layout.h"

namespace kirpich::render {

namespace {

using namespace first_launch;

// The sprite layer's depth over the backdrop.
constexpr std::int32_t kContentZ = 10;

// A passage of words, centered on its lines from `y`.
Sprites Passage(std::string_view words, int y, const TileAtlas& atlas, std::uint8_t ramp) {
    const std::array passages{words};
    return NoticeLines(passages, y, kLineStep, kLineWidth, 0, atlas, ramp);
}

Sprites Choice(kirpich::SettingsPreset choice, const TileAtlas& atlas, std::uint8_t ramp) {
    return Glyphs(kChoiceWords[static_cast<std::size_t>(choice)], kChoiceX, choiceY(choice), kGlyph,
                  atlas, ramp);
}

Sprites Cursor(bool blinkOn, kirpich::SettingsPreset choice, const TileAtlas& atlas, std::uint8_t ramp) {
    return blinkOn ? Glyphs(kCursor, kCursorX, choiceY(choice), kGlyph, atlas, ramp) : Sprites{};
}

}  // namespace

bool firstLaunchShown(kirpich::GameState state) noexcept {
    return state == kirpich::GameState::FIRST_LAUNCH;
}

Layers FirstLaunchScreen(const kirpich::FirstLaunchState& ui, bool blinkOn, const TileAtlas& atlas,
                         std::uint8_t ramp) {
    return {
        BackgroundLayer("first-launch-backdrop", 0, Backdrop(atlas, ramp)),
        SpriteLayer("first-launch", kContentZ,
                    {
                        Passage(kStatement, kStatementY, atlas, ramp),
                        Passage(kQuestion, kQuestionY, atlas, ramp),
                        Choice(kirpich::SettingsPreset::PURIST, atlas, ramp),
                        Choice(kirpich::SettingsPreset::ORIGINAL, atlas, ramp),
                        Choice(kirpich::SettingsPreset::ENHANCED, atlas, ramp),
                        Cursor(blinkOn, ui.choice, atlas, ramp),
                    }),
    };
}

}  // namespace kirpich::render
