#include "assets/winner_pictures.h"

#include <array>
#include <cstddef>
#include <exception>
#include <optional>
#include <string_view>

#include <retropp/asset_registry.h>  // assetRoot
#include <retropp/user_files.h>
#include <spdlog/spdlog.h>

#include "assets/png_writer.h"
#include "render/face_pixels.h"  // gameplaySheet
#include "render/raised_arm_pixels.h"
#include "render/raised_hand_pixels.h"
#include "render/sheet_tile.h"  // linkCableSheet
#include "render/shoulders_pixels.h"
#include "state/player_profile.h"  // kTransparentPixel

namespace kirpich::assets {

namespace {

// Write `png` at `logical`.
void save(retropp::UserFiles& files, std::string_view logical, const std::vector<std::uint8_t>& png) {
    if (!files.write(logical, std::as_bytes(std::span{png}))) {
        spdlog::warn("{} could not be written to {}", logical, files.pathFor(logical).string());
        return;
    }
    spdlog::info("made {}", files.pathFor(logical).string());
}

// Make the shoulders `who` wears in `pose` from `sheet` and write them at `logical`.
void makeShoulders(retropp::UserFiles& files, std::string_view logical, render::Shoulders who,
                   render::ShouldersPose pose, const std::optional<retropp::LoadedImage>& sheet) {
    if (!sheet) {
        spdlog::warn("{} could not be made: there is no gameplay sheet to make it from", logical);
        return;
    }
    const std::optional<render::ShouldersPixels> pixels = render::shouldersFromSheet(*sheet, who, pose);
    if (!pixels) {
        spdlog::warn("{} could not be made: the gameplay sheet holds no face", logical);
        return;
    }
    save(files, logical, winnerPicturePng(*pixels, render::kShouldersWidth, render::kShouldersHeight));
}

// Make Mario's raised hand from the link-cable sheet and write it at `logical`.
void makeRaisedHand(retropp::UserFiles& files, std::string_view logical,
                    const std::optional<retropp::LoadedImage>& sheet) {
    if (!sheet) {
        spdlog::warn("{} could not be made: there is no link-cable sheet to make it from", logical);
        return;
    }
    const std::optional<render::RaisedHandPixels> pixels = render::raisedHandFromSheet(*sheet);
    if (!pixels) {
        spdlog::warn("{} could not be made: the link-cable sheet holds no hand", logical);
        return;
    }
    save(files, logical, winnerPicturePng(*pixels, render::kRaisedHandWidth, render::kRaisedHandHeight));
}

// Make Luigi's raised arm from the link-cable sheet and write it at `logical`.
void makeRaisedArm(retropp::UserFiles& files, std::string_view logical,
                   const std::optional<retropp::LoadedImage>& sheet) {
    if (!sheet) {
        spdlog::warn("{} could not be made: there is no link-cable sheet to make it from", logical);
        return;
    }
    const std::optional<render::RaisedArmPixels> pixels = render::raisedArmFromSheet(*sheet);
    if (!pixels) {
        spdlog::warn("{} could not be made: the link-cable sheet holds no arm", logical);
        return;
    }
    save(files, logical, winnerPicturePng(*pixels, render::kRaisedArmSide, render::kRaisedArmSide));
}

}  // namespace

std::vector<std::uint8_t> winnerPicturePng(std::span<const std::uint8_t> pixels, int width, int height) {
    std::array<PngColor, kirpich::kTransparentPixel + 1> palette{};
    for (std::size_t i = 0; i < std::size(kWinnerPicturePaletteGreys); ++i) {
        const std::uint8_t grey = kWinnerPicturePaletteGreys[i];
        palette[i]              = PngColor{.r = grey, .g = grey, .b = grey, .a = 255};
    }
    palette[kirpich::kTransparentPixel] = PngColor{.a = 0};
    return writeIndexedPng(std::vector<std::uint8_t>(pixels.begin(), pixels.end()), width, height, palette);
}

void ensureWinnerPicturesPresent() {
    try {
        retropp::UserFiles files = retropp::UserFiles::atPath(retropp::assetRoot());
        const bool mario       = files.exists("assets/gfx/default/mario-shoulders.png");
        const bool luigi       = files.exists("assets/gfx/default/luigi-shoulders.png");
        const bool luigiArmsUp = files.exists("assets/gfx/default/luigi-shoulders-arms-up.png");
        if (!mario || !luigi || !luigiArmsUp) {
            // Read and decoded once, for whichever of the three is missing.
            const std::optional<retropp::LoadedImage> sheet = render::gameplaySheet();
            if (!mario) {
                makeShoulders(files, "assets/gfx/default/mario-shoulders.png", render::Shoulders::MARIO,
                              render::ShouldersPose::STANDING, sheet);
            }
            if (!luigi) {
                makeShoulders(files, "assets/gfx/default/luigi-shoulders.png", render::Shoulders::LUIGI,
                              render::ShouldersPose::STANDING, sheet);
            }
            if (!luigiArmsUp) {
                makeShoulders(files, "assets/gfx/default/luigi-shoulders-arms-up.png", render::Shoulders::LUIGI,
                              render::ShouldersPose::ARMS_UP, sheet);
            }
        }
        const bool hand = files.exists("assets/gfx/default/mario-raised-hand.png");
        const bool arm  = files.exists("assets/gfx/default/luigi-raised-arm.png");
        if (!hand || !arm) {
            // Read and decoded once, for whichever of the two is missing.
            const std::optional<retropp::LoadedImage> sheet = render::linkCableSheet();
            if (!hand) {
                makeRaisedHand(files, "assets/gfx/default/mario-raised-hand.png", sheet);
            }
            if (!arm) {
                makeRaisedArm(files, "assets/gfx/default/luigi-raised-arm.png", sheet);
            }
        }
    } catch (const std::exception& error) {
        spdlog::warn("the big winner's pictures could not be made: {}", error.what());
    }
}

}  // namespace kirpich::assets
