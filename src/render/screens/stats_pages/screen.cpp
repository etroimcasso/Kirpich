#include "render/screens/stats_pages/screen.h"

#include <algorithm>

#include "render/components/backdrop.h"
#include "render/components/background_layer.h"
#include "render/components/sprite_layer.h"
#include "render/screens/page/layout.h"  // kContentZ
#include "render/screens/page/page_frame.h"
#include "render/screens/stats_pages/stats_pages.h"

namespace kirpich::render {

bool statsPagesShown(kirpich::GameState state) noexcept {
    return state == kirpich::GameState::STATS_PAGE;
}

Layers StatsPagesScreen(const kirpich::ScreenUiState& ui, const kirpich::StatsState& stats,
                        std::size_t achievementsUnlocked, std::size_t achievementsTotal, bool blinkOn,
                        const TileAtlas& atlas, std::uint8_t ramp) {
    const systems::StatsBranch branch = systems::statsBranchOf(ui.statsBranch);
    const std::size_t          count  = systems::statsPageCount(branch);
    const std::size_t          page   = std::min<std::size_t>(ui.statsPage, count - 1);

    return {
        BackgroundLayer("stats-pages-backdrop", 0, Backdrop(atlas, ramp)),
        SpriteLayer("stats-pages-content", page_screen::kContentZ, {
            PageFrame("stats-page", systems::statsPageTitle(branch, page), page, count, ui.pageMouseHere, atlas,
                      ramp),
            StatsPicker(ui, stats, branch, blinkOn, atlas, ramp),
            StatsPage(ui, stats, branch, page, achievementsUnlocked, achievementsTotal, atlas, ramp),
        }),
    };
}

}  // namespace kirpich::render
