#include "render/screens/profile/screen.h"

#include <array>
#include <string>
#include <string_view>

#include "render/components/back_button.h"
#include "render/components/backdrop.h"
#include "render/components/background_layer.h"
#include "render/components/glyphs.h"
#include "render/components/name_entry.h"
#include "render/components/notice_lines.h"
#include "render/components/player_card.h"  // wonLostText
#include "render/components/profile_icon.h"
#include "render/components/question_mark.h"
#include "render/components/role_face.h"
#include "render/components/selector.h"
#include "render/components/sprite_layer.h"
#include "render/components/text_field.h"
#include "render/screens/profile/layout.h"
#include "systems/stats.h"  // formatDuration

namespace kirpich::render {

using namespace profile;

namespace {

using kirpich::EditProfileRow;
using kirpich::GameState;
using kirpich::PlayerProfile;
using kirpich::ProfileFigures;
using kirpich::ProfilePage;
using kirpich::ProfileScreenState;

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

// The subject's picture: a question mark for one who has set no username, whatever icon they have; then the
// icon of their own, or the face of the role they take while they have none.
Sprites Icon(const ProfileSubject& subject, const TileAtlas& atlas, std::uint8_t ramp) {
    if (!subject.name) {
        return QuestionMark("profile-unnamed", kIconX, kIconY, atlas, ramp);
    }
    return subject.iconEdited ? ProfileIcon("profile-icon", kIconX, kIconY, subject.icon, atlas, ramp)
                              : RoleFace("profile-face", subject.role, kIconX, kIconY, atlas, ramp);
}

std::string_view nameText(const ProfileSubject& subject) {
    return subject.name ? kirpich::usernameText(*subject.name) : kirpich::kUnnamedPlayer;
}

// A page's four rows, top to bottom: each a label and its value.
struct FigureRow {
    std::string_view label;
    std::string      value;
};

std::array<FigureRow, kFigureRows> pageRows(ProfilePage page, const ProfileFigures& f) {
    switch (page) {
        case ProfilePage::SINGLE_PLAYER:
            return {{{kRoundsLabel, std::to_string(f.onePlayerRounds)},
                     {kScoreLabel, std::to_string(f.onePlayerScore)},
                     {kLinesLabel, std::to_string(f.onePlayerLines)},
                     {kTetrisesLabel, std::to_string(f.onePlayerTetrises)}}};
        case ProfilePage::ALL_TIME:
            return {{{kScoreLabel, std::to_string(f.score)},
                     {kAchievementsLabel, std::to_string(f.achievements)},
                     {kPlayTimeLabel, std::string{kirpich::systems::formatDuration(f.playSeconds).view()}},
                     {kWonLostLabel, wonLostText(f.matchesWon, f.matchesLost)}}};
        case ProfilePage::MULTIPLAYER:
            break;
    }
    return {{{kMatchesLabel, std::to_string(f.matches)},
             {kWonLabel, std::to_string(f.matchesWon)},
             {kLostLabel, std::to_string(f.matchesLost)},
             {kRoundsLabel, std::to_string(f.twoPlayerRounds)}}};
}

// The page's word as the shared selector draws it, with no label: underlined, with an arrow either side where
// another page lies.
Sprites PageSelector(ProfilePage page, bool singlePlayerShown, const TileAtlas& atlas, std::uint8_t ramp) {
    const kirpich::ProfilePagePlace place = kirpich::profilePagePlace(page, singlePlayerShown);
    return Selector(pageSelectorLayout(page), {}, pageWord(page), place.index, place.count,
                    {.underline = GlyphUnderline{.offset = kAllTimeLineOffset}, .key = "profile-page"}, atlas, ramp);
}

Sprites PageRows(ProfilePage page, const ProfileFigures& figures, const TileAtlas& atlas, std::uint8_t ramp) {
    Sprites out;
    int     row = 0;
    for (const FigureRow& figure : pageRows(page, figures)) {
        const int y = figureRowY(row++);
        for (const Sprites& part : {Label(figure.label, y, atlas, ramp), Value(figure.value, y, atlas, ramp)}) {
            out.insert(out.end(), part.begin(), part.end());
        }
    }
    return out;
}

retropp::DrawLayer Profile(const ProfileScreenState& ui, const ProfileSubject& subject, bool blinkOn,
                           const TileAtlas& atlas, std::uint8_t ramp) {
    // A page the subject does not show is never stepped onto; drawn, it would be All-Time.
    const ProfilePage page =
        ui.page == ProfilePage::SINGLE_PLAYER && !subject.singlePlayerShown ? ProfilePage::ALL_TIME : ui.page;
    return SpriteLayer(
        "profile", kProfileContentZ,
        {
            BackButton(ui.mouseHere, atlas, ramp),
            Heading(kProfileHeading, atlas, ramp),
            Icon(subject, atlas, ramp),
            Label(kUsernameLabel, kUsernameRowY, atlas, ramp),
            Value(nameText(subject), kUsernameRowY, atlas, ramp),
            PageSelector(page, subject.singlePlayerShown, atlas, ramp),
            PageRows(page, subject.figures, atlas, ramp),
            subject.editable ? Row(kEditProfileWord, kEditProfileRowY, atlas, ramp) : Sprites{},
            subject.editable ? Cursor(blinkOn, kEditProfileRowY, atlas, ramp) : Sprites{},
        });
}

// The setting as the shared selector draws it: its word on the row's line, and its value, `off` or `on`, on the
// line under it with the one arrow on the side it can step to.
Sprites HideStatsSelector(bool hidden, const TileAtlas& atlas, std::uint8_t ramp) {
    return Selector(kHideStatsLayout, kHideStatsWord, hidden ? kOnWord : kOffWord, hidden ? 1 : 0, 2,
                    {.key = "profile-hide-stats"}, atlas, ramp);
}

retropp::DrawLayer EditMenu(const ProfileScreenState& ui, bool hideSinglePlayerStats, bool blinkOn,
                            const TileAtlas& atlas, std::uint8_t ramp) {
    const EditProfileRow row = ui.editRow;
    return SpriteLayer(
        "profile", kProfileContentZ,
        {
            BackButton(ui.mouseHere, atlas, ramp),
            Heading(kEditProfileHeading, atlas, ramp),
            MenuRow(kUsernameWord, EditProfileRow::USERNAME, atlas, ramp),
            Row(kUserIconHeading, kUserIconHeadingY, atlas, ramp),
            MenuRow(kIconEditorWord, EditProfileRow::ICON_EDITOR, atlas, ramp),
            MenuRow(kIconLibraryWord, EditProfileRow::ICON_LIBRARY, atlas, ramp),
            HideStatsSelector(hideSinglePlayerStats, atlas, ramp),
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
    return NameEntryLayer("profile", kUsernameTitle, ui.name, blinkOn, atlas, ramp);
}

}  // namespace

ProfileSubject ownProfileSubject(const PlayerProfile& player, const ProfileFigures& figures,
                                 const IconSheet& ownIcon) noexcept {
    return ProfileSubject{.name              = player.name,
                          .iconEdited        = player.iconEdited,
                          .icon              = ownIcon,
                          .figures           = figures,
                          .editable          = true,
                          .singlePlayerShown = true,
                          .role              = kirpich::SerialRole::MASTER};
}

ProfileSubject subjectOf(const kirpich::LinkedProfile& other, const IconSheet& sheet,
                         kirpich::SerialRole role) noexcept {
    return ProfileSubject{.name              = other.name,
                          .iconEdited        = other.iconEdited,
                          .icon              = sheet,
                          .figures           = other.figures,
                          .editable          = false,
                          .singlePlayerShown = other.singlePlayerShown,
                          .role              = role};
}

bool profileScreenShown(GameState state) noexcept {
    return state == GameState::PROFILE || state == GameState::EDIT_PROFILE ||
           state == GameState::USERNAME_REQUIRED;
}

Layers ProfileScreen(const ProfileScreenState& ui, GameState state, const ProfileSubject& subject,
                     bool hideSinglePlayerStats, bool blinkOn, const TileAtlas& atlas, std::uint8_t ramp) {
    return {
        BackgroundLayer("profile-backdrop", 0, Backdrop(atlas, ramp)),
        state == GameState::PROFILE ? Profile(ui, subject, blinkOn, atlas, ramp)
        : ui.naming                 ? NameScreen(ui, blinkOn, atlas, ramp)
        : state == GameState::USERNAME_REQUIRED ? Notice(atlas, ramp)
                                                : EditMenu(ui, hideSinglePlayerStats, blinkOn, atlas, ramp),
    };
}

}  // namespace kirpich::render
