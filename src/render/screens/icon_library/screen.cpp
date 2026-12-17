#include "render/screens/icon_library/screen.h"

#include <cstddef>
#include <string>

#include "render/components/back_button.h"
#include "render/components/backdrop.h"
#include "render/components/background_layer.h"
#include "render/components/glyphs.h"
#include "render/components/profile_icon.h"
#include "render/components/selection_corners.h"
#include "render/components/sprite_layer.h"
#include "render/components/yes_no_question.h"
#include "render/screens/icon_library/layout.h"

namespace kirpich::render {

using namespace icon_library;

namespace {

// Every icon of the library in its slot.
Sprites Grid(const IconLibrary& library, const TileAtlas& atlas, std::uint8_t ramp) {
    Sprites out;
    for (std::size_t slot = 0; slot < library.sheets.size(); ++slot) {
        const Sprites icon = ProfileIcon("library-icon-" + std::to_string(slot), slotX(slot), slotY(slot),
                                         library.sheets[slot], atlas, ramp);
        out.insert(out.end(), icon.begin(), icon.end());
    }
    return out;
}

// The brackets around the cursor's slot, and none while the cursor's blink is off or the slot is empty.
Regions Cursor(std::size_t slot, const IconLibrary& library, bool blinkOn, const TileAtlas& atlas,
               std::uint8_t ramp) {
    if (!blinkOn || slot >= library.sheets.size()) {
        return {};
    }
    constexpr auto kSide = static_cast<float>(kSlotSide + 2 * kSelectMargin);
    return SelectionCorners("library-cursor", static_cast<float>(slotX(slot) - kSelectMargin),
                            static_cast<float>(slotY(slot) - kSelectMargin), kSide, kSide,
                            shadesOf(atlas, ramp)[0]);
}

}  // namespace

bool iconLibraryShown(kirpich::GameState state) noexcept {
    return state == kirpich::GameState::ICON_LIBRARY;
}

Layers IconLibraryScreen(const kirpich::IconLibraryState& ui, const IconLibrary& library, bool blinkOn,
                         const TileAtlas& atlas, std::uint8_t ramp) {
    return {
        BackgroundLayer("icon-library-backdrop", 0, Backdrop(atlas, ramp)),
        ui.asking
            ? YesNoQuestion("icon-library-question", kHeading, kReplaceFirstLine, kReplaceSecondLine,
                            ui.answerYes, blinkOn, atlas, ramp)
            : SpriteLayer("icon-library", kLibraryContentZ,
                          {
                              BackButton(ui.mouseHere, atlas, ramp),
                              Glyphs(kHeading, kHeadingX, kHeadingY, kGlyph, atlas, ramp),
                              Grid(library, atlas, ramp),
                          },
                          LayerOptions{.regions = Cursor(ui.cursor, library, blinkOn, atlas, ramp)}),
    };
}

}  // namespace kirpich::render
