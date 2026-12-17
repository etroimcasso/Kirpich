#include "assets/shoulders.h"

#include <array>
#include <cstddef>
#include <exception>
#include <optional>
#include <span>
#include <string_view>

#include <retropp/asset_registry.h>  // assetRoot
#include <retropp/user_files.h>
#include <spdlog/spdlog.h>

#include "assets/png_writer.h"
#include "render/face_pixels.h"  // gameplaySheet

namespace kirpich::assets {

namespace {

// Make one picture from `sheet` and write it at `logical`, unless it is there already.
void ensureOne(retropp::UserFiles& files, std::string_view logical, render::Shoulders who,
               const std::optional<retropp::LoadedImage>& sheet) {
    if (!sheet) {
        spdlog::warn("{} could not be made: there is no gameplay sheet to make it from", logical);
        return;
    }
    const std::optional<render::ShouldersPixels> pixels = render::shouldersFromSheet(*sheet, who);
    if (!pixels) {
        spdlog::warn("{} could not be made: the gameplay sheet holds no face", logical);
        return;
    }
    const std::vector<std::uint8_t> png = shouldersPng(*pixels);
    if (!files.write(logical, std::as_bytes(std::span{png}))) {
        spdlog::warn("{} could not be written to {}", logical, files.pathFor(logical).string());
        return;
    }
    spdlog::info("made {}", files.pathFor(logical).string());
}

}  // namespace

std::vector<std::uint8_t> shouldersPng(const render::ShouldersPixels& pixels) {
    std::array<PngColor, kirpich::kTransparentPixel + 1> palette{};
    for (std::size_t i = 0; i < std::size(kShouldersPaletteGreys); ++i) {
        const std::uint8_t grey = kShouldersPaletteGreys[i];
        palette[i]              = PngColor{.r = grey, .g = grey, .b = grey, .a = 255};
    }
    palette[kirpich::kTransparentPixel] = PngColor{.a = 0};
    return writeIndexedPng(std::vector<std::uint8_t>(pixels.begin(), pixels.end()), render::kShouldersWidth,
                           render::kShouldersHeight, palette);
}

void ensureShouldersPresent() {
    try {
        retropp::UserFiles files = retropp::UserFiles::atPath(retropp::assetRoot());
        const bool mario = files.exists("assets/gfx/default/mario-shoulders.png");
        const bool luigi = files.exists("assets/gfx/default/luigi-shoulders.png");
        if (mario && luigi) {
            return;
        }
        // Read and decoded once, for whichever of the two is missing.
        const std::optional<retropp::LoadedImage> sheet = render::gameplaySheet();
        if (!mario) {
            ensureOne(files, "assets/gfx/default/mario-shoulders.png", render::Shoulders::MARIO, sheet);
        }
        if (!luigi) {
            ensureOne(files, "assets/gfx/default/luigi-shoulders.png", render::Shoulders::LUIGI, sheet);
        }
    } catch (const std::exception& error) {
        spdlog::warn("the shoulders pictures could not be made: {}", error.what());
    }
}

}  // namespace kirpich::assets
