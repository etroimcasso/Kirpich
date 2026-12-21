#include "render/two_player_pause.h"

#include <cstddef>

#include <kirpich/char_tile.h>

#include "render/components/tile_layer.h"
#include "state/display_state.h"  // BackgroundMap, TileSheet
#include "systems/gameplay.h"     // stampPauseMessage, stampSettingsHint, stampRoomHint
#include "systems/picture.h"      // twoPlayerRoundOnScreen

namespace kirpich::render {

namespace {

constexpr auto kBlank = static_cast<std::uint8_t>(CharTile::SPACE);

retropp::TileCell cellOf(std::uint8_t tile, const TileAtlas& atlas, std::uint8_t ramp) {
    const ResolvedTile art = resolveTile(tile, TileSheet::GAMEPLAY, atlas, ramp);
    return retropp::TileCell{.atlas = art.atlas, .tile = art.cell, .palette = art.palette};
}

// The scroll that puts a grid's top left corner on a cell of the screen.
retropp::LayerScroll at(int col, int row) {
    return {.x = -col * kSpriteSizePx, .y = -row * kSpriteSizePx};
}

}  // namespace

bool twoPlayerPauseShown(const systems::GameContext& game) noexcept {
    return game.flow.paused && systems::twoPlayerRoundOnScreen(game);
}

Cells PausedField(bool canContinue, bool roomHint, bool mouseHere, const TileAtlas& atlas, std::uint8_t ramp) {
    // Stamped into a blank map by the calls that write the one-player paused screen, and read back.
    BackgroundMap map{};
    for (auto& row : map) {
        row.fill(kBlank);
    }
    if (canContinue) {
        systems::stampPauseMessage(map, mouseHere);
    }
    systems::stampSettingsHint(map, mouseHere);
    if (roomHint) {
        systems::stampRoomHint(map);
    }

    Cells cells;
    cells.reserve(static_cast<std::size_t>(kPlayingFieldRows) * kPlayingFieldCols);
    for (std::size_t row = 0; row < kPlayingFieldRows; ++row) {
        for (std::size_t col = 0; col < kPlayingFieldCols; ++col) {
            cells.push_back(cellOf(map[row][kPlayingFieldOriginCol + col], atlas, ramp));
        }
    }
    return cells;
}

Layers TwoPlayerPauseScreen(bool canContinue, bool roomHint, bool mouseHere, const TileAtlas& atlas,
                            std::uint8_t ramp) {
    return {
        TileLayer("pause-field", kTwoPlayerPauseZ, PausedField(canContinue, roomHint, mouseHere, atlas, ramp),
                  kPlayingFieldCols, kPlayingFieldRows,
                  {.scroll = at(static_cast<int>(kPlayingFieldOriginCol), 0)}),
        TileLayer("pause-preview", kTwoPlayerPauseZ,
                  Cells(static_cast<std::size_t>(kPreviewBoxWidth * kPreviewBoxHeight),
                        cellOf(kBlank, atlas, ramp)),
                  kPreviewBoxWidth, kPreviewBoxHeight,
                  {.scroll = at(kPreviewBoxCol, kPreviewBoxRow)}),
    };
}

}  // namespace kirpich::render
