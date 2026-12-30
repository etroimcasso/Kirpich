#pragma once

// The icon the game gives its window on Linux, where an executable carries none and the desktop shows the one the
// window is given. macOS shows the bundle's icon and Windows the executable's, so the window is given one on Linux
// alone (src/main.cpp). The picture is app-icon/linux/kirpich-window-icon.png, made by scripts/make-app-icons.sh and
// baked into the binary.
//
// Setting it is a direct SDL call, which the port makes where the engine has no opinion.

#include <cstdint>
#include <optional>
#include <span>
#include <vector>

struct SDL_Window;

namespace kirpich::assets {

// A picture as SDL takes an icon: `width` x `height` pixels, four bytes each - red, green, blue, alpha - row after
// row from the top, which is SDL_PIXELFORMAT_RGBA32.
struct WindowIcon {
    int                       width  = 0;
    int                       height = 0;
    std::vector<std::uint8_t> rgba;

    bool operator==(const WindowIcon&) const = default;
};

// The picture in `png`: a truecolor PNG, with or without alpha, 16-bit channels by their high byte, or a paletted
// one through its palette and the palette's alphas. Nothing when `png` is not a PNG, cannot be decoded, is grayscale,
// or names a color its palette does not hold.
[[nodiscard]] std::optional<WindowIcon> windowIconFromPng(std::span<const std::uint8_t> png);

// Give `window` the icon in `png`. Answers whether it was set; a picture that cannot be read, or one SDL refuses, is
// logged and leaves the window as it was.
bool setWindowIcon(SDL_Window* window, std::span<const std::uint8_t> png);

}  // namespace kirpich::assets
