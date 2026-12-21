#pragma once

// The About page, as the layers it is: the backdrop the settings screens share, and over it the heading
// `about` where every settings heading stands, the lines below it centered one to a row from the row the
// enhancement screens' switch stands on, and the down arrow back to the settings screen.
//
// The lines are the game's name, its version, the copyright and the license (aboutLines). The version is
// handed in, because it is the build's (KIRPICH_VERSION, set from the project's version in CMake).

#include <array>
#include <cstdint>
#include <string>
#include <string_view>

#include "render/tile_atlas.h"
#include "render/types.h"

namespace kirpich::render {

// The page's lines, top to bottom, for the version `version`; an empty line is a row left blank.
[[nodiscard]] std::array<std::string, 9> aboutLines(std::string_view version);

// The page for the build's `version`.
[[nodiscard]] Layers AboutScreen(std::string_view version, const TileAtlas& atlas, std::uint8_t ramp);

}  // namespace kirpich::render
