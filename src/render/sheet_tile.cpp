#include "render/sheet_tile.h"

#include <algorithm>
#include <exception>

#include <retropp/asset_registry.h>  // assetRoot
#include <spdlog/spdlog.h>

#include "render/tile_atlas.h"     // locateTile
#include "state/player_profile.h"  // kLightestShade

namespace kirpich::render {

std::optional<SheetTile> linkCableTile(const retropp::LoadedImage& sheet, std::uint8_t index) {
    const int  tilesPerRow = sheet.width / kSheetTileSide;
    const auto pixels      = static_cast<std::size_t>(sheet.width) * static_cast<std::size_t>(sheet.height);
    if (sheet.kind != retropp::ImageColorKind::Indexed || tilesPerRow == 0 || sheet.indices.size() < pixels) {
        return std::nullopt;
    }

    const TileLocation where = locateTile(index, TileSheet::MULTIPLAYER_BURAN);
    const int          tileX = where.cell % tilesPerRow * kSheetTileSide;
    const int          tileY = where.cell / tilesPerRow * kSheetTileSide;
    if (where.source != TileSource::MULTIPLAYER_BURAN || tileY + kSheetTileSide > sheet.height) {
        return std::nullopt;
    }

    SheetTile tile{};
    for (int row = 0; row < kSheetTileSide; ++row) {
        for (int col = 0; col < kSheetTileSide; ++col) {
            const auto from = static_cast<std::size_t>((tileY + row) * sheet.width + tileX + col);
            tile[static_cast<std::size_t>(row * kSheetTileSide + col)] =
                std::min(sheet.indices[from], kirpich::kLightestShade);
        }
    }
    return tile;
}

std::optional<retropp::LoadedImage> linkCableSheet() {
    try {
        return retropp::loadPng(retropp::assetRoot() / "assets/gfx/default/multiplayerandburan.png");
    } catch (const std::exception& error) {
        spdlog::warn("Could not read the sheet the big winner is on: {}", error.what());
        return std::nullopt;
    }
}

}  // namespace kirpich::render
