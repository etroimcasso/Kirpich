#include "render/watched.h"

#include <algorithm>
#include <string>

#include "render/background.h"  // kVisibleCols, kVisibleRows
#include "render/sprites.h"     // kSpriteScreenOffsetX, kSpriteScreenOffsetY, onScreen

namespace kirpich::render {

static_assert(kScreenCols == kVisibleCols && kScreenRows == kVisibleRows,
              "a watched screen is the window the background bridge draws");

TileSheet watchedSheet(const ScreenFrame& frame) noexcept {
    const auto sheet = static_cast<TileSheet>(frame.sheet);
    switch (sheet) {
        case TileSheet::COPYRIGHT_TITLE:
        case TileSheet::GAMEPLAY:
        case TileSheet::MULTIPLAYER_BURAN:
            return sheet;
    }
    return TileSheet::GAMEPLAY;
}

Cells WatchedScreen(const ScreenFrame& frame, const TileAtlas& atlas, std::uint8_t ramp) {
    const TileSheet sheet = watchedSheet(frame);
    Cells           cells;
    cells.reserve(kScreenCells);
    for (const std::uint8_t tile : frame.cells) {
        const ResolvedTile art = resolveTile(tile, sheet, atlas, ramp);
        cells.push_back(retropp::TileCell{.atlas = art.atlas, .tile = art.cell, .palette = art.palette});
    }
    return cells;
}

Sprites WatchedObjects(const ScreenFrame& frame, std::uint16_t tick, const TileAtlas& atlas, std::uint8_t ramp,
                       std::span<const std::size_t> hidden) {
    const TileSheet sheet = watchedSheet(frame);
    Sprites         sprites;
    for (std::size_t i = 0; i < kScreenObjects; ++i) {
        if (std::find(hidden.begin(), hidden.end(), i) != hidden.end()) {
            continue;
        }
        const int x = static_cast<int>(frame.objectX[i]) - kSpriteScreenOffsetX;
        const int y = static_cast<int>(frame.objectY[i]) - kSpriteScreenOffsetY;
        if (!onScreen(x, y)) {
            continue;
        }
        const ResolvedTile art = resolveSpriteTile(frame.objectTile[i], sheet, frame.objectPalette1[i], atlas, ramp);
        sprites.push_back(retropp::Sprite{
            .key     = "w" + std::to_string(i) + "." + std::to_string(tick),
            .x       = x,
            .y       = y,
            .z       = static_cast<std::int32_t>(kScreenObjects - 1 - i),
            .atlas   = art.atlas,
            .tile    = art.cell,
            .palette = art.palette,
            .flipX   = frame.objectXflip[i],
            .flipY   = frame.objectYflip[i],
        });
    }
    return sprites;
}

}  // namespace kirpich::render
