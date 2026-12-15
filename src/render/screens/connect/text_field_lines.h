#pragma once

// A text field, as sprites: its places a glyph apart from (x, y), `placesPerLine` to a line, each line
// kFieldLineGap below the last (layout.h beside this file). A place nothing is written in shows an
// underscore (Glyphs' `_`, from the extras sheet) in the field's ink, so the field's length shows
// before anything is typed; two side by side stand apart, as underscores do.
//
// A focused field - the one the cursor is on - draws through the selected font palette
// (SelectedGlyphs): its picked place blinks, drawn only while `blinkOn`, with an up arrow over it and
// a down arrow under it, named `connect-field-<keyStem>-up` and `-down` - the text input screen's own
// picture (render/components/text_entry.h). A locked field - one that takes no press - draws dimmed
// (DimGlyphs) with no arrows. Any other draws plainly (Glyphs).

#include <cstdint>
#include <string_view>

#include "render/tile_atlas.h"
#include "render/types.h"
#include "systems/text_field.h"

namespace kirpich::render {

[[nodiscard]] Sprites TextFieldLines(std::string_view keyStem, const kirpich::systems::TextField& field,
                                     int x, int y, int placesPerLine, bool focused, bool locked,
                                     bool blinkOn, const TileAtlas& atlas, std::uint8_t ramp);

// Where place `place` of a field drawn from (x, y) stands, `placesPerLine` to a line.
struct FieldPlace {
    int x = 0;
    int y = 0;
};
[[nodiscard]] FieldPlace textFieldPlaceAt(int x, int y, int placesPerLine, int place) noexcept;

}  // namespace kirpich::render
