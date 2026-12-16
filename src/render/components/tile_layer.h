#pragma once

// A tile layer with a grid of its own size, from the cells a component returned.
//
// It is the aggregate for tiles that are not a whole screen: hand it what a component produced and the
// grid's size, and it gives back the layer that draws it. `options.scroll` places the grid: a scroll of
// {-160, 0} puts its top left corner at pixel (160, 0). Outside the grid the layer draws nothing, and
// what is beneath it shows. The engine reads a layer's content as a span while it draws the frame, so
// the layer keeps what it was handed, under its own key, until it is handed a new set next frame.

#include <cstdint>
#include <string_view>

#include <retropp/draw_state.h>  // DrawLayer

#include "render/types.h"

namespace kirpich::render {

// `cells` is row-major, `widthInTiles` across and `heightInTiles` down. `options` is everything a layer
// carries beyond its name, its depth and what is on it, and passes straight through. The layer is sized
// to the Game Boy's picture; the host sizes it to the picture it draws into (placeInPicture,
// render/picture.h).
[[nodiscard]] retropp::DrawLayer TileLayer(std::string_view key, std::int32_t z, Cells cells,
                                           int widthInTiles, int heightInTiles,
                                           LayerOptions options = {});

}  // namespace kirpich::render
