#pragma once

// A name screen's picture: the back arrow while the mouse is here, the title, the field, and the choices `confirm`
// and `cancel` with the cursor before the one it is on while `blinkOn`. What it does is systems/name_entry.h's.
//
// The title stands centered on the headings' line. The field stands where its screen lays it out, drawn FOCUSED
// while it has the cursor and PLAIN while a choice has it. The choices stand under it, left-aligned at
// kNameEntryChoiceX, which centers the longer, kNameEntryChoicePitch apart from kNameEntryChoiceY, and the cursor `-`
// kNameEntryCursorGap to their left.

#include <cstdint>
#include <optional>
#include <string_view>

#include "render/components/text_field.h"  // TextFieldLayout, kTextFieldArrowRise
#include "render/tile_atlas.h"
#include "render/types.h"
#include "systems/name_entry.h"

namespace kirpich::render {

inline constexpr int kNameEntryScreenWidth = 160;
inline constexpr int kNameEntryGlyph       = 8;

inline constexpr std::string_view kNameEntryConfirm = "confirm";
inline constexpr std::string_view kNameEntryCancel  = "cancel";
inline constexpr std::string_view kNameEntryCursor  = "-";

// The title's line.
inline constexpr int kNameEntryTitleY = 16;

// The choices: the longer centered, `confirm` at kNameEntryChoiceY and `cancel` kNameEntryChoicePitch under it.
inline constexpr int kNameEntryChoiceX =
    (kNameEntryScreenWidth - static_cast<int>(kNameEntryConfirm.size()) * kNameEntryGlyph) / 2;
inline constexpr int kNameEntryChoiceY     = 96;
inline constexpr int kNameEntryChoicePitch = 11;
inline constexpr int kNameEntryCursorGap   = 2 * kNameEntryGlyph;

// The layer draws over its screen's backdrop.
inline constexpr std::int32_t kNameEntryZ = 10;

// Where a choice's words stand. FIELD has none; it reads as `confirm`'s line.
[[nodiscard]] constexpr int nameEntryChoiceY(kirpich::systems::NameEntryRow row) noexcept {
    return row == kirpich::systems::NameEntryRow::CANCEL ? kNameEntryChoiceY + kNameEntryChoicePitch
                                                         : kNameEntryChoiceY;
}

// The choice under a pixel of the screen, or nothing. A choice is the screen's whole width and its pitch high, so
// the two have nothing between them.
[[nodiscard]] constexpr std::optional<kirpich::systems::NameEntryRow> nameEntryChoiceAt(int x, int y) noexcept {
    if (x < 0 || x >= kNameEntryScreenWidth) {
        return std::nullopt;
    }
    for (const auto row : {kirpich::systems::NameEntryRow::CONFIRM, kirpich::systems::NameEntryRow::CANCEL}) {
        const int top = nameEntryChoiceY(row) - (kNameEntryChoicePitch - kNameEntryGlyph) / 2;
        if (y >= top && y < top + kNameEntryChoicePitch) return row;
    }
    return std::nullopt;
}

// Whether `field` stands clear of the title and of the choices, arrows included. Each screen checks its own layout
// with it.
[[nodiscard]] constexpr bool nameEntryFieldFits(const TextFieldLayout& field) noexcept {
    return kNameEntryTitleY + kNameEntryGlyph <= field.y - kTextFieldArrowRise &&
           field.y + kTextFieldArrowRise + kNameEntryGlyph <=
               kNameEntryChoiceY - (kNameEntryChoicePitch - kNameEntryGlyph) / 2;
}

// The sprite layer named `key`, through the object palettes of `ramp`: the back arrow, `title`, the field as `layout`
// places it, and the two choices with their cursor. The field's sprites are named `<key>-field…`.
[[nodiscard]] retropp::DrawLayer NameEntryLayer(std::string_view key, std::string_view title,
                                                const kirpich::systems::NameEntry& entry,
                                                const TextFieldLayout& layout, bool blinkOn,
                                                const TileAtlas& atlas, std::uint8_t ramp);

}  // namespace kirpich::render
