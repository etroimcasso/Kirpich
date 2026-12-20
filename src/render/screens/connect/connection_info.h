#pragma once

// Where a host can be reached, as sprites: `address` over this copy's address, the port it listens on, and - for a
// host that wants one - `password` over the password, each at the connect screens' label column. Host Game's
// waiting screen draws it, and so does the page above a room host's lobby (render/screens/room/screen.h), at the
// same places.

#include <cstdint>
#include <optional>
#include <string_view>

#include "render/tile_atlas.h"
#include "render/types.h"

namespace kirpich::render {

// The address label at kOwnAddressLabelY and `address` under it, `port <port>` at kOwnPortY, and with `password`
// the password label at kOwnPasswordLabelY and the password under it, all from kLabelX (connect/layout.h).
[[nodiscard]] Sprites ConnectionInfo(std::string_view address, std::uint16_t port,
                                     std::optional<std::string_view> password, const TileAtlas& atlas,
                                     std::uint8_t ramp);

}  // namespace kirpich::render
