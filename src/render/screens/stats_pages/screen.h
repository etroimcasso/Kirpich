#pragma once

// The statistics pages, as the layers they are: the paged readout every row of the statistics screen but
// the achievements opens.
//
// A backdrop of tiles, and over it the paged readout's frame (PageFrame, render/screens/page/page_frame.h) -
// the page's heading, the page arrows and the back arrow while the mouse is over the picture - then the
// branch's picker and the page's figures, or its pieces grid on a pieces page
// (render/screens/stats_pages/stats_pages.h). Which branch and which page are up are ScreenUiState's; every
// figure is worked out from the statistics as the frame is drawn.

#include <cstddef>
#include <cstdint>

#include <kirpich/game_state.h>

#include "render/tile_atlas.h"
#include "render/types.h"
#include "state/screen_ui_state.h"
#include "state/stats_state.h"

namespace kirpich::render {

// Whether `state` draws through StatsPagesScreen: STATS_PAGE.
[[nodiscard]] bool statsPagesShown(kirpich::GameState state) noexcept;

// The page ScreenUiState::statsPage of the branch ScreenUiState::statsBranch names. `achievementsUnlocked` and
// `achievementsTotal` are how much of the achievement set has been earned; `blinkOn` is the picker cursor's
// blink phase.
[[nodiscard]] Layers StatsPagesScreen(const kirpich::ScreenUiState& ui, const kirpich::StatsState& stats,
                                      std::size_t achievementsUnlocked, std::size_t achievementsTotal, bool blinkOn,
                                      const TileAtlas& atlas, std::uint8_t ramp);

}  // namespace kirpich::render
