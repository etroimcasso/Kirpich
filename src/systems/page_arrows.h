#pragma once

// The two page arrows, for the mouse: where a click finds each one.
//
// Every screen that has page arrows stands them in the same two places, one above the heading and one below the
// body, each an eight-pixel square on the screen's center column (PageArrows, render/components/page_arrows.h). A
// screen's handler asks these whether a click landed on one, and does what that arrow says on that screen - turn to
// the page before or after, show the option before or after, walk the list up or down. A click on an arrow the
// screen is not drawing does nothing; the handler checks that, because only it knows whether there is somewhere to
// go that way.
//
// It draws nothing; its picture is the PageArrows component, handed the same two places. The settings screen, the
// DMG screen, the carousels, the list and the paged readout use it.

#include "render/components/page_arrows.h"  // kPageArrowX, kPageUpArrowY, kPageDownArrowY, kPageArrowCell

namespace kirpich::systems {

// Whether the pixel (x, y) of the screen is the up arrow's square.
[[nodiscard]] constexpr bool pageUpArrowAt(int x, int y) noexcept {
    return x >= render::kPageArrowX && x < render::kPageArrowX + render::kPageArrowCell &&
           y >= render::kPageUpArrowY && y < render::kPageUpArrowY + render::kPageArrowCell;
}

// Whether the pixel (x, y) of the screen is the down arrow's square.
[[nodiscard]] constexpr bool pageDownArrowAt(int x, int y) noexcept {
    return x >= render::kPageArrowX && x < render::kPageArrowX + render::kPageArrowCell &&
           y >= render::kPageDownArrowY && y < render::kPageDownArrowY + render::kPageArrowCell;
}

static_assert(pageUpArrowAt(render::kPageArrowX, render::kPageUpArrowY) &&
                  !pageUpArrowAt(render::kPageArrowX + render::kPageArrowCell, render::kPageUpArrowY) &&
                  !pageUpArrowAt(render::kPageArrowX, render::kPageUpArrowY + render::kPageArrowCell) &&
                  pageDownArrowAt(render::kPageArrowX, render::kPageDownArrowY) &&
                  !pageDownArrowAt(render::kPageArrowX, render::kPageUpArrowY),
              "each page arrow is found on its own square and nowhere else");

}  // namespace kirpich::systems
