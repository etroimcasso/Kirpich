#include "render/components/player_card.h"

#include <string>

#include "render/components/glyphs.h"
#include "render/components/profile_icon.h"
#include "render/components/question_mark.h"
#include "render/components/role_face.h"

namespace kirpich::render {

namespace {

// A glyph's side, and so the distance from one character of a run to the next.
constexpr int kGlyph = 8;

}  // namespace

Sprites PlayerPicture(std::string_view keyStem, const kirpich::LinkedProfile& profile, kirpich::SerialRole role,
                      const IconSheet& sheet, int x, int y, const TileAtlas& atlas, std::uint8_t ramp) {
    const std::string stem{keyStem};
    if (!profile.name) {
        return QuestionMark(stem + "-unnamed", x, y, atlas, ramp);
    }
    return profile.iconEdited ? ProfileIcon(stem + "-icon", x, y, sheet, atlas, ramp)
                              : RoleFace(stem + "-face", role, x, y, atlas, ramp);
}

std::string wonLostText(std::uint32_t won, std::uint32_t lost) {
    return std::to_string(won) + "-" + std::to_string(lost);
}

Sprites PlayerCard(std::string_view keyStem, const kirpich::LinkedProfile& profile, kirpich::SerialRole role,
                   const IconSheet& sheet, const PlayerCardLayout& at, const TileAtlas& atlas,
                   std::uint8_t ramp) {
    const std::string_view name =
        profile.name ? kirpich::usernameText(*profile.name) : kirpich::kUnnamedPlayer;
    const std::string score   = std::to_string(profile.figures.score);
    const int         scoreX  = at.valueEndX - static_cast<int>(score.size()) * kGlyph;
    const std::string record  = wonLostText(profile.figures.matchesWon, profile.figures.matchesLost);
    const int         recordX = at.valueEndX - static_cast<int>(record.size()) * kGlyph;

    Sprites out;
    for (const Sprites& part : {
             PlayerPicture(keyStem, profile, role, sheet, at.iconX, at.iconY, atlas, ramp),
             Glyphs(name, at.textX, at.nameY, kGlyph, atlas, ramp),
             Glyphs(kScoreWord, at.textX, at.scoreY, kGlyph, atlas, ramp),
             Glyphs(score, scoreX, at.scoreY, kGlyph, atlas, ramp),
             Glyphs(kWonLostWord, at.textX, at.recordY, kGlyph, atlas, ramp),
             Glyphs(record, recordX, at.recordY, kGlyph, atlas, ramp),
         }) {
        out.insert(out.end(), part.begin(), part.end());
    }
    return out;
}

}  // namespace kirpich::render
