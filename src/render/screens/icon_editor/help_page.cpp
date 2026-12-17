#include "render/screens/icon_editor/help_page.h"

#include <cstddef>
#include <string>
#include <string_view>

#include "render/components/arrow.h"
#include "render/components/glyphs.h"
#include "render/screens/controls/names.h"  // padButtonName
#include "render/screens/icon_editor/layout.h"
#include "state/controls.h"  // kUndoPad, kRedoPad

namespace kirpich::render {

using namespace icon_editor;

Sprites HelpPage(kirpich::IconHelp help, retropp::ControllerType padFamily, bool blinkOn,
                 const TileAtlas& atlas, std::uint8_t ramp) {
    Sprites    out;
    const auto add   = [&out](const Sprites& part) { out.insert(out.end(), part.begin(), part.end()); };
    const auto write = [&](std::string_view text, int x, int y) {
        add(Glyphs(text, x, y, kGlyph, atlas, ramp));
    };

    write(kHelpHeading, centeredX(kHelpHeading), kHelpHeadingY);
    for (std::size_t row = 0; row < kHelpRows.size(); ++row) {
        write(kHelpRows[row].name, kHelpNameX, helpRowY(row));
        write(kHelpRows[row].does, kHelpDoesX, helpRowY(row));
    }
    write(padButtonName(kirpich::kUndoPad, padFamily), kHelpNameX, helpRowY(kHelpUndoRow));
    write(padButtonName(kirpich::kRedoPad, padFamily), kHelpNameX, helpRowY(kHelpRedoRow));

    const int arrowsY = helpRowY(kHelpArrowsRow);
    add(Arrow("icon-help-left", kHelpNameX, arrowsY, ArrowDirection::LEFT, 0, atlas, ramp));
    add(Arrow("icon-help-right", kHelpNameX + 2 * kGlyph, arrowsY, ArrowDirection::RIGHT, 0, atlas, ramp));

    if (blinkOn) {
        const std::string_view press =
            help == kirpich::IconHelp::FIRST_TIME ? kHelpFirstTimeWord : kHelpFromMenuWord;
        write(press, centeredX(press), kHelpPressY);
    }
    return out;
}

}  // namespace kirpich::render
