#include "render/screens/display_settings/screen.h"

#include <string>

#include "render/components/backdrop.h"
#include "render/components/background_layer.h"
#include "render/components/glyphs.h"
#include "render/components/cell_grid.h"
#include "render/components/page_arrows.h"
#include "render/components/selector.h"
#include "render/components/sprite_layer.h"
#include "render/screens/display_settings/layout.h"
#include "render/screens/display_settings/row_options.h"

namespace kirpich::render {

using namespace display_settings;

Layers DisplaySettingsScreen(const kirpich::DisplaySettingsState& ui, const kirpich::Settings& s,
                             bool twoPlayerPicture, bool blinkOn, const TileAtlas& atlas) {
    // The scales this build offers are all one digit, so the size reads as that digit and an x.
    const std::string scaleText = std::to_string(s.windowScale) + "x";

    // The palette the game is drawn in: the custom set while a custom palette is in use.
    const std::uint8_t index = kirpich::paletteIndexOf(s);

    // A row as its selector, reading `option`, with the options the settings give it (displayRowOptions).
    const auto row = [&](kirpich::DisplaySettingsRow which, const SelectorLayout& layout, std::string_view label,
                         std::string_view option) {
        const kirpich::DisplayRowOptions options = kirpich::displayRowOptions(s, which, twoPlayerPicture);
        return Selector(layout, label, option, options.index, options.count, options.locked, atlas, index);
    };
    const auto optionOf = [&](kirpich::DisplaySettingsRow which, const auto& options) {
        return options[static_cast<std::size_t>(kirpich::displayRowOptions(s, which, twoPlayerPicture).index)];
    };
    using kirpich::DisplaySettingsRow;

    return {
        BackgroundLayer("display-backdrop", 0, Backdrop(atlas, index)),
        SpriteLayer("display-content", kContentZ, {
            PageArrows("display", /*up=*/false, /*down=*/true, atlas, index),
            Glyphs(kHeading, kHeadingX, kHeadingY, kPitch, atlas, index),
            row(DisplaySettingsRow::FULLSCREEN, optionRowLayout(kFullscreenLine), kFullscreenLabel,
                optionOf(DisplaySettingsRow::FULLSCREEN, kFullscreenOptions)),
            row(DisplaySettingsRow::WINDOW_SCALE, optionRowLayout(kSizeLine), kSizeLabel, scaleText),
            row(DisplaySettingsRow::SCALING, wideOptionRowLayout(kScalingLine), kScalingLabel,
                optionOf(DisplaySettingsRow::SCALING, kScalingOptions)),
            row(DisplaySettingsRow::ASPECT, wideOptionRowLayout(kAspectLine), kAspectLabel,
                optionOf(DisplaySettingsRow::ASPECT, kAspectOptions)),
            blinkOn ? Glyphs("-", kCursorX, cursorY(ui.row), kPitch, atlas, index) : Sprites{},
        }),
    };
}

}  // namespace kirpich::render
