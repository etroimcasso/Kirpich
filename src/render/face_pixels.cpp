#include "render/face_pixels.h"

#include <algorithm>
#include <cstddef>
#include <exception>

#include <retropp/asset_registry.h>  // assetRoot
#include <spdlog/spdlog.h>

#include "render/tile_atlas.h"  // locateTile

namespace kirpich::render {

namespace {

constexpr int kTileSide = 8;

}  // namespace

std::optional<kirpich::ProfileIcon> faceFromSheet(const retropp::LoadedImage&     sheet,
                                                  const std::array<OamObject, 4>& objects) {
    const int tilesPerRow = sheet.width / kTileSide;
    const auto pixels =
        static_cast<std::size_t>(sheet.width) * static_cast<std::size_t>(sheet.height);
    if (sheet.kind != retropp::ImageColorKind::Indexed || tilesPerRow == 0 ||
        sheet.indices.size() < pixels) {
        return std::nullopt;
    }

    kirpich::ProfileIcon icon = blankProfileIcon();
    const OamObject& corner = objects.front();
    for (const OamObject& object : objects) {
        const TileLocation where = locateTile(object.tile, TileSheet::GAMEPLAY);
        const int          tileX = where.cell % tilesPerRow * kTileSide;
        const int          tileY = where.cell / tilesPerRow * kTileSide;
        const int          left  = object.x - corner.x;
        const int          top   = object.y - corner.y;
        if (where.source != TileSource::GAMEPLAY || tileY + kTileSide > sheet.height || left < 0 ||
            top < 0 || left + kTileSide > kProfileIconSide || top + kTileSide > kProfileIconSide) {
            return std::nullopt;
        }

        for (int row = 0; row < kTileSide; ++row) {
            for (int col = 0; col < kTileSide; ++col) {
                const int  readCol = object.xflip ? kTileSide - 1 - col : col;
                const auto from    = static_cast<std::size_t>((tileY + row) * sheet.width + tileX + readCol);
                const auto to      = static_cast<std::size_t>((top + row) * kProfileIconSide + left + col);
                icon[to]           = std::min(sheet.indices[from], kLightestShade);
            }
        }
    }
    return icon;
}

std::optional<retropp::LoadedImage> gameplaySheet() {
    try {
        return retropp::loadPng(retropp::assetRoot() / "assets/gfx/default/configandgameplay.png");
    } catch (const std::exception& error) {
        spdlog::warn("Could not read the sheet the faces are on: {}", error.what());
        return std::nullopt;
    }
}

std::optional<kirpich::ProfileIcon> marioFacePixels() {
    const std::optional<retropp::LoadedImage> sheet = gameplaySheet();
    return sheet ? faceFromSheet(*sheet, kMarioFaceObjects) : std::nullopt;
}

}  // namespace kirpich::render
