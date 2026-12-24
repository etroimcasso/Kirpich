#include "render/screens/icon_library/screen.h"

#include <cstddef>
#include <span>
#include <string>
#include <string_view>

#include "render/components/back_button.h"
#include "render/components/backdrop.h"
#include "render/components/background_layer.h"
#include "render/components/glyphs.h"
#include "render/components/profile_icon.h"
#include "render/components/selection_corners.h"
#include "render/components/selector.h"
#include "render/components/sprite_layer.h"
#include "render/components/yes_no_question.h"
#include "render/screens/icon_library/layout.h"

namespace kirpich::render {

using namespace icon_library;

namespace {

// The sheets of the library the grid shows.
std::span<const IconSheet> sheetsOf(kirpich::IconLibraryChoice choice, const IconLibrary& builtIn,
                                    std::span<const IconSheet> customSheets) {
    return choice == kirpich::IconLibraryChoice::CUSTOM ? customSheets : std::span<const IconSheet>(builtIn.sheets);
}

// The selector under the heading, reading the library shown.
Sprites LibrarySelector(kirpich::IconLibraryChoice choice, const TileAtlas& atlas, std::uint8_t ramp) {
    return Selector(selectorLayout(choice), "", libraryWord(choice), static_cast<int>(choice),
                    kirpich::kIconLibraryChoiceCount, /*locked=*/false, atlas, ramp);
}

// Every icon of the library in its slot.
Sprites Grid(std::span<const IconSheet> sheets, const TileAtlas& atlas, std::uint8_t ramp) {
    Sprites out;
    for (std::size_t slot = 0; slot < sheets.size(); ++slot) {
        const Sprites icon = ProfileIcon("library-icon-" + std::to_string(slot), slotX(slot), slotY(slot),
                                         sheets[slot], atlas, ramp);
        out.insert(out.end(), icon.begin(), icon.end());
    }
    return out;
}

// The brackets around the selector's word while the cursor is on it, or around the cursor's slot; none while the
// cursor's blink is off or the slot is empty.
Regions Cursor(const kirpich::IconLibraryState& ui, std::size_t icons, bool blinkOn, const TileAtlas& atlas,
               std::uint8_t ramp) {
    if (!blinkOn) {
        return {};
    }
    const retropp::Rgba8 ink = shadesOf(atlas, ramp)[0];
    if (ui.onSelector) {
        const std::string_view word = libraryWord(ui.library);
        return SelectionCorners("library-cursor", static_cast<float>(selectorLayout(ui.library).valueX - kSelectMargin),
                                static_cast<float>(kSelectorY - kSelectMargin),
                                static_cast<float>(static_cast<int>(word.size()) * kGlyph + 2 * kSelectMargin),
                                static_cast<float>(kGlyph + 2 * kSelectMargin), ink);
    }
    if (ui.cursor >= icons) {
        return {};
    }
    constexpr auto kSide = static_cast<float>(kSlotSide + 2 * kSelectMargin);
    return SelectionCorners("library-cursor", static_cast<float>(slotX(ui.cursor) - kSelectMargin),
                            static_cast<float>(slotY(ui.cursor) - kSelectMargin), kSide, kSide, ink);
}

// The question that is up.
retropp::DrawLayer Question(const kirpich::IconLibraryState& ui, bool blinkOn, const TileAtlas& atlas,
                            std::uint8_t ramp) {
    const bool deleting = ui.question == kirpich::IconLibraryQuestion::DELETE_ICON;
    return YesNoQuestion("icon-library-question", kHeading, deleting ? kDeleteFirstLine : kReplaceFirstLine,
                         deleting ? kDeleteSecondLine : kReplaceSecondLine, ui.answerYes, blinkOn, atlas, ramp);
}

}  // namespace

bool iconLibraryShown(kirpich::GameState state) noexcept {
    return state == kirpich::GameState::ICON_LIBRARY;
}

Layers IconLibraryScreen(const kirpich::IconLibraryState& ui, const IconLibrary& builtIn,
                         std::span<const IconSheet> customSheets, bool blinkOn, const TileAtlas& atlas,
                         std::uint8_t ramp) {
    const std::span<const IconSheet> sheets = sheetsOf(ui.library, builtIn, customSheets);
    return {
        BackgroundLayer("icon-library-backdrop", 0, Backdrop(atlas, ramp)),
        ui.question != kirpich::IconLibraryQuestion::NONE
            ? Question(ui, blinkOn, atlas, ramp)
            : SpriteLayer("icon-library", kLibraryContentZ,
                          {
                              BackButton(ui.mouseHere, atlas, ramp),
                              Glyphs(kHeading, kHeadingX, kHeadingY, kGlyph, atlas, ramp),
                              LibrarySelector(ui.library, atlas, ramp),
                              Grid(sheets, atlas, ramp),
                          },
                          LayerOptions{.regions = Cursor(ui, sheets.size(), blinkOn, atlas, ramp)}),
    };
}

}  // namespace kirpich::render
