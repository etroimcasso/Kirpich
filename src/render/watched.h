#pragma once

// A room's match as a watcher sees it: the screen its master relays (ScreenFrame, state/link_state.h), drawn.
//
// The frame is the master's displayed map's visible window and its forty objects, as the master's own
// background and sprite bridges read them (render/background.h, render/sprites.h), so these two draw them the
// same way: each cell and each object through the tile set the frame names and the watcher's own palette. What
// the master draws beside its map and its objects - the countdown, its own icon, the names on a result screen -
// is not in the frame; the watcher's screen adds what it shows of those (render/screens/room/spectate_screen.h).

#include <cstddef>
#include <cstdint>
#include <span>

#include "render/tile_atlas.h"
#include "render/types.h"
#include "state/display_state.h"  // TileSheet
#include "state/link_state.h"     // ScreenFrame

namespace kirpich::render {

// The tile set the frame's cells and objects are drawn from: ScreenFrame::sheet, or the gameplay art for a value
// that names no tile set.
[[nodiscard]] TileSheet watchedSheet(const ScreenFrame& frame) noexcept;

// The frame's map, row-major, kScreenCols across and kScreenRows down, each cell through the frame's tile set
// and the background palettes of `ramp`.
[[nodiscard]] Cells WatchedScreen(const ScreenFrame& frame, const TileAtlas& atlas, std::uint8_t ramp);

// The frame's objects, as the sprite bridge composes the object buffer (composeSprites): each entry that puts a
// pixel on the screen, at its place less the hardware's offsets, through the object palette its palette bit
// picks, flipped as it says; a lower entry drawn over a higher one. The entries `hidden` names are left out. Each
// is keyed `w<entry>.<tick>`: `tick` must increment once per simulation tick, so an object lands on its next
// place rather than gliding there.
[[nodiscard]] Sprites WatchedObjects(const ScreenFrame& frame, std::uint16_t tick, const TileAtlas& atlas,
                                     std::uint8_t ramp, std::span<const std::size_t> hidden = {});

}  // namespace kirpich::render
