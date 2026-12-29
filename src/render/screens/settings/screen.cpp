#include "render/screens/settings/screen.h"

#include "render/components/back_button.h"
#include "render/components/backdrop.h"
#include "render/components/background_layer.h"
#include "render/components/dmg_note.h"
#include "render/components/dmg_tint_note.h"
#include "render/components/glyphs.h"
#include "render/components/cell_grid.h"
#include "render/components/page_arrows.h"
#include "render/components/rotation_note.h"
#include "render/components/selector.h"
#include "render/components/sprite_layer.h"
#include "render/screens/settings/layout.h"
#include "systems/settings_screen.h"  // settingsRowLabel, settingsRowLocked, settingsRowReach, settingsPageTitle

namespace kirpich::render {

using namespace settings_screen;

namespace {

// The rows of page `page`, in the order the cursor walks them. Each is the shared selector with no option: its
// label on its line, and its right arrow while it opens a screen - a selector at the first of two places - or
// no arrow on a row that asks a question - a selector of one place. A locked row is the selector locked, its
// label dimmed.
Sprites SettingsRows(std::uint8_t page, const kirpich::Settings& s, bool overTwoPlayerRound, bool controlsLocked,
                     const TileAtlas& atlas, std::uint8_t ramp) {
    Sprites rows;
    for (std::uint8_t i = 0; i < kirpich::kSettingsRowCount; ++i) {
        const auto row = static_cast<kirpich::SettingsRow>(i);
        if (kirpich::settingsPageOf(row) != page) {
            continue;
        }
        const bool    opens = systems::settingsRowReach(row, s, overTwoPlayerRound, controlsLocked).right;
        const Sprites item  = Selector(optionRowLayout(systems::settingsRowLine(row)), systems::settingsRowLabel(row),
                                       {}, 0, opens ? 2 : 1,
                                       {.locked = systems::settingsRowLocked(row, s, overTwoPlayerRound,
                                                                             controlsLocked)},
                                       atlas,
                                       ramp);
        rows.insert(rows.end(), item.begin(), item.end());
    }
    return rows;
}

// Whether page `page` holds `row`.
bool pageHolds(std::uint8_t page, kirpich::SettingsRow row) {
    return kirpich::settingsPageOf(row) == page;
}

}  // namespace

bool settingsScreenShown(kirpich::GameState state) noexcept {
    return state == kirpich::GameState::SETTINGS;
}

Layers SettingsScreen(const kirpich::ScreenUiState& ui, const kirpich::Settings& s, bool overTwoPlayerRound,
                      bool controlsLocked, bool blinkOn, const TileAtlas& atlas, std::uint8_t ramp) {
    const std::uint8_t page        = kirpich::settingsPageOf(ui.settingsRow);
    const bool         displayPage = pageHolds(page, kirpich::SettingsRow::DISPLAY);
    const bool         palettePage = pageHolds(page, kirpich::SettingsRow::PALETTE);

    return {
        BackgroundLayer("settings-backdrop", 0, Backdrop(atlas, ramp)),
        SpriteLayer("settings-content", kContentZ, {
            // Every page has one above it: the page before, and above the first the About page.
            PageArrows("settings-page", /*up=*/true, page + 1 < kirpich::kSettingsPageCount, atlas, ramp),
            Glyphs(systems::settingsPageTitle(page), titleX(page), kTitleY, kPitch, atlas, ramp),
            SettingsRows(page, s, overTwoPlayerRound, controlsLocked, atlas, ramp),
            displayPage ? DmgNote(s, kDmgNoteX, kDmgNoteY, kPitch, atlas, ramp) : Sprites{},
            !palettePage                ? Sprites{}
            : kirpich::paletteLocked(s) ? DmgTintNote(s, kPaletteNoteX, kPaletteNoteY, kPitch, atlas, ramp)
                                        : RotationNote(s, kPaletteNoteX, kPaletteNoteY, kPitch, atlas, ramp),
            BackButton(ui.settingsMouseHere, atlas, ramp),
            blinkOn ? Glyphs("-", kCursorX, rowY(ui.settingsRow), kPitch, atlas, ramp) : Sprites{},
        }),
    };
}

}  // namespace kirpich::render
