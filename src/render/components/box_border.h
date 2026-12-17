#pragma once

// A rectangle's outline: four filled bars, one along each side, inside the box.
//
// The bars are regions rather than sprites, so no tile has to exist for them and the box can be any size.
// They fill the layer they are given to (LayerOptions::regions).

#include <string_view>

#include <retropp/palette.h>  // Rgba8

#include "render/types.h"

namespace kirpich::render {

// The outline of the box at (`x`, `y`) of the given size, its bars `thickness` pixels wide and named
// `<keyStem>-top`, `<keyStem>-bottom`, `<keyStem>-left` and `<keyStem>-right`. The side bars stand between
// the top and the bottom one, so no pixel is filled twice.
[[nodiscard]] Regions BoxBorder(std::string_view keyStem, float x, float y, float w, float h,
                                float thickness, retropp::Rgba8 color);

}  // namespace kirpich::render
