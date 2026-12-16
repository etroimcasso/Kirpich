#pragma once

// The arrows that say there is another screen or another page in a direction, for the screens drawn
// into the background map: the settings screen's pages, a carousel's options, a list's rows past its
// window, and a statistics branch's pages.
//
// Each is the pair PageArrows draws (render/components/page_arrows.h) - the game's own selector tile
// turned a quarter turn, at the shared column, one above the heading and one below the body - with
// the conditions and the name that screen gives them. An arrow is drawn only where there is somewhere
// to go that way, so the ends of a range are visible rather than something a player finds by
// pressing.
//
// Beside them, the settings screen's notes: the words "(dmg mode)" under its display row while the
// DMG look is not off, and under its palette row either "(dmg tint)" while the look's tint holds the
// palette or "(rotating)" while a round's palette follows its level - and the label of every locked row,
// drawn dimmed.

#include <cstddef>
#include <cstdint>
#include <vector>

#include <retropp/draw_state.h>  // Sprite

#include "render/components/option_row.h"  // optionPixels
#include "render/tile_atlas.h"             // TileAtlas
#include "state/screen_ui_state.h"         // ScreenUiState
#include "state/settings.h"                // Settings
#include "systems/settings_screen.h"       // kLabelCol, settingsRowLine

namespace kirpich::render {

// Where the settings screen's DMG note stands: from the label column, on the empty line under the
// display row, as the rotation note stands under the palette row.
inline constexpr int kSettingsDmgNoteX = optionPixels(systems::kLabelCol);
inline constexpr int kSettingsDmgNoteY =
    optionPixels(systems::settingsRowLine(kirpich::SettingsRow::DISPLAY) + 1);

// The settings screen's DMG note (render/components/dmg_note.h), at kSettingsDmgNoteX/Y through the
// ramp's dim font palette: drawn while the page shown is the one holding the display row and the DMG
// look is not OFF, and nothing otherwise. Append it to the composed sprites as settingsPageArrows is.
[[nodiscard]] std::vector<retropp::Sprite> settingsDmgNote(const kirpich::ScreenUiState& ui,
                                                           const kirpich::Settings&      s,
                                                           std::uint8_t                  ramp,
                                                           const TileAtlas&              atlas);

// Where the settings screen's palette notes stand - the rotation note, or the DMG tint note in its
// place: from the label column, on the empty line under the palette row. The palette row's label and
// its arrow leave nine cells between them, and a note takes ten, so it stands on the next line rather
// than beside the label.
inline constexpr int kSettingsRotationNoteX = optionPixels(systems::kLabelCol);
inline constexpr int kSettingsRotationNoteY =
    optionPixels(systems::settingsRowLine(kirpich::SettingsRow::PALETTE) + 1);

// The settings screen's rotation note (render/components/rotation_note.h), at
// kSettingsRotationNoteX/Y through the ramp's dim font palette: drawn while the page shown is the one
// holding the palette row and Settings::paletteRotation is not OFF, and nothing otherwise - nor while
// the palette is locked (paletteLocked, state/settings.h), when the DMG tint note stands there instead.
// Append it to the composed sprites as settingsPageArrows is.
[[nodiscard]] std::vector<retropp::Sprite> settingsRotationNote(const kirpich::ScreenUiState& ui,
                                                                const kirpich::Settings&      s,
                                                                std::uint8_t                  ramp,
                                                                const TileAtlas&              atlas);

// The settings screen's DMG tint note (render/components/dmg_tint_note.h), at kSettingsRotationNoteX/Y
// through the ramp's dim font palette: drawn while the page shown is the one holding the palette row
// and the palette is locked, and nothing otherwise. Append it as settingsRotationNote is.
[[nodiscard]] std::vector<retropp::Sprite> settingsDmgTintNote(const kirpich::ScreenUiState& ui,
                                                               const kirpich::Settings&      s,
                                                               std::uint8_t                  ramp,
                                                               const TileAtlas&              atlas);

// The labels of the locked rows on the page shown (settingsRowLocked, systems/settings_screen.h),
// dimmed (DimGlyphs), each where the screen would write it - the label column of its row's line; nothing
// while no row there is locked. The screen leaves a locked row's label out of the map, so this is the
// label then, not a second one over it. `overTwoPlayerRound` is whether the screen is over a two-player
// round (settingsOverTwoPlayerRound, systems/picture.h).
[[nodiscard]] std::vector<retropp::Sprite> settingsLockedLabels(const kirpich::ScreenUiState& ui,
                                                                const kirpich::Settings&      s,
                                                                bool             overTwoPlayerRound,
                                                                std::uint8_t     ramp,
                                                                const TileAtlas& atlas);

// The settings screen's page arrows, named `settings-page-up` / `settings-page-down`: up while a page
// precedes the one shown, down while one follows it. Append the result to the sprites the object
// buffer produced, before they are wrapped as the frame's sprite layer.
[[nodiscard]] std::vector<retropp::Sprite> settingsPageArrows(const kirpich::ScreenUiState& ui,
                                                              std::uint8_t ramp,
                                                              const TileAtlas& atlas);

// A carousel screen's two option arrows, the same sprite the page arrows are: up above the title
// when an option precedes the shown one, down below the body when one follows it
// (src/systems/carousel_screen.h says why the up arrow must sit above the title). With one option
// neither is drawn - the ends of a range are visible rather than something a player finds by
// pressing.
[[nodiscard]] std::vector<retropp::Sprite> carouselArrows(const kirpich::ScreenUiState& ui,
                                                          std::uint8_t ramp, const TileAtlas& atlas,
                                                          std::size_t optionCount);

// A list screen's two end indicators, the same sprite again: up when there is list above the window,
// down when there is list below it (src/systems/list_screen.h). A list that fits the window draws
// neither - the ends of a range are visible rather than something a player finds by pressing.
//
// How long the list is comes from ScreenUiState, recorded by the screen as it painted, because an
// instance's row count is a seam the render bridge cannot reach.
[[nodiscard]] std::vector<retropp::Sprite> listArrows(const kirpich::ScreenUiState& ui,
                                                      std::uint8_t ramp, const TileAtlas& atlas);

// A paged screen's two page arrows, the same sprite once more: up when there is a page before the one
// shown, down when there is one after it (src/systems/page_screen.h). A branch with a single page
// draws neither.
//
// How many pages the branch holds comes from ScreenUiState, recorded by the screen as it painted,
// because an instance's page count is a seam the render bridge cannot reach.
[[nodiscard]] std::vector<retropp::Sprite> statsPageArrows(const kirpich::ScreenUiState& ui,
                                                           std::uint8_t     ramp,
                                                           const TileAtlas& atlas);

}  // namespace kirpich::render
