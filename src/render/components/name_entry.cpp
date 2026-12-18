#include "render/components/name_entry.h"

#include <string>

#include "render/components/back_button.h"
#include "render/components/glyphs.h"
#include "render/components/sprite_layer.h"
#include "systems/field_row.h"  // drawnRow

namespace kirpich::render {

namespace {

using kirpich::systems::NameEntryRow;

Sprites Choice(std::string_view text, NameEntryRow row, const TileAtlas& atlas, std::uint8_t ramp) {
    return Glyphs(text, kNameEntryChoiceX, nameEntryChoiceY(row), kNameEntryGlyph, atlas, ramp);
}

// The cursor before the row it is on. In the entered field the field's own pick blinks instead, and the cursor is
// drawn only on the row the mouse points at, where its next click lands.
Sprites Cursor(const kirpich::systems::NameEntry& entry, bool blinkOn, const TileAtlas& atlas, std::uint8_t ramp) {
    if (!blinkOn || (entry.entered && !entry.pointed)) {
        return {};
    }
    const NameEntryRow row     = kirpich::systems::drawnRow(entry.row, entry.pointed, entry.entered);
    const bool         onField = row == NameEntryRow::FIELD;
    const int  x = (onField ? nameEntryFieldLayout(entry.field.limit).x : kNameEntryChoiceX) - kNameEntryCursorGap;
    const int  y = onField ? kNameEntryFieldY : nameEntryChoiceY(row);
    return Glyphs(kNameEntryCursor, x, y, kNameEntryGlyph, atlas, ramp);
}

}  // namespace

retropp::DrawLayer NameEntryLayer(std::string_view key, std::string_view title,
                                  const kirpich::systems::NameEntry& entry, bool blinkOn, const TileAtlas& atlas,
                                  std::uint8_t ramp) {
    const int  titleX = (kNameEntryScreenWidth - static_cast<int>(title.size()) * kNameEntryGlyph) / 2;
    const bool typing = kirpich::systems::nameEntryTyping(entry);  // the field entered
    return SpriteLayer(key, kNameEntryZ,
                       {
                           BackButton(entry.mouseHere, atlas, ramp),
                           Glyphs(title, titleX, kNameEntryTitleY, kNameEntryGlyph, atlas, ramp),
                           TextField(std::string{key} + "-field", entry.field, nameEntryFieldLayout(entry.field.limit),
                                     typing ? TextFieldLook::FOCUSED : TextFieldLook::PLAIN, blinkOn, atlas,
                                     ramp),
                           Choice(kNameEntryConfirm, NameEntryRow::CONFIRM, atlas, ramp),
                           Choice(kNameEntryCancel, NameEntryRow::CANCEL, atlas, ramp),
                           Cursor(entry, blinkOn, atlas, ramp),
                       });
}

}  // namespace kirpich::render
