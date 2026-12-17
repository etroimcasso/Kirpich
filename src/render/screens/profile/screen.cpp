#include "render/screens/profile/screen.h"

#include <string>
#include <string_view>

#include "render/components/backdrop.h"
#include "render/components/background_layer.h"
#include "render/components/glyphs.h"
#include "render/components/profile_icon.h"
#include "render/components/question_mark.h"
#include "render/components/role_face.h"
#include "render/components/sprite_layer.h"
#include "render/components/text_field.h"
#include "render/components/yes_no_question.h"
#include "render/screens/profile/layout.h"
#include "render/screens/profile/profile.h"  // iconCanReset
#include "systems/stats.h"  // formatDuration

namespace kirpich::render {

using namespace profile;

namespace {

using kirpich::EditProfileRow;
using kirpich::GameState;
using kirpich::PlayerProfile;
using kirpich::ProfileScreenState;
using kirpich::ProfileFigures;

Sprites Heading(std::string_view text, const TileAtlas& atlas, std::uint8_t ramp) {
    return Glyphs(text, centeredX(text), kHeadingY, kGlyph, atlas, ramp);
}

Sprites Label(std::string_view text, int y, const TileAtlas& atlas, std::uint8_t ramp) {
    return Glyphs(text, kLabelX, y, kGlyph, atlas, ramp);
}

// A row the cursor can stand on.
Sprites Row(std::string_view text, int y, const TileAtlas& atlas, std::uint8_t ramp) {
    return Glyphs(text, kRowX, y, kGlyph, atlas, ramp);
}

Sprites Value(std::string_view text, int y, const TileAtlas& atlas, std::uint8_t ramp) {
    return Glyphs(text, valueX(text), y, kGlyph, atlas, ramp);
}

Sprites Cursor(bool blinkOn, int y, const TileAtlas& atlas, std::uint8_t ramp, int indent = 0) {
    return blinkOn ? Glyphs(kCursor, kCursorX + indent, y, kGlyph, atlas, ramp) : Sprites{};
}

// The player's picture: a question mark for one who has set no username, whatever icon they have; then the
// icon they have saved, or the game's own face while they have saved none.
Sprites Icon(const PlayerProfile& player, const IconSheet& ownIcon, const TileAtlas& atlas,
             std::uint8_t ramp) {
    if (!player.name) {
        return QuestionMark("profile-unnamed", kIconX, kIconY, atlas, ramp);
    }
    return player.iconEdited ? ProfileIcon("profile-icon", kIconX, kIconY, ownIcon, atlas, ramp)
                             : RoleFace("profile-face", kirpich::SerialRole::MASTER, kIconX, kIconY,
                                        atlas, ramp);
}

std::string_view nameText(const PlayerProfile& player) {
    return player.name ? kirpich::usernameText(*player.name) : kirpich::kUnnamedPlayer;
}

retropp::DrawLayer Profile(const PlayerProfile& player, const ProfileFigures& figures,
                           const IconSheet& ownIcon, bool blinkOn, const TileAtlas& atlas,
                           std::uint8_t ramp) {
    return SpriteLayer(
        "profile", kProfileContentZ,
        {
            Heading(kProfileHeading, atlas, ramp),
            Icon(player, ownIcon, atlas, ramp),
            Label(kUsernameLabel, kUsernameRowY, atlas, ramp),
            Value(nameText(player), kUsernameRowY, atlas, ramp),
            Glyphs(kAllTimeWord, centeredX(kAllTimeWord), kGroupLineY, kGlyph, atlas, ramp,
                   GlyphUnderline{.offset = kAllTimeLineOffset}),
            Label(kScoreLabel, kScoreRowY, atlas, ramp),
            Value(std::to_string(figures.score), kScoreRowY, atlas, ramp),
            Label(kAchievementsLabel, kAchievementsRowY, atlas, ramp),
            Value(std::to_string(figures.achievements), kAchievementsRowY, atlas, ramp),
            Label(kPlayTimeLabel, kPlayTimeRowY, atlas, ramp),
            Value(kirpich::systems::formatDuration(figures.playSeconds).view(), kPlayTimeRowY, atlas,
                  ramp),
            Row(kEditProfileWord, kEditProfileRowY, atlas, ramp),
            Cursor(blinkOn, kEditProfileRowY, atlas, ramp),
        });
}

retropp::DrawLayer EditMenu(EditProfileRow row, const PlayerProfile& player, bool blinkOn,
                            const TileAtlas& atlas, std::uint8_t ramp) {
    const int resetX = kRowX + editRowIndent(EditProfileRow::RESET_ICON);
    const int resetY = editRowY(EditProfileRow::RESET_ICON);
    return SpriteLayer(
        "profile", kProfileContentZ,
        {
            Heading(kEditProfileHeading, atlas, ramp),
            Row(kUsernameWord, editRowY(EditProfileRow::USERNAME), atlas, ramp),
            Row(kUserIconWord, editRowY(EditProfileRow::USER_ICON), atlas, ramp),
            Row(kExitWord, editRowY(EditProfileRow::EXIT), atlas, ramp),
            Row(kToolsHeading, kToolsHeadingY, atlas, ramp),
            kirpich::systems::iconCanReset(player)
                ? Glyphs(kResetIconWord, resetX, resetY, kGlyph, atlas, ramp)
                : DimGlyphs(kResetIconWord, resetX, resetY, kGlyph, atlas, ramp),
            Cursor(blinkOn, editRowY(row), atlas, ramp, editRowIndent(row)),
        });
}

retropp::DrawLayer NameScreen(const kirpich::systems::TextField& name, bool blinkOn,
                              const TileAtlas& atlas, std::uint8_t ramp) {
    return SpriteLayer("profile", kProfileContentZ,
                       {
                           Heading(kUsernameTitle, atlas, ramp),
                           TextField("profile-field-username", name, kNameField,
                                     TextFieldLook::FOCUSED, blinkOn, atlas, ramp),
                       });
}

}  // namespace

bool profileScreenShown(GameState state) noexcept {
    return state == GameState::PROFILE || state == GameState::EDIT_PROFILE;
}

Layers ProfileScreen(const ProfileScreenState& ui, GameState state, const PlayerProfile& player,
                     const ProfileFigures& figures, const IconSheet& ownIcon, bool blinkOn,
                     const TileAtlas& atlas, std::uint8_t ramp) {
    return {
        BackgroundLayer("profile-backdrop", 0, Backdrop(atlas, ramp)),
        state == GameState::PROFILE ? Profile(player, figures, ownIcon, blinkOn, atlas, ramp)
        : ui.naming                 ? NameScreen(ui.name, blinkOn, atlas, ramp)
        : ui.askingReset            ? YesNoQuestion("profile-question", kResetIconWord, kResetFirstLine,
                                                    kResetSecondLine, ui.answerYes, blinkOn, atlas, ramp)
                                    : EditMenu(ui.editRow, player, blinkOn, atlas, ramp),
    };
}

}  // namespace kirpich::render
