#pragma once

// The countdown before a two-player round, as the sprites it is inside one field: `get` and `ready`, each over
// a dotted rule, with the count's digit, 3, 2 or 1, under them. The host program places it in both fields of the round's screen (layout.h beside this file: kOwnFieldX
// and kOtherFieldX). The words draw in ink and the rules in the pause message's dotted tile, all through the
// palette `ramp`; the field under them is empty, as the round has it before its garbage is revealed.

#include <cstdint>

#include <kirpich/game_state.h>

#include "render/tile_atlas.h"
#include "render/types.h"

namespace kirpich::render {

// Whether the countdown is drawn: on GET_READY.
[[nodiscard]] bool countdownShown(kirpich::GameState state) noexcept;

// The countdown inside the field whose first pixel is `fieldX`, at `count` (3, 2 or 1). The glyphs are named
// for where they sit, as every run of text is; a rule tile is `countdown-<fieldX>-rule-<n>`, `n` counted from
// 0 across `get`'s and then `ready`'s rule tiles.
[[nodiscard]] Sprites FieldCountdown(int fieldX, std::uint8_t count, const TileAtlas& atlas, std::uint8_t ramp);

}  // namespace kirpich::render
