#include "render/components/name_entry.h"

#include <string>

#include "render/components/back_button.h"
#include "render/components/glyphs.h"
#include "render/components/sprite_layer.h"

namespace kirpich::render {

namespace {

using kirpich::systems::NameEntryRow;

Sprites Choice(std::string_view text, NameEntryRow row, const TileAtlas& atlas, std::uint8_t ramp) {
    return Glyphs(text, kNameEntryChoiceX, nameEntryChoiceY(row), kNameEntryGlyph, atlas, ramp);
}

// The cursor before a choice. On the field the field's own pick blinks instead.
Sprites Cursor(NameEntryRow row, bool blinkOn, const TileAtlas& atlas, std::uint8_t ramp) {
    return blinkOn && row != NameEntryRow::FIELD
               ? Glyphs(kNameEntryCursor, kNameEntryChoiceX - kNameEntryCursorGap, nameEntryChoiceY(row),
                        kNameEntryGlyph, atlas, ramp)
               : Sprites{};
}

}  // namespace

retropp::DrawLayer NameEntryLayer(std::string_view key, std::string_view title,
                                  const kirpich::systems::NameEntry& entry, bool blinkOn, const TileAtlas& atlas,
                                  std::uint8_t ramp) {
    const int  titleX = (kNameEntryScreenWidth - static_cast<int>(title.size()) * kNameEntryGlyph) / 2;
    const bool typing = kirpich::systems::nameEntryTyping(entry);
    return SpriteLayer(key, kNameEntryZ,
                       {
                           BackButton(entry.mouseHere, atlas, ramp),
                           Glyphs(title, titleX, kNameEntryTitleY, kNameEntryGlyph, atlas, ramp),
                           TextField(std::string{key} + "-field", entry.field, nameEntryFieldLayout(entry.field.limit),
                                     typing ? TextFieldLook::FOCUSED : TextFieldLook::PLAIN, blinkOn, atlas,
                                     ramp),
                           Choice(kNameEntryConfirm, NameEntryRow::CONFIRM, atlas, ramp),
                           Choice(kNameEntryCancel, NameEntryRow::CANCEL, atlas, ramp),
                           Cursor(entry.row, blinkOn, atlas, ramp),
                       });
}

}  // namespace kirpich::render
