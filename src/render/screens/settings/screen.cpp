#include "render/screens/settings/screen.h"

#include "render/components/back_button.h"
#include "render/components/backdrop.h"
#include "render/components/background_layer.h"
#include "render/components/dmg_note.h"
#include "render/components/dmg_tint_note.h"
#include "render/components/glyphs.h"
#include "render/components/option_row.h"
#include "render/components/page_arrows.h"
#include "render/components/rotation_note.h"
#include "render/components/sprite_layer.h"
#include "render/screens/settings/layout.h"
#include "systems/settings_screen.h"  // settingsRowLabel, settingsRowLocked, settingsRowReach, settingsPageTitle

namespace kirpich::render {

using namespace settings_screen;

namespace {

// The rows of page `page`, in the order the cursor walks them: each its label on its line, and its right arrow
// while it opens a screen; a locked row its label dimmed.
Sprites SettingsRows(std::uint8_t page, const kirpich::Settings& s, bool overTwoPlayerRound,
                     const TileAtlas& atlas, std::uint8_t ramp) {
    Sprites rows;
    for (std::uint8_t i = 0; i < kirpich::kSettingsRowCount; ++i) {
        const auto row = static_cast<kirpich::SettingsRow>(i);
        if (kirpich::settingsPageOf(row) != page) {
            continue;
        }
        const std::size_t line = systems::settingsRowLine(row);
        const Sprites     item =
            systems::settingsRowLocked(row, s, overTwoPlayerRound)
                ? DimOptionRow(systems::settingsRowLabel(row), {}, line, atlas, ramp)
                : OptionRow(systems::settingsRowLabel(row), {}, line, /*left=*/false,
                            systems::settingsRowReach(row, s, overTwoPlayerRound).right, atlas, ramp);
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
                      bool blinkOn, const TileAtlas& atlas, std::uint8_t ramp) {
    const std::uint8_t page        = kirpich::settingsPageOf(ui.settingsRow);
    const bool         displayPage = pageHolds(page, kirpich::SettingsRow::DISPLAY);
    const bool         palettePage = pageHolds(page, kirpich::SettingsRow::PALETTE);

    return {
        BackgroundLayer("settings-backdrop", 0, Backdrop(atlas, ramp)),
        SpriteLayer("settings-content", kContentZ, {
            PageArrows("settings-page", page > 0, page + 1 < kirpich::kSettingsPageCount, atlas, ramp),
            Glyphs(systems::settingsPageTitle(page), titleX(page), kTitleY, kPitch, atlas, ramp),
            SettingsRows(page, s, overTwoPlayerRound, atlas, ramp),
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
