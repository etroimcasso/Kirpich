#pragma once

// A player's card: who the other player is, as the connect screens' notices show them.
//
// Their picture stands at the left, and three rows beside it: their name; `score` with their all-time score
// ending at the right; and `won-lost` with their two-player record, matches won then lost, ending there too. The
// card is the sprites alone; the box around it is a BoxBorder the screen places with it.

#include <cstdint>
#include <string>
#include <string_view>

#include <kirpich/serial_role.h>

#include "render/icon_sheet.h"
#include "render/tile_atlas.h"
#include "render/types.h"
#include "state/player_profile.h"  // LinkedProfile

namespace kirpich::render {

// The words before the score and the record. The Profile screen's rows read the same words.
inline constexpr std::string_view kScoreWord   = "score";
inline constexpr std::string_view kWonLostWord = "won-lost";

// A won-lost record as it reads: the matches won, a hyphen, the matches lost - `12-7`.
[[nodiscard]] std::string wonLostText(std::uint32_t won, std::uint32_t lost);

// Where the card's parts stand, in viewport pixels: the picture's top-left corner, where the rows start,
// each row's line, and the pixel the values' last digits end at.
struct PlayerCardLayout {
    int iconX     = 0;
    int iconY     = 0;
    int textX     = 0;
    int nameY     = 0;
    int scoreY    = 0;
    int recordY   = 0;
    int valueEndX = 0;
};

// The card of `profile`, laid out by `at`. The picture is a question mark (QuestionMark, keyed
// `<keyStem>-unnamed`) for a player with no username, whatever icon they have; then their icon (ProfileIcon,
// `<keyStem>-icon`), read from `sheet`, for one who has their own; and otherwise the face of `role`
// (RoleFace, `<keyStem>-face`). A player with no username is named `player` (kUnnamedPlayer).
[[nodiscard]] Sprites PlayerCard(std::string_view keyStem, const kirpich::LinkedProfile& profile,
                                 kirpich::SerialRole role, const IconSheet& sheet,
                                 const PlayerCardLayout& at, const TileAtlas& atlas, std::uint8_t ramp);

}  // namespace kirpich::render
