#include "render/screens/profile/screen.h"

#include <string>
#include <string_view>

#include "render/components/back_button.h"
#include "render/components/backdrop.h"
#include "render/components/background_layer.h"
#include "render/components/glyphs.h"
#include "render/components/notice_lines.h"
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

// Words in the rows' column, `indent` further right: a row the cursor can stand on, or a heading over some.
Sprites Row(std::string_view text, int y, const TileAtlas& atlas, std::uint8_t ramp, int indent = 0) {
    return Glyphs(text, kRowX + indent, y, kGlyph, atlas, ramp);
}

// One of the edit profile menu's rows, on its own line.
Sprites MenuRow(std::string_view text, EditProfileRow row, const TileAtlas& atlas, std::uint8_t ramp) {
    return Row(text, editRowY(row), atlas, ramp, editRowIndent(row));
}

Sprites Value(std::string_view text, int y, const TileAtlas& atlas, std::uint8_t ramp) {
    return Glyphs(text, valueX(text), y, kGlyph, atlas, ramp);
}

Sprites Cursor(bool blinkOn, int y, const TileAtlas& atlas, std::uint8_t ramp, int indent = 0) {
    return blinkOn ? Glyphs(kCursor, kCursorX + indent, y, kGlyph, atlas, ramp) : Sprites{};
}

// The player's picture: a question mark for one who has set no username, whatever icon they have; then the
// icon of their own, or the game's face while they have none.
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

retropp::DrawLayer Profile(const ProfileScreenState& ui, const PlayerProfile& player, const ProfileFigures& figures,
                           const IconSheet& ownIcon, bool blinkOn, const TileAtlas& atlas,
                           std::uint8_t ramp) {
    return SpriteLayer(
        "profile", kProfileContentZ,
        {
            BackButton(ui.mouseHere, atlas, ramp),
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

retropp::DrawLayer EditMenu(const ProfileScreenState& ui, const PlayerProfile& player, bool blinkOn,
                            const TileAtlas& atlas, std::uint8_t ramp) {
    const EditProfileRow row = ui.editRow;
    const int resetX = kRowX + editRowIndent(EditProfileRow::RESET_ICON);
    const int resetY = editRowY(EditProfileRow::RESET_ICON);
    return SpriteLayer(
        "profile", kProfileContentZ,
        {
            BackButton(ui.mouseHere, atlas, ramp),
            Heading(kEditProfileHeading, atlas, ramp),
            MenuRow(kUsernameWord, EditProfileRow::USERNAME, atlas, ramp),
            Row(kUserIconHeading, kUserIconHeadingY, atlas, ramp),
            MenuRow(kIconEditorWord, EditProfileRow::ICON_EDITOR, atlas, ramp),
            MenuRow(kIconLibraryWord, EditProfileRow::ICON_LIBRARY, atlas, ramp),
            kirpich::systems::iconCanReset(player)
                ? MenuRow(kResetIconWord, EditProfileRow::RESET_ICON, atlas, ramp)
                : DimGlyphs(kResetIconWord, resetX, resetY, kGlyph, atlas, ramp),
            MenuRow(kExitWord, EditProfileRow::EXIT, atlas, ramp),
            Cursor(blinkOn, editRowY(row), atlas, ramp, editRowIndent(row)),
        });
}

retropp::DrawLayer Notice(const TileAtlas& atlas, std::uint8_t ramp) {
    return SpriteLayer("profile", kProfileContentZ,
                       {
                           NoticeLines(kRequiredPassages, kRequiredTextY, kRequiredLineStep,
                                       kNoticeWidth, 0, atlas, ramp),
                           Glyphs(kRequiredPresses, centeredX(kRequiredPresses), kRequiredPressesY,
                                  kGlyph, atlas, ramp),
                       });
}

retropp::DrawLayer NameScreen(const ProfileScreenState& ui, bool blinkOn, const TileAtlas& atlas,
                              std::uint8_t ramp) {
    return SpriteLayer("profile", kProfileContentZ,
                       {
                           BackButton(ui.mouseHere, atlas, ramp),
                           Heading(kUsernameTitle, atlas, ramp),
                           TextField("profile-field-username", ui.name, kNameField,
                                     TextFieldLook::FOCUSED, blinkOn, atlas, ramp),
                       });
}

}  // namespace

bool profileScreenShown(GameState state) noexcept {
    return state == GameState::PROFILE || state == GameState::EDIT_PROFILE ||
           state == GameState::USERNAME_REQUIRED;
}

Layers ProfileScreen(const ProfileScreenState& ui, GameState state, const PlayerProfile& player,
                     const ProfileFigures& figures, const IconSheet& ownIcon, bool blinkOn,
                     const TileAtlas& atlas, std::uint8_t ramp) {
    return {
        BackgroundLayer("profile-backdrop", 0, Backdrop(atlas, ramp)),
        state == GameState::PROFILE ? Profile(ui, player, figures, ownIcon, blinkOn, atlas, ramp)
        : ui.naming                 ? NameScreen(ui, blinkOn, atlas, ramp)
        : state == GameState::USERNAME_REQUIRED ? Notice(atlas, ramp)
        : ui.askingReset ? YesNoQuestion("profile-question", kResetIconWord, kResetFirstLine,
                                         kResetSecondLine, ui.answerYes, blinkOn, atlas, ramp)
                         : EditMenu(ui, player, blinkOn, atlas, ramp),
    };
}

}  // namespace kirpich::render
