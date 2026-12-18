#pragma once

// A name screen's picture: the back arrow while the mouse is here, the title, the field, and the choices `confirm`
// and `cancel`, with the cursor before the row it is on while `blinkOn`. What it does is systems/name_entry.h's.
//
// The title stands centered on the headings' line. The field stands centered on kNameEntryFieldY, an underscore in
// every place nothing is written in, so its length always shows; it is drawn FOCUSED, its pick blinking between its
// arrows, while it is entered, and PLAIN otherwise, as the connect screens' fields are. The choices stand under it,
// left-aligned at kNameEntryChoiceX, which centers the longer, kNameEntryChoicePitch apart from kNameEntryChoiceY.
// The cursor `-` stands kNameEntryCursorGap to the left of the row it is on - the field's or a choice's - and not
// while the field is entered.

#include <cstdint>
#include <optional>
#include <string_view>

#include "render/components/text_field.h"  // TextFieldLayout, kTextFieldArrowRise, kTextFieldUnderscore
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

// The field's line.
inline constexpr int kNameEntryFieldY = 64;

// Where a field of `limit` places stands: centered on kNameEntryFieldY, with an underscore in every empty place.
[[nodiscard]] constexpr TextFieldLayout nameEntryFieldLayout(int limit) noexcept {
    return TextFieldLayout{
        .x          = (kNameEntryScreenWidth - limit * kNameEntryGlyph) / 2,
        .y          = kNameEntryFieldY,
        .emptyPlace = kTextFieldUnderscore,
    };
}

// The layer draws over its screen's backdrop.
inline constexpr std::int32_t kNameEntryZ = 10;

// Where a choice's words stand. FIELD has none; it reads as `confirm`'s line.
[[nodiscard]] constexpr int nameEntryChoiceY(kirpich::systems::NameEntryRow row) noexcept {
    return row == kirpich::systems::NameEntryRow::CANCEL ? kNameEntryChoiceY + kNameEntryChoicePitch
                                                         : kNameEntryChoiceY;
}

// The row under a pixel of the screen, or nothing. Each is the screen's whole width: the field's from its up arrow's
// top to its down arrow's bottom, and a choice its pitch high, so the two choices have nothing between them.
[[nodiscard]] constexpr std::optional<kirpich::systems::NameEntryRow> nameEntryRowAt(int x, int y) noexcept {
    if (x < 0 || x >= kNameEntryScreenWidth) {
        return std::nullopt;
    }
    if (y >= kNameEntryFieldY - kTextFieldArrowRise && y < kNameEntryFieldY + kTextFieldArrowRise + kNameEntryGlyph) {
        return kirpich::systems::NameEntryRow::FIELD;
    }
    for (const auto row : {kirpich::systems::NameEntryRow::CONFIRM, kirpich::systems::NameEntryRow::CANCEL}) {
        const int top = nameEntryChoiceY(row) - (kNameEntryChoicePitch - kNameEntryGlyph) / 2;
        if (y >= top && y < top + kNameEntryChoicePitch) return row;
    }
    return std::nullopt;
}

static_assert(kNameEntryTitleY + kNameEntryGlyph <= kNameEntryFieldY - kTextFieldArrowRise,
              "the title runs into the arrow over the field");
static_assert(kNameEntryFieldY + kTextFieldArrowRise + kNameEntryGlyph <=
                  kNameEntryChoiceY - (kNameEntryChoicePitch - kNameEntryGlyph) / 2,
              "the arrow under the field runs into the choices");

// The sprite layer named `key`, through the object palettes of `ramp`: the back arrow, `title`, the field where
// nameEntryFieldLayout places it, and the two choices with their cursor. The field's sprites are named `<key>-field…`.
[[nodiscard]] retropp::DrawLayer NameEntryLayer(std::string_view key, std::string_view title,
                                                const kirpich::systems::NameEntry& entry, bool blinkOn,
                                                const TileAtlas& atlas, std::uint8_t ramp);

}  // namespace kirpich::render
