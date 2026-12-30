#include "assets/window_icon.h"

#include <cstddef>
#include <stdexcept>

#include <SDL3/SDL_error.h>
#include <SDL3/SDL_pixels.h>
#include <SDL3/SDL_surface.h>
#include <SDL3/SDL_video.h>

#include <retropp/image.h>  // loadPngFromMemory

#include <spdlog/spdlog.h>

namespace kirpich::assets {

std::optional<WindowIcon> windowIconFromPng(std::span<const std::uint8_t> png) {
    retropp::LoadedImage image;
    try {
        image = retropp::loadPngFromMemory(png);
    } catch (const std::runtime_error&) {
        return std::nullopt;
    }

    const std::size_t count = static_cast<std::size_t>(image.width) * static_cast<std::size_t>(image.height);
    WindowIcon        icon{.width = image.width, .height = image.height, .rgba = {}};
    icon.rgba.reserve(count * 4);
    for (std::size_t i = 0; i < count; ++i) {
        if (image.kind == retropp::ImageColorKind::Rgba) {
            // 16 bits a channel: the high byte is the 8-bit value.
            const retropp::Rgba16& color = image.pixels[i];
            icon.rgba.insert(icon.rgba.end(), {static_cast<std::uint8_t>(color.r >> 8),
                                               static_cast<std::uint8_t>(color.g >> 8),
                                               static_cast<std::uint8_t>(color.b >> 8),
                                               static_cast<std::uint8_t>(color.a >> 8)});
        } else {
            // A grayscale PNG has no palette, so every index is past its end.
            const std::uint8_t index = image.indices[i];
            if (index >= image.palette.size()) {
                return std::nullopt;
            }
            const retropp::Rgba8& color = image.palette[index];
            icon.rgba.insert(icon.rgba.end(), {color.r, color.g, color.b, color.a});
        }
    }
    return icon;
}

bool setWindowIcon(SDL_Window* window, std::span<const std::uint8_t> png) {
    std::optional<WindowIcon> icon = windowIconFromPng(png);
    if (!icon) {
        spdlog::warn("The window icon is not a picture the game can read, so the window has none");
        return false;
    }
    SDL_Surface* const surface =
        SDL_CreateSurfaceFrom(icon->width, icon->height, SDL_PIXELFORMAT_RGBA32, icon->rgba.data(), icon->width * 4);
    if (surface == nullptr) {
        spdlog::warn("The window icon could not be made: {}", SDL_GetError());
        return false;
    }
    // SDL keeps a copy of the picture, so the surface goes as soon as it is set.
    const bool set = SDL_SetWindowIcon(window, surface);
    if (!set) {
        spdlog::warn("The window icon could not be set: {}", SDL_GetError());
    }
    SDL_DestroySurface(surface);
    return set;
}

}  // namespace kirpich::assets
