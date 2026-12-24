#include "render/screens/icon_library/screen.h"

#include <cstddef>
#include <span>
#include <string>
#include <string_view>
#include <utility>

#include "render/components/arrow.h"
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

// The sheets of a set.
std::span<const IconSheet> sheetsOf(kirpich::IconLibraryChoice choice, const IconLibrary& builtIn,
                                    std::span<const IconSheet> customSheets) {
    return choice == kirpich::IconLibraryChoice::CUSTOM ? customSheets : std::span<const IconSheet>(builtIn.sheets);
}

// The sets screen's content: the heading, the two rows, and the cursor before the one it is on while `blinkOn`.
retropp::DrawLayer Sets(const kirpich::IconLibraryState& ui, bool blinkOn, const TileAtlas& atlas,
                        std::uint8_t ramp) {
    return SpriteLayer("icon-library", kLibraryContentZ,
                       {
                           BackButton(ui.mouseHere, atlas, ramp),
                           Glyphs(kHeading, centeredX(kHeading), kHeadingY, kGlyph, atlas, ramp),
                           Glyphs(kBuiltInWord, kSetRowX, setRowY(kirpich::IconLibraryChoice::BUILT_IN), kGlyph,
                                  atlas, ramp),
                           Glyphs(kCustomWord, kSetRowX, setRowY(kirpich::IconLibraryChoice::CUSTOM), kGlyph, atlas,
                                  ramp),
                           blinkOn ? Glyphs(kSetCursor, kSetCursorX, setRowY(ui.library), kGlyph, atlas, ramp)
                                   : Sprites{},
                       });
}

// The page of the set that holds the cursor, each icon in its slot.
Sprites Page(std::span<const IconSheet> sheets, std::size_t page, const TileAtlas& atlas, std::uint8_t ramp) {
    Sprites           out;
    const std::size_t first = page * kPageIcons;
    for (std::size_t slot = 0; slot < kPageIcons && first + slot < sheets.size(); ++slot) {
        const Sprites icon = ProfileIcon("library-icon-" + std::to_string(slot), slotX(slot), slotY(slot),
                                         sheets[first + slot], atlas, ramp);
        out.insert(out.end(), icon.begin(), icon.end());
    }
    return out;
}

// The arrow over the icons while a page lies above, and the one under them while one lies below.
Sprites GridArrows(std::size_t page, std::size_t pages, const TileAtlas& atlas, std::uint8_t ramp) {
    Sprites out;
    if (page > 0) {
        out = Arrow("library-page-up", kPageArrowX, kPageUpArrowY, ArrowDirection::UP, kPageArrowZ, atlas, ramp);
    }
    if (page + 1 < pages) {
        const Sprites down =
            Arrow("library-page-down", kPageArrowX, kPageDownArrowY, ArrowDirection::DOWN, kPageArrowZ, atlas, ramp);
        out.insert(out.end(), down.begin(), down.end());
    }
    return out;
}

// The brackets around the cursor's icon; none while the cursor's blink is off or the set is empty.
Regions Cursor(const kirpich::IconLibraryState& ui, std::size_t icons, bool blinkOn, const TileAtlas& atlas,
               std::uint8_t ramp) {
    if (!blinkOn || ui.cursor >= icons) {
        return {};
    }
    const std::size_t slot  = ui.cursor % kPageIcons;
    constexpr auto    kSide = static_cast<float>(kSlotSide + 2 * kSelectMargin);
    return SelectionCorners("library-cursor", static_cast<float>(slotX(slot) - kSelectMargin),
                            static_cast<float>(slotY(slot) - kSelectMargin), kSide, kSide, shadesOf(atlas, ramp)[0]);
}

// The grid's content: the set's name, the page, its arrows and the brackets.
retropp::DrawLayer Grid(const kirpich::IconLibraryState& ui, std::span<const IconSheet> sheets, bool blinkOn,
                        const TileAtlas& atlas, std::uint8_t ramp) {
    const std::string_view word = libraryWord(ui.library);
    const std::size_t      page = pageOf(ui.cursor);
    return SpriteLayer("icon-library", kLibraryContentZ,
                       {
                           BackButton(ui.mouseHere, atlas, ramp),
                           Glyphs(word, centeredX(word), kHeadingY, kGlyph, atlas, ramp),
                           Page(sheets, page, atlas, ramp),
                           GridArrows(page, pageCount(sheets.size()), atlas, ramp),
                       },
                       LayerOptions{.regions = Cursor(ui, sheets.size(), blinkOn, atlas, ramp)});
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
    retropp::DrawLayer backdrop = BackgroundLayer("icon-library-backdrop", 0, Backdrop(atlas, ramp));
    if (ui.question != kirpich::IconLibraryQuestion::NONE) {
        return {std::move(backdrop), Question(ui, blinkOn, atlas, ramp)};
    }
    if (ui.view == kirpich::IconLibraryView::SETS) {
        return {std::move(backdrop), Sets(ui, blinkOn, atlas, ramp)};
    }
    return {std::move(backdrop), Grid(ui, sheetsOf(ui.library, builtIn, customSheets), blinkOn, atlas, ramp)};
}

}  // namespace kirpich::render
