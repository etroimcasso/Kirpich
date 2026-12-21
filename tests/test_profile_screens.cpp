// The profile screens - behavioral tests over their logic (src/render/screens/profile/profile.h), their
// pictures (src/render/screens/profile/screen.h), the notice that a username is required, which is one of
// them, and the connection menu's `user` group, which opens the rest (src/render/screens/connect/).
//
// Device-free. The logic reaches the player's profile only through its wiring, so every case drives the
// handlers with a profile of its own and a save that records what it was handed. The pictures are pure
// functions over the screens' state, so the atlas is a plain value with distinguishable handles. The
// screens are the port's own, so every asserted value comes from their stated behavior.

#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

#include <kirpich/action.h>
#include <kirpich/game_state.h>

#include "data/sfx.h"
#include "render/components/glyphs.h"
#include "render/components/notice_lines.h"
#include "render/components/question_mark.h"
#include "render/components/role_face.h"
#include "render/components/yes_no_question.h"
#include "render/glyph_extras.h"
#include "render/screens/connect/connect.h"
#include "render/screens/connect/menu_rows.h"
#include "render/screens/profile/layout.h"
#include "render/screens/profile/profile.h"
#include "render/screens/profile/screen.h"
#include "render/tile_atlas.h"
#include "retropp/input.h"
#include "state/player_profile.h"
#include "systems/game_context.h"
#include "systems/game_state_dispatcher.h"
#include "systems/settings_screen.h"  // kScreenBlinkFrames
#include "systems/text_field.h"
#include "systems/text_input.h"

namespace {

namespace sys = kirpich::systems;
using kirpich::Action;
using kirpich::ConnectMenuRow;
using kirpich::EditProfileRow;
using kirpich::GameState;
using kirpich::PlayerProfile;
using kirpich::ProfileScreenState;
using kirpich::SquareSfxId;
using kirpich::Username;
using kirpich::render::DimGlyphs;
using kirpich::render::Glyphs;
using kirpich::render::SelectedGlyphs;
using sys::GameContext;
using kirpich::ProfileFigures;
using sys::ProfileWiring;

Username nameOf(std::string_view text) {
    Username name;
    name.fill(' ');
    std::copy(text.begin(), text.end(), name.begin());
    return name;
}

// A player's profile, and every profile its wiring was asked to save.
struct Player {
    PlayerProfile              profile;
    std::vector<PlayerProfile> saved;

    ProfileWiring wiring() {
        return {.profile = &profile, .save = [this](const PlayerProfile& p) { saved.push_back(p); }};
    }
};

retropp::ActionSet actionSet(std::initializer_list<Action> as) {
    retropp::ActionSet s;
    for (const Action a : as) s.set(retropp::actionId(a), true);
    return s;
}

// One frame of whichever screen is up, with `as` newly pressed (and held), `typed` typed and the mouse as
// given, which is off the picture unless it is.
void frame(GameContext& game, const ProfileWiring& w, std::initializer_list<Action> as = {},
           std::string_view typed = {}, sys::PointerState mouse = {}) {
    game.joypad.pointer = mouse;
    game.joypad.pressed = actionSet(as);
    game.joypad.held    = actionSet(as);
    game.joypad.typed   = {};
    for (const char c : typed) game.joypad.typed.push_back(c);
    game.audioCues = sys::AudioCues{};
    switch (game.flow.gameState) {
        case GameState::CONNECT_MENU: sys::connectMenu(game, {}); return;
        case GameState::PROFILE:      sys::profileScreen(game, w); return;
        case GameState::EDIT_PROFILE: sys::editProfile(game, w); return;
        case GameState::USERNAME_REQUIRED: sys::usernameRequired(game, w); return;
        default: FAIL() << "not a screen of this test: " << static_cast<int>(game.flow.gameState);
    }
}

GameContext atMenu(ConnectMenuRow row = ConnectMenuRow::DIRECT) {
    GameContext game;
    sys::openConnectMenu(game);
    game.connect.menuRow = row;
    return game;
}

GameContext atProfile() {
    GameContext game;
    sys::openProfile(game);
    return game;
}

GameContext atEditProfile(EditProfileRow row = EditProfileRow::USERNAME) {
    GameContext game = atProfile();
    frame(game, {}, {Action::Confirm});
    game.profileScreen.editRow = row;
    return game;
}

GameContext atNotice() {
    GameContext game;
    sys::openUsernameRequired(game);
    return game;
}

// The name screen over the notice.
// The name screen over the notice, its field entered with A as a player enters it.
GameContext atRequiredName(const ProfileWiring& w) {
    GameContext game = atNotice();
    frame(game, w, {Action::Confirm});
    frame(game, w, {Action::Confirm});
    return game;
}

// The name screen over the menu, its field entered with A as a player enters it.
GameContext atNameScreen(const ProfileWiring& w) {
    GameContext game = atEditProfile();
    frame(game, w, {Action::Confirm});
    frame(game, w, {Action::Confirm});
    return game;
}

// ── The pictures' atlas ─────────────────────────────────────────────────────────────────────────

constexpr std::uint8_t kRamp = 3;

kirpich::render::TileAtlas makeAtlas() {
    kirpich::render::TileAtlas atlas{
        .font             = static_cast<retropp::AtlasId>(11),
        .copyrightTitle   = static_cast<retropp::AtlasId>(22),
        .gameplay         = static_cast<retropp::AtlasId>(33),
        .multiplayerBuran = static_cast<retropp::AtlasId>(44),
    };
    atlas.glyphExtras = static_cast<retropp::AtlasId>(55);
    for (std::size_t ramp = 0; ramp < kirpich::render::kShadeRampCount; ++ramp) {
        auto&      set = atlas.palettes[ramp];
        const auto id  = [ramp](int kind) { return static_cast<retropp::PaletteId>(1000 * kind + ramp); };
        set.font               = id(1);
        set.content            = id(2);
        set.fontSprite         = id(4);
        set.sprite0            = id(5);
        set.fontSpriteDim      = id(7);
        set.fontSpriteSelected = id(9);
    }
    return atlas;
}

const kirpich::render::TileAtlas kAtlas = makeAtlas();

// The player's icon as an uploaded sheet.
constexpr kirpich::render::IconSheet kOwnIcon{.id = static_cast<retropp::AtlasId>(77), .uploaded = true};

// The content of the screen for `state`. The copy keeps it past the next screen built, whose layer takes
// the same name.
std::vector<retropp::Sprite> contentOf(const ProfileScreenState& ui, GameState state,
                                       const PlayerProfile& player = {}, const ProfileFigures& figures = {},
                                       bool blinkOn = true, bool hideSinglePlayerStats = false) {
    const auto layers = kirpich::render::ProfileScreen(
        ui, state, kirpich::render::ownProfileSubject(player, figures, kOwnIcon), hideSinglePlayerStats, blinkOn,
        kAtlas, kRamp);
    const auto sprites = std::get<retropp::SpriteContent>(layers.at(1).content).sprites;
    return {sprites.begin(), sprites.end()};
}

std::optional<retropp::Sprite> named(std::span<const retropp::Sprite> sprites, std::string_view key) {
    for (const retropp::Sprite& s : sprites) {
        if (s.key.value == key) return s;
    }
    return std::nullopt;
}

bool drawn(std::span<const retropp::Sprite> content, const kirpich::render::Sprites& expected) {
    return !expected.empty() &&
           std::all_of(expected.begin(), expected.end(), [&](const retropp::Sprite& want) {
               const auto got = named(content, want.key.value);
               return got && got->tile == want.tile && got->atlas == want.atlas &&
                      got->palette == want.palette && got->x == want.x && got->y == want.y;
           });
}

// How many glyphs stand on the line at `y`.
std::ptrdiff_t glyphsAt(std::span<const retropp::Sprite> content, int y) {
    return std::count_if(content.begin(), content.end(), [y](const retropp::Sprite& s) { return s.y == y; });
}

}  // namespace

// ── The connection menu's user group ────────────────────────────────────────────────────────────

TEST(ProfileScreens, OnlyTheUnfinishedMenuRowsCannotBeSelected) {
    for (const ConnectMenuRow row : {ConnectMenuRow::DIRECT, ConnectMenuRow::SEARCH, ConnectMenuRow::HOST_GAME,
                                     ConnectMenuRow::HOST_ROOM, ConnectMenuRow::PROFILE}) {
        EXPECT_TRUE(sys::connectMenuRowSelectable(row)) << static_cast<int>(row);
    }
    for (const ConnectMenuRow row : {ConnectMenuRow::JOIN_TOURNAMENT, ConnectMenuRow::HOST_TOURNAMENT}) {
        EXPECT_FALSE(sys::connectMenuRowSelectable(row)) << static_cast<int>(row);
    }
}

// The user group is `profile` alone, and it is the menu's last row: Down from it is an end stop.
TEST(ProfileScreens, TheUserGroupIsProfileAlone) {
    const auto rows = kirpich::render::MenuRows(ConnectMenuRow::PROFILE, false, kAtlas, kRamp);
    EXPECT_TRUE(drawn(rows, Glyphs("user", 24, 108, 8, kAtlas, kRamp)));
    EXPECT_TRUE(drawn(rows, Glyphs("profile", 40, 119, 8, kAtlas, kRamp)));
    EXPECT_EQ(glyphsAt(rows, 130), 0) << "nothing under profile";

    GameContext game = atMenu(ConnectMenuRow::PROFILE);
    frame(game, {}, {Action::MenuDown});
    EXPECT_EQ(game.connect.menuRow, ConnectMenuRow::PROFILE);
    EXPECT_EQ(game.audioCues.square, SquareSfxId::NONE) << "an end stop says nothing";
}

// Between `game` and `profile` the cursor steps over `room` and `tournament` both ways, in one move and one
// cue.
TEST(ProfileScreens, TheMenuCursorStepsFromGameThroughRoomToProfile) {
    GameContext game = atMenu(ConnectMenuRow::HOST_GAME);
    frame(game, {}, {Action::MenuDown});
    EXPECT_EQ(game.connect.menuRow, ConnectMenuRow::HOST_ROOM);
    frame(game, {}, {Action::MenuDown});
    EXPECT_EQ(game.connect.menuRow, ConnectMenuRow::PROFILE);
    EXPECT_EQ(game.audioCues.square, SquareSfxId::TINK);
    frame(game, {}, {Action::MenuUp});
    EXPECT_EQ(game.connect.menuRow, ConnectMenuRow::HOST_ROOM);
    EXPECT_EQ(game.audioCues.square, SquareSfxId::TINK);
}

TEST(ProfileScreens, TheMenuRowOpensTheProfileAfresh) {
    for (const Action press : {Action::Confirm, Action::Start}) {
        GameContext game          = atMenu(ConnectMenuRow::PROFILE);
        game.profileScreen.editRow = EditProfileRow::EXIT;
        game.profileScreen.naming  = true;
        frame(game, {}, {press});
        EXPECT_EQ(game.flow.gameState, GameState::PROFILE);
        EXPECT_EQ(game.audioCues.square, SquareSfxId::CHANGE_SCREEN);
        EXPECT_EQ(game.profileScreen, ProfileScreenState{});
        EXPECT_TRUE(game.screens.cursorVisible);
        EXPECT_EQ(game.flow.timer1, sys::kScreenBlinkFrames);
    }
}

TEST(ProfileScreens, TheMenuDrawsTheUserGroup) {
    const auto rows = kirpich::render::MenuRows(ConnectMenuRow::PROFILE, true, kAtlas, kRamp);
    EXPECT_TRUE(drawn(rows, Glyphs("user", 24, 108, 8, kAtlas, kRamp)));
    EXPECT_TRUE(drawn(rows, Glyphs("profile", 40, 119, 8, kAtlas, kRamp)));
    EXPECT_TRUE(drawn(rows, Glyphs("-", 24, 119, 8, kAtlas, kRamp))) << "the cursor";
}

// ── The profile ─────────────────────────────────────────────────────────────────────────────────

TEST(ProfileScreens, TheProfileOpensItsEditMenu) {
    for (const Action press : {Action::Confirm, Action::Start}) {
        GameContext game           = atProfile();
        game.profileScreen.editRow = EditProfileRow::EXIT;
        frame(game, {}, {press});
        EXPECT_EQ(game.flow.gameState, GameState::EDIT_PROFILE);
        EXPECT_EQ(game.profileScreen.editRow, EditProfileRow::USERNAME);
        EXPECT_FALSE(game.profileScreen.naming);
        EXPECT_EQ(game.audioCues.square, SquareSfxId::CHANGE_SCREEN);
    }
}

TEST(ProfileScreens, BackFromTheProfileReturnsToItsMenuRow) {
    GameContext game = atProfile();
    frame(game, {}, {Action::Back});
    EXPECT_EQ(game.flow.gameState, GameState::CONNECT_MENU);
    EXPECT_EQ(game.connect.menuRow, ConnectMenuRow::PROFILE);
    EXPECT_EQ(game.audioCues.square, SquareSfxId::CHANGE_SCREEN);
}

TEST(ProfileScreens, NothingElseActsOnTheProfile) {
    for (const Action press : {Action::MenuUp, Action::MenuDown, Action::Select}) {
        GameContext game = atProfile();
        frame(game, {}, {press});
        EXPECT_EQ(game.flow.gameState, GameState::PROFILE);
        EXPECT_EQ(game.profileScreen, ProfileScreenState{});
        EXPECT_EQ(game.audioCues.square, SquareSfxId::NONE);
    }
}

// ── The edit profile menu ───────────────────────────────────────────────────────────────────────

TEST(ProfileScreens, TheEditMenuWalksItsRowsAndStops) {
    GameContext game = atEditProfile();
    frame(game, {}, {Action::MenuUp});
    EXPECT_EQ(game.profileScreen.editRow, EditProfileRow::USERNAME);
    EXPECT_EQ(game.audioCues.square, SquareSfxId::NONE) << "an end stop says nothing";
    for (const EditProfileRow row : {EditProfileRow::ICON_EDITOR, EditProfileRow::ICON_LIBRARY,
                                     EditProfileRow::RESET_ICON, EditProfileRow::HIDE_STATS, EditProfileRow::EXIT}) {
        frame(game, {}, {Action::MenuDown});
        EXPECT_EQ(game.profileScreen.editRow, row);
        EXPECT_EQ(game.audioCues.square, SquareSfxId::TINK);
    }
    frame(game, {}, {Action::MenuDown});
    EXPECT_EQ(game.profileScreen.editRow, EditProfileRow::EXIT);
    EXPECT_EQ(game.audioCues.square, SquareSfxId::NONE);
    for (const EditProfileRow row : {EditProfileRow::HIDE_STATS, EditProfileRow::RESET_ICON,
                                     EditProfileRow::ICON_LIBRARY, EditProfileRow::ICON_EDITOR,
                                     EditProfileRow::USERNAME}) {
        frame(game, {}, {Action::MenuUp});
        EXPECT_EQ(game.profileScreen.editRow, row);
    }
}

TEST(ProfileScreens, ExitAndBackReturnToTheProfile) {
    GameContext exit = atEditProfile(EditProfileRow::EXIT);
    frame(exit, {}, {Action::Confirm});
    EXPECT_EQ(exit.flow.gameState, GameState::PROFILE);
    EXPECT_EQ(exit.audioCues.square, SquareSfxId::CHANGE_SCREEN);

    for (const EditProfileRow row :
         {EditProfileRow::USERNAME, EditProfileRow::ICON_EDITOR, EditProfileRow::ICON_LIBRARY,
          EditProfileRow::RESET_ICON, EditProfileRow::HIDE_STATS, EditProfileRow::EXIT}) {
        GameContext back = atEditProfile(row);
        frame(back, {}, {Action::Back});
        EXPECT_EQ(back.flow.gameState, GameState::PROFILE) << static_cast<int>(row);
    }
}

// `icon editor` hands the frame to whatever the host opens, and does nothing on a host that opens nothing.
TEST(ProfileScreens, IconEditorOpensTheEditor) {
    for (const Action press : {Action::Confirm, Action::Start}) {
        Player        player;
        ProfileWiring w     = player.wiring();
        int           opens = 0;
        w.openIconEditor    = [&opens](GameContext& g) {
            ++opens;
            g.flow.gameState = GameState::ICON_EDITOR;
        };
        GameContext game = atEditProfile(EditProfileRow::ICON_EDITOR);
        frame(game, w, {press});
        EXPECT_EQ(opens, 1);
        EXPECT_EQ(game.flow.gameState, GameState::ICON_EDITOR);
    }

    Player      player;
    GameContext game = atEditProfile(EditProfileRow::ICON_EDITOR);
    frame(game, player.wiring(), {Action::Confirm});
    EXPECT_EQ(game.flow.gameState, GameState::EDIT_PROFILE);
    EXPECT_FALSE(game.profileScreen.naming);
    EXPECT_EQ(game.audioCues.square, SquareSfxId::NONE);
    EXPECT_TRUE(player.saved.empty());
}

// `icon library` does the same with the library, and neither row opens the other's screen.
TEST(ProfileScreens, IconLibraryOpensTheLibrary) {
    for (const Action press : {Action::Confirm, Action::Start}) {
        Player        player;
        ProfileWiring w       = player.wiring();
        int           editors = 0;
        w.openIconEditor      = [&editors](GameContext&) { ++editors; };
        w.openIconLibrary     = [](GameContext& g) { g.flow.gameState = GameState::ICON_LIBRARY; };
        GameContext game      = atEditProfile(EditProfileRow::ICON_LIBRARY);
        frame(game, w, {press});
        EXPECT_EQ(game.flow.gameState, GameState::ICON_LIBRARY);
        EXPECT_EQ(editors, 0);
    }

    Player      player;
    GameContext game = atEditProfile(EditProfileRow::ICON_LIBRARY);
    frame(game, player.wiring(), {Action::Confirm});
    EXPECT_EQ(game.flow.gameState, GameState::EDIT_PROFILE);
    EXPECT_EQ(game.audioCues.square, SquareSfxId::NONE);
    EXPECT_TRUE(player.saved.empty());
}

// `reset icon` asks first, and "yes" takes the icon back to undrawn and leaves everything else of the profile.
TEST(ProfileScreens, ResetIconAsksAndTakesTheIconBack) {
    Player player;
    player.profile = {.name = nameOf("mario"), .iconEdited = true, .iconHelpSeen = true};
    player.profile.icon.fill(1);
    const PlayerProfile drawn = player.profile;
    const auto          w     = player.wiring();
    GameContext         game  = atEditProfile(EditProfileRow::RESET_ICON);

    for (const Action no : {Action::Confirm, Action::Back}) {
        frame(game, w, {Action::Confirm});
        EXPECT_TRUE(game.profileScreen.askingReset);
        EXPECT_FALSE(game.profileScreen.answerYes);
        frame(game, w, {no});
        EXPECT_FALSE(game.profileScreen.askingReset);
        EXPECT_EQ(game.flow.gameState, GameState::EDIT_PROFILE);
        EXPECT_EQ(player.profile, drawn);
        EXPECT_TRUE(player.saved.empty());
    }

    frame(game, w, {Action::Start});
    frame(game, w, {Action::MenuRight});
    frame(game, w, {Action::Confirm});
    EXPECT_EQ(player.profile, (PlayerProfile{.name = nameOf("mario"), .iconHelpSeen = true}));
    ASSERT_EQ(player.saved.size(), 1u);
    EXPECT_EQ(player.saved[0], player.profile);
    EXPECT_FALSE(game.profileScreen.askingReset);
    EXPECT_EQ(game.profileScreen.editRow, EditProfileRow::RESET_ICON);

    frame(game, w, {Action::Confirm});
    EXPECT_FALSE(game.profileScreen.askingReset) << "with no icon there is nothing to reset";
    EXPECT_EQ(game.audioCues.square, SquareSfxId::NONE);
}

// The mouse at (80, `y`), moved there this tick.
sys::PointerState mouseAt(int y) { return {.cursor = {80, y}, .onScreen = true, .moved = true}; }

TEST(ProfileScreens, TheEditMenuFollowsTheMouse) {
    GameContext game = atEditProfile();
    struct Line {
        int            y;
        EditProfileRow row;
    };
    // The setting's row takes its own line and its value's, 90 to 113.
    for (const Line& at : {Line{115, EditProfileRow::EXIT}, Line{30, EditProfileRow::USERNAME},
                           Line{41, EditProfileRow::USERNAME}, Line{54, EditProfileRow::ICON_EDITOR},
                           Line{66, EditProfileRow::ICON_LIBRARY}, Line{89, EditProfileRow::RESET_ICON},
                           Line{90, EditProfileRow::HIDE_STATS}, Line{104, EditProfileRow::HIDE_STATS},
                           Line{113, EditProfileRow::HIDE_STATS}, Line{114, EditProfileRow::EXIT},
                           Line{125, EditProfileRow::EXIT}}) {
        game.screens.cursorVisible = false;
        frame(game, {}, {}, {}, mouseAt(at.y));
        EXPECT_EQ(game.profileScreen.editRow, at.row) << at.y;
        EXPECT_TRUE(game.screens.cursorVisible) << "shown where it has gone";
        EXPECT_EQ(game.audioCues.square, SquareSfxId::NONE) << "the mouse cues nothing";
    }
    for (const int y : {29, 42, 53, 126}) {
        frame(game, {}, {}, {}, mouseAt(y));
        EXPECT_EQ(game.profileScreen.editRow, EditProfileRow::EXIT) << "no row is at " << y;
    }

    sys::PointerState still = mouseAt(32);
    still.moved             = false;
    frame(game, {}, {}, {}, still);
    EXPECT_EQ(game.profileScreen.editRow, EditProfileRow::EXIT) << "a mouse lying still leaves the cursor be";
    frame(game, {}, {Action::MenuUp}, {}, still);
    EXPECT_EQ(game.profileScreen.editRow, EditProfileRow::HIDE_STATS) << "to the pad";
}

TEST(ProfileScreens, TheEditMenuTakesAClick) {
    Player        player;
    ProfileWiring w    = player.wiring();
    int           libraries = 0;
    w.openIconLibrary       = [&libraries](GameContext&) { ++libraries; };
    const auto click        = [](int y) {
        sys::PointerState mouse = mouseAt(y);
        mouse.moved             = false;
        mouse.clicked           = true;
        return mouse;
    };

    GameContext game = atEditProfile(EditProfileRow::EXIT);
    frame(game, w, {}, {}, click(68));
    EXPECT_EQ(libraries, 1);
    EXPECT_EQ(game.profileScreen.editRow, EditProfileRow::ICON_LIBRARY) << "the row under it, not the cursor's";
    frame(game, w, {}, {}, click(44));
    EXPECT_EQ(libraries, 1) << "the heading is no row";
    frame(game, w, {}, {}, click(80));
    EXPECT_FALSE(game.profileScreen.askingReset) << "dimmed, with no icon to reset";
    player.profile.iconEdited = true;
    frame(game, w, {}, {}, click(80));
    EXPECT_TRUE(game.profileScreen.askingReset);

    game = atEditProfile();
    frame(game, w, {}, {}, click(32));
    EXPECT_TRUE(game.profileScreen.naming);

    game = atEditProfile();
    frame(game, w, {}, {}, click(116));
    EXPECT_EQ(game.flow.gameState, GameState::PROFILE);

    game = atEditProfile(EditProfileRow::ICON_LIBRARY);
    frame(game, w, {}, {}, {.cursor = {80, 130}, .onScreen = true, .rightClicked = true});
    EXPECT_EQ(game.flow.gameState, GameState::PROFILE);
    EXPECT_EQ(game.audioCues.square, SquareSfxId::CHANGE_SCREEN);
}

// The edit profile menu has the profile's back arrow: drawn while the mouse is over the picture, and a click on it
// returns to the profile as B does, the row under the cursor left alone.
TEST(ProfileScreens, TheEditMenusBackArrowIsTheMouses) {
    Player        player;
    ProfileWiring w     = player.wiring();
    const auto    arrow = [](const GameContext& game) {
        return named(contentOf(game.profileScreen, game.flow.gameState), "back-button").has_value();
    };
    GameContext game = atEditProfile(EditProfileRow::ICON_LIBRARY);
    EXPECT_FALSE(arrow(game)) << "no mouse";
    frame(game, w, {}, {}, mouseAt(60));
    EXPECT_TRUE(arrow(game));
    frame(game, w, {}, {}, {.cursor = {6, 6}, .onScreen = true, .clicked = true});
    EXPECT_EQ(game.flow.gameState, GameState::PROFILE);
    EXPECT_EQ(game.audioCues.square, SquareSfxId::CHANGE_SCREEN);
    EXPECT_FALSE(player.profile.iconEdited) << "no row was taken";
    EXPECT_TRUE(player.saved.empty());
}

// ── The name screen ─────────────────────────────────────────────────────────────────────────────

TEST(ProfileScreens, TheNameScreenOpensHoldingTheUsername) {
    Player player;
    player.profile.name = nameOf("mario");
    GameContext game    = atEditProfile();
    frame(game, player.wiring(), {Action::Confirm});
    EXPECT_EQ(game.profileScreen.name.row, sys::NameEntryRow::FIELD);
    EXPECT_FALSE(game.profileScreen.name.entered) << "A enters the field";
    EXPECT_EQ(game.flow.gameState, GameState::EDIT_PROFILE) << "a mode of the menu's state";
    EXPECT_TRUE(game.profileScreen.naming);
    EXPECT_EQ(sys::textFieldValue(game.profileScreen.name.field), "mario");
    EXPECT_EQ(game.profileScreen.name.field.limit, 8u);
    EXPECT_EQ(game.profileScreen.name.field.place, 0u);
    EXPECT_EQ(game.profileScreen.name.field.entry, sys::TextFieldEntry::IN_ORDER);
    EXPECT_EQ(game.audioCues.square, SquareSfxId::CHANGE_SCREEN);
}

// The pad and the keyboard write the one field, and Start saves what it holds, once.
TEST(ProfileScreens, FinishingTheNameSavesIt) {
    Player      player;
    const auto  w    = player.wiring();
    GameContext game = atNameScreen(w);
    frame(game, w, {Action::MenuUp});  // the space turns to `a`
    frame(game, w, {Action::Confirm});
    frame(game, w, {}, "Bc:9");        // lowercased, and the colon is on no name's wheel
    EXPECT_TRUE(player.saved.empty()) << "nothing is saved before the field is finished";
    EXPECT_FALSE(player.profile.name.has_value());

    frame(game, w, {Action::Start});
    EXPECT_EQ(player.profile.name, nameOf("abc9"));
    ASSERT_EQ(player.saved.size(), 1u);
    EXPECT_EQ(player.saved[0], player.profile);
    EXPECT_FALSE(game.profileScreen.naming);
    EXPECT_EQ(game.flow.gameState, GameState::EDIT_PROFILE);
    EXPECT_EQ(game.profileScreen.editRow, EditProfileRow::USERNAME);
    EXPECT_EQ(game.audioCues.square, SquareSfxId::TINK);
}

// Typing the eighth character leaves the name screen up; A on the eighth place finishes it.
TEST(ProfileScreens, AOnTheEighthPlaceFinishes) {
    Player      player;
    const auto  w    = player.wiring();
    GameContext game = atNameScreen(w);
    frame(game, w, {}, "abcdefgh");
    EXPECT_TRUE(game.profileScreen.naming);
    EXPECT_EQ(game.profileScreen.name.field.place, 7u);
    frame(game, w, {Action::Confirm});
    EXPECT_FALSE(game.profileScreen.naming);
    EXPECT_EQ(player.profile.name, nameOf("abcdefgh"));
    EXPECT_EQ(player.saved.size(), 1u);
}

TEST(ProfileScreens, BackingOutOfTheNameChangesNothing) {
    for (const Action way : {Action::Back, Action::LeaveField}) {
        Player player;
        player.profile.name = nameOf("mario");
        const auto  w       = player.wiring();
        GameContext game    = atNameScreen(w);
        frame(game, w, {Action::MenuUp});
        frame(game, w, {way});
        EXPECT_TRUE(game.profileScreen.naming) << "the first way out leaves the field";
        EXPECT_FALSE(game.profileScreen.name.entered);
        frame(game, w, {way});
        EXPECT_FALSE(game.profileScreen.naming);
        EXPECT_EQ(game.flow.gameState, GameState::EDIT_PROFILE);
        EXPECT_EQ(game.profileScreen.editRow, EditProfileRow::USERNAME);
        EXPECT_EQ(game.audioCues.square, SquareSfxId::CHANGE_SCREEN);
        EXPECT_EQ(player.profile.name, nameOf("mario"));
        EXPECT_TRUE(player.saved.empty());
    }
}

// `edit profile` takes a click anywhere along its row, the back arrow and the right button go back, and a click
// anywhere else does nothing.
TEST(ProfileScreens, TheProfileTakesTheMouse) {
    const auto at = [](int x, int y, bool right = false) {
        return sys::PointerState{
            .cursor = {x, y}, .onScreen = true, .clicked = !right, .rightClicked = right};
    };
    for (const int y : {126, 132, 137}) {
        GameContext game = atProfile();
        frame(game, {}, {}, {}, at(150, y));
        EXPECT_EQ(game.flow.gameState, GameState::EDIT_PROFILE) << y;
        EXPECT_EQ(game.audioCues.square, SquareSfxId::CHANGE_SCREEN);
    }
    for (const sys::PointerState& back : {at(8, 8), at(80, 60, true)}) {
        GameContext game = atProfile();
        frame(game, {}, {}, {}, back);
        EXPECT_EQ(game.flow.gameState, GameState::CONNECT_MENU);
        EXPECT_EQ(game.connect.menuRow, ConnectMenuRow::PROFILE);
        EXPECT_EQ(game.audioCues.square, SquareSfxId::CHANGE_SCREEN);
    }
    for (const int y : {60, 125, 138}) {
        GameContext game = atProfile();
        frame(game, {}, {}, {}, at(80, y));
        EXPECT_EQ(game.flow.gameState, GameState::PROFILE) << y;
        EXPECT_EQ(game.audioCues.square, SquareSfxId::NONE);
    }
}

// The arrow is there from the mouse's first move, through the menu and back, until the mouse leaves.
TEST(ProfileScreens, TheProfilesBackArrowIsTheMouses) {
    const auto  arrow = [](const GameContext& game) {
        return named(contentOf(game.profileScreen, game.flow.gameState), "back-button").has_value();
    };
    GameContext game = atProfile();
    EXPECT_FALSE(arrow(game));
    frame(game, {}, {}, {}, mouseAt(60));
    EXPECT_TRUE(arrow(game));
    sys::PointerState still = mouseAt(60);
    still.moved             = false;
    frame(game, {}, {Action::Confirm}, {}, still);
    frame(game, {}, {Action::Back}, {}, still);
    EXPECT_EQ(game.flow.gameState, GameState::PROFILE);
    EXPECT_TRUE(arrow(game));
    frame(game, {});
    EXPECT_FALSE(arrow(game)) << "gone from the window";

    GameContext opened;
    opened.joypad.pointer = still;
    sys::openProfile(opened);
    EXPECT_TRUE(arrow(opened)) << "already in the window";
}

// The shared back arrow backs out as Escape does, to whichever screen raised the name, and so does the right button.
TEST(ProfileScreens, TheMouseBacksOutOfTheNameScreen) {
    const sys::PointerState arrow{.cursor = {8, 8}, .onScreen = true, .clicked = true};
    const sys::PointerState right{.cursor = {80, 64}, .onScreen = true, .rightClicked = true};
    for (const auto& [required, click] : {std::pair{false, arrow}, std::pair{true, arrow},
                                          std::pair{false, right}, std::pair{true, right}}) {
        Player      player;
        const auto  w    = player.wiring();
        GameContext game = required ? atRequiredName(w) : atNameScreen(w);
        EXPECT_FALSE(game.profileScreen.mouseHere);
        frame(game, w, {}, "abc", mouseAt(64));
        EXPECT_TRUE(game.profileScreen.mouseHere);
        EXPECT_TRUE(game.profileScreen.naming) << "the mouse does nothing else there";
        if (click.rightClicked) {
            frame(game, w, {}, {}, click);
            EXPECT_TRUE(game.profileScreen.naming) << "the right button leaves the entered field first";
            EXPECT_FALSE(game.profileScreen.name.entered);
        }
        frame(game, w, {}, {}, click);
        EXPECT_FALSE(game.profileScreen.naming);
        EXPECT_EQ(game.flow.gameState,
                  required ? GameState::USERNAME_REQUIRED : GameState::EDIT_PROFILE);
        EXPECT_EQ(game.audioCues.square, SquareSfxId::CHANGE_SCREEN);
        EXPECT_EQ(player.profile, PlayerProfile{});
        EXPECT_TRUE(player.saved.empty());
    }

    GameContext clicked = atEditProfile();
    sys::PointerState row = mouseAt(32);
    row.clicked           = true;
    frame(clicked, {}, {}, {}, row);
    EXPECT_TRUE(clicked.profileScreen.mouseHere) << "there at once, for the click that opened it";
}

TEST(ProfileScreens, ANameOfSpacesLeavesNoUsernameSet) {
    Player player;
    player.profile.name = nameOf("mario");
    const auto  w       = player.wiring();
    GameContext game    = atNameScreen(w);
    sys::openTextField(game.profileScreen.name.field, 8, sys::kNameWheel, sys::TextFieldEntry::IN_ORDER);
    frame(game, w, {Action::Start});
    EXPECT_EQ(player.profile.name, std::nullopt);
    EXPECT_EQ(player.saved.size(), 1u);
}

TEST(ProfileScreens, WithNoProfileTheNameScreenChangesNothing) {
    GameContext game = atNameScreen({});
    EXPECT_EQ(sys::textFieldValue(game.profileScreen.name.field), "");
    frame(game, {}, {Action::Start});
    EXPECT_FALSE(game.profileScreen.naming);
    EXPECT_EQ(game.flow.gameState, GameState::EDIT_PROFILE);
}

// The host declares text input exactly while the name screen is up.
TEST(ProfileScreens, TheNameScreenAloneTypes) {
    GameContext game = atProfile();
    EXPECT_FALSE(sys::profileNaming(game));
    game = atEditProfile();
    EXPECT_FALSE(sys::profileNaming(game));
    game = atNameScreen({});
    EXPECT_TRUE(sys::profileNaming(game));
    EXPECT_TRUE(sys::textFieldFocused(game));
    game.flow.gameState = GameState::PROFILE;
    EXPECT_FALSE(sys::profileNaming(game)) << "the mode belongs to the menu's state";
    EXPECT_FALSE(sys::textFieldFocused(game));

    game = atNotice();
    EXPECT_FALSE(sys::profileNaming(game)) << "the notice has no field of its own";
    game = atRequiredName({});
    EXPECT_TRUE(sys::profileNaming(game));
    EXPECT_TRUE(sys::textFieldFocused(game));
}

// ── The notice that a username is required ──────────────────────────────────────────────────────

TEST(ProfileScreens, TheNoticeOpensAfresh) {
    GameContext game           = atEditProfile(EditProfileRow::EXIT);
    game.profileScreen.naming  = true;
    game.screens.cursorVisible = false;
    game.audioCues             = sys::AudioCues{};
    sys::openUsernameRequired(game);
    EXPECT_EQ(game.flow.gameState, GameState::USERNAME_REQUIRED);
    EXPECT_EQ(game.profileScreen, ProfileScreenState{});
    EXPECT_EQ(game.audioCues.square, SquareSfxId::CHANGE_SCREEN);
    EXPECT_TRUE(game.screens.cursorVisible);
    EXPECT_EQ(game.flow.timer1, sys::kScreenBlinkFrames);
}

TEST(ProfileScreens, BackFromTheNoticeReturnsToTheTitle) {
    Player      player;
    GameContext game = atNotice();
    frame(game, player.wiring(), {Action::Back});
    EXPECT_EQ(game.flow.gameState, GameState::INIT_TITLE_SCREEN);
    EXPECT_EQ(game.audioCues.square, SquareSfxId::CHANGE_SCREEN);
    EXPECT_TRUE(player.saved.empty());

    for (const Action press : {Action::MenuUp, Action::MenuDown, Action::MenuLeft, Action::MenuRight,
                               Action::Select}) {
        GameContext still = atNotice();
        frame(still, player.wiring(), {press});
        EXPECT_EQ(still.flow.gameState, GameState::USERNAME_REQUIRED);
        EXPECT_EQ(still.profileScreen, ProfileScreenState{});
        EXPECT_EQ(still.audioCues.square, SquareSfxId::NONE);
    }
}

TEST(ProfileScreens, TheRightButtonLeavesTheNotice) {
    GameContext game = atNotice();
    frame(game, {}, {}, {}, {.cursor = {80, 64}, .onScreen = true, .rightClicked = true});
    EXPECT_EQ(game.flow.gameState, GameState::INIT_TITLE_SCREEN);
    EXPECT_EQ(game.audioCues.square, SquareSfxId::CHANGE_SCREEN);
}

// On the name screen, over the menu or over the notice, the left button on the picked place's up arrow turns it as Up
// does, on its down arrow as Down does, and on a place picks it, as on the connect screens' fields.
TEST(ProfileScreens, TheMouseTurnsAndPicksTheNamesPlaces) {
    for (const bool required : {false, true}) {
        Player      player;
        const auto  w     = player.wiring();
        GameContext game  = required ? atRequiredName(w) : atNameScreen(w);
        const auto  click = [&](int x, int y) {
            frame(game, w, {}, {}, {.cursor = {x, y}, .onScreen = true, .clicked = true});
        };
        const auto& field = game.profileScreen.name.field;
        ASSERT_EQ(field.place, 0u);

        click(50, 58);
        EXPECT_EQ(field.text[0], 'a') << "up, from the space to the wheel's first";
        EXPECT_EQ(game.audioCues.square, SquareSfxId::TINK);
        click(50, 58);
        EXPECT_EQ(field.text[0], 'b');
        click(50, 74);
        EXPECT_EQ(field.text[0], 'a') << "down";

        click(48 + 5 * 8 + 2, 66);
        EXPECT_EQ(field.place, 1u) << "a place past what is written picks the first after it";
        EXPECT_EQ(game.audioCues.square, SquareSfxId::NONE);
        click(48 + 2, 66);
        EXPECT_EQ(field.place, 0u);

        click(80, 120);
        EXPECT_EQ(field.text[0], 'a') << "a click on neither does nothing";
        EXPECT_EQ(field.place, 0u);
        EXPECT_TRUE(game.profileScreen.naming);
        EXPECT_TRUE(player.saved.empty());
    }
}

// The name screen is the shared one: `confirm` makes what is written the username and saves the profile, and `cancel`
// leaves the username as it was; while a choice has the cursor the field takes no typed text.
TEST(ProfileScreens, TheNameScreensConfirmSavesAndCancelDoesNot) {
    {
        Player      player;
        const auto  w    = player.wiring();
        GameContext game = atNameScreen(w);
        frame(game, w, {}, "kit");
        frame(game, w, {Action::NextField});
        EXPECT_EQ(game.profileScreen.name.row, sys::NameEntryRow::CONFIRM);
        EXPECT_FALSE(sys::profileNaming(game)) << "no text input on a choice";
        frame(game, w, {Action::Confirm});
        EXPECT_FALSE(game.profileScreen.naming);
        ASSERT_EQ(player.saved.size(), 1u);
        EXPECT_EQ(player.profile.name, nameOf("kit"));
    }
    {
        Player      player;
        const auto  w    = player.wiring();
        GameContext game = atNameScreen(w);
        frame(game, w, {}, "kit");
        frame(game, w, {Action::NextField});
        frame(game, w, {Action::MenuDown});
        frame(game, w, {Action::Confirm});
        EXPECT_FALSE(game.profileScreen.naming);
        EXPECT_TRUE(player.saved.empty());
        EXPECT_FALSE(player.profile.name.has_value());
    }
}

// The left button on `b back` does what B does, and anywhere else on the screen what A does: on `a continue`, in
// the words, in the blank above them, and on the presses' line short of the middle of the space between the two.
TEST(ProfileScreens, TheMouseGoesOnFromTheNoticeAnywhereButBack) {
    for (const auto [x, y] : {std::pair{8, 134}, std::pair{95, 134}, std::pair{80, 64}, std::pair{80, 2},
                              std::pair{120, 129}, std::pair{120, 142}}) {
        GameContext game = atNotice();
        frame(game, {}, {}, {}, {.cursor = {x, y}, .onScreen = true, .clicked = true});
        EXPECT_EQ(game.flow.gameState, GameState::USERNAME_REQUIRED) << x << "," << y;
        EXPECT_TRUE(game.profileScreen.naming) << x << "," << y;
        EXPECT_EQ(game.audioCues.square, SquareSfxId::CHANGE_SCREEN) << x << "," << y;
    }
    for (const int x : {96, 120, 159}) {
        GameContext game = atNotice();
        frame(game, {}, {}, {}, {.cursor = {x, 134}, .onScreen = true, .clicked = true});
        EXPECT_EQ(game.flow.gameState, GameState::INIT_TITLE_SCREEN) << x;
        EXPECT_FALSE(game.profileScreen.naming) << x;
    }
    GameContext moved = atNotice();
    frame(moved, {}, {}, {}, {.cursor = {40, 134}, .onScreen = true, .moved = true});
    EXPECT_EQ(moved.flow.gameState, GameState::USERNAME_REQUIRED) << "moving it does nothing";
    EXPECT_FALSE(moved.profileScreen.naming);
    EXPECT_EQ(moved.audioCues.square, SquareSfxId::NONE);
}

TEST(ProfileScreens, TheNoticeGoesOnToTheNameScreen) {
    for (const Action press : {Action::Confirm, Action::Start}) {
        Player      player;
        GameContext game = atNotice();
        frame(game, player.wiring(), {press});
        EXPECT_EQ(game.flow.gameState, GameState::USERNAME_REQUIRED) << "a mode of the notice's state";
        EXPECT_TRUE(game.profileScreen.naming);
        EXPECT_EQ(sys::textFieldValue(game.profileScreen.name.field), "");
        EXPECT_EQ(game.profileScreen.name.field.limit, 8u);
        EXPECT_EQ(game.audioCues.square, SquareSfxId::CHANGE_SCREEN);
    }
}

// The menu two-player Start was asking for, opened as Start opens it.
TEST(ProfileScreens, ARequiredNameOpensTheConnectionMenu) {
    Player      player;
    const auto  w        = player.wiring();
    GameContext game     = atRequiredName(w);
    game.connect.menuRow = ConnectMenuRow::PROFILE;
    frame(game, w, {}, "mario");
    frame(game, w, {Action::Start});
    EXPECT_EQ(player.profile.name, nameOf("mario"));
    ASSERT_EQ(player.saved.size(), 1u);
    EXPECT_EQ(player.saved[0], player.profile);
    EXPECT_EQ(game.flow.gameState, GameState::CONNECT_MENU);
    EXPECT_EQ(game.connect.menuRow, ConnectMenuRow::DIRECT);
    EXPECT_FALSE(game.profileScreen.naming);
    EXPECT_EQ(game.audioCues.square, SquareSfxId::CHANGE_SCREEN);
}

TEST(ProfileScreens, ARequiredNameOfSpacesReturnsToTheNotice) {
    Player      player;
    const auto  w    = player.wiring();
    GameContext game = atRequiredName(w);
    frame(game, w, {Action::Start});
    EXPECT_EQ(player.profile.name, std::nullopt);
    EXPECT_EQ(game.flow.gameState, GameState::USERNAME_REQUIRED);
    EXPECT_FALSE(game.profileScreen.naming);
    EXPECT_EQ(game.audioCues.square, SquareSfxId::CHANGE_SCREEN);
}

TEST(ProfileScreens, BackingOutOfARequiredNameReturnsToTheNotice) {
    for (const Action way : {Action::Back, Action::LeaveField}) {
        Player      player;
        const auto  w    = player.wiring();
        GameContext game = atRequiredName(w);
        frame(game, w, {Action::MenuUp});  // something is written, and is not kept
        frame(game, w, {way});
        EXPECT_TRUE(game.profileScreen.naming) << "the first way out leaves the field";
        EXPECT_FALSE(game.profileScreen.name.entered);
        frame(game, w, {way});
        EXPECT_EQ(game.flow.gameState, GameState::USERNAME_REQUIRED);
        EXPECT_FALSE(game.profileScreen.naming);
        EXPECT_EQ(game.audioCues.square, SquareSfxId::CHANGE_SCREEN);
        EXPECT_EQ(player.profile, PlayerProfile{});
        EXPECT_TRUE(player.saved.empty());
    }
}

// ── The installer ───────────────────────────────────────────────────────────────────────────────

TEST(ProfileScreens, TheInstallerFillsItsSlots) {
    Player                   player;
    sys::GameStateDispatcher dispatcher;
    sys::installProfileScreens(dispatcher, player.wiring());

    GameContext game = atProfile();
    dispatcher.tick(game, actionSet({Action::Confirm}));
    EXPECT_EQ(game.flow.gameState, GameState::EDIT_PROFILE);
    dispatcher.tick(game, {});
    dispatcher.tick(game, actionSet({Action::Confirm}));
    EXPECT_TRUE(game.profileScreen.naming);
    dispatcher.tick(game, {});
    dispatcher.tick(game, actionSet({Action::Confirm}));  // into the field
    dispatcher.tick(game, {}, "ab");
    dispatcher.tick(game, actionSet({Action::Start}));
    EXPECT_EQ(player.profile.name, nameOf("ab"));
    EXPECT_EQ(player.saved.size(), 1u);

    GameContext notice = atNotice();
    dispatcher.tick(notice, {});
    dispatcher.tick(notice, actionSet({Action::Confirm}));
    EXPECT_TRUE(notice.profileScreen.naming);
}

// ── The pictures ────────────────────────────────────────────────────────────────────────────────

TEST(ProfileScreens, OnlyItsThreeStatesDrawThroughIt) {
    for (std::size_t i = 0; i < sys::kGameStateCount; ++i) {
        const auto state = static_cast<GameState>(i);
        EXPECT_EQ(kirpich::render::profileScreenShown(state),
                  state == GameState::PROFILE || state == GameState::EDIT_PROFILE ||
                      state == GameState::USERNAME_REQUIRED)
            << "state " << i;
    }
}

// Two tiles of the gameplay sheet, $AE over $AF, each beside its mirror image, through the first object
// palette.
TEST(ProfileScreens, TheFaceIsTwoTilesAndTheirMirrors) {
    const auto face = kirpich::render::RoleFace("profile-face", kirpich::SerialRole::MASTER, 50, 60, kAtlas, kRamp);
    ASSERT_EQ(face.size(), 4u);
    struct Quarter {
        std::string_view key;
        int              x, y, tile;
        bool             flipX;
    };
    for (const Quarter& want : {Quarter{"profile-face-tl", 50, 60, 0xAE - 0x30, false},
                                Quarter{"profile-face-tr", 58, 60, 0xAE - 0x30, true},
                                Quarter{"profile-face-bl", 50, 68, 0xAF - 0x30, false},
                                Quarter{"profile-face-br", 58, 68, 0xAF - 0x30, true}}) {
        const auto got = named(face, want.key);
        ASSERT_TRUE(got.has_value()) << want.key;
        EXPECT_EQ(got->x, want.x) << want.key;
        EXPECT_EQ(got->y, want.y) << want.key;
        EXPECT_EQ(got->tile, want.tile) << want.key;
        EXPECT_EQ(got->flipX, want.flipX) << want.key;
        EXPECT_EQ(got->atlas, kAtlas.gameplay) << want.key;
        EXPECT_EQ(got->palette, kAtlas.palettes[kRamp].sprite0) << want.key;
    }
}

// The question mark is one 16 x 16 picture in four cells of the extras sheet, through the font's object
// palette.
TEST(ProfileScreens, TheQuestionMarkIsOnePictureInQuarters) {
    const auto mark = kirpich::render::QuestionMark("q", 50, 60, kAtlas, kRamp);
    ASSERT_EQ(mark.size(), 4u);
    const auto sheet = kirpich::render::glyphExtraSheet();
    for (const retropp::Sprite& quarter : mark) {
        EXPECT_EQ(quarter.atlas, kAtlas.glyphExtras);
        EXPECT_EQ(quarter.palette, kAtlas.palettes[kRamp].fontSprite);
        for (int row = 0; row < 8; ++row) {
            for (int col = 0; col < 8; ++col) {
                const auto artRow = static_cast<std::size_t>(quarter.y - 60 + row);
                const auto artCol = static_cast<std::size_t>(quarter.x - 50 + col);
                const auto at     = static_cast<std::size_t>(
                    row * kirpich::render::kGlyphExtraSheetWidth + quarter.tile * 8 + col);
                EXPECT_EQ(sheet[at], kirpich::render::kQuestionArt[artRow][artCol] == '#' ? 0 : 1)
                    << quarter.key.value << " " << row << "," << col;
            }
        }
    }
    EXPECT_TRUE(named(mark, "q-tl").has_value());
    EXPECT_TRUE(named(mark, "q-br").has_value());
}

// Each label stands at x 16 and each value ends at x 152, whatever its length; `edit profile`, the row the
// cursor stands on, starts at x 24.
TEST(ProfileScreens, TheProfileDrawsTheNameAndTheFigures) {
    const PlayerProfile  player{.name = nameOf("eight888")};
    const ProfileFigures figures{.score = 4'294'967'295, .achievements = 36, .playSeconds = 3'720};
    const auto           content = contentOf({}, GameState::PROFILE, player, figures);

    EXPECT_TRUE(drawn(content, Glyphs("profile", 52, 16, 8, kAtlas, kRamp))) << "the heading";
    EXPECT_TRUE(drawn(content, kirpich::render::RoleFace("profile-face", kirpich::SerialRole::MASTER,
                                                          72, 28, kAtlas, kRamp))) << "the face";
    EXPECT_TRUE(drawn(content, Glyphs("username", 16, 52, 8, kAtlas, kRamp)));
    EXPECT_TRUE(drawn(content, Glyphs("eight888", 88, 52, 8, kAtlas, kRamp)));
    EXPECT_TRUE(drawn(content, Glyphs("all-time", 48, 68, 8, kAtlas, kRamp))) << "centered, in ink";
    EXPECT_TRUE(drawn(content, Glyphs("score", 16, 80, 8, kAtlas, kRamp)));
    EXPECT_TRUE(drawn(content, Glyphs("4294967295", 72, 80, 8, kAtlas, kRamp)));
    EXPECT_TRUE(drawn(content, Glyphs("achievements", 16, 92, 8, kAtlas, kRamp)));
    EXPECT_TRUE(drawn(content, Glyphs("36", 136, 92, 8, kAtlas, kRamp)));
    EXPECT_TRUE(drawn(content, Glyphs("play time", 16, 104, 8, kAtlas, kRamp)));
    EXPECT_TRUE(drawn(content, Glyphs("1h 02m", 104, 104, 8, kAtlas, kRamp)));
    EXPECT_TRUE(drawn(content, Glyphs("won-lost", 16, 116, 8, kAtlas, kRamp)));
    EXPECT_TRUE(drawn(content, Glyphs("0-0", 128, 116, 8, kAtlas, kRamp))) << "no match played";
    EXPECT_TRUE(drawn(content, Glyphs("edit profile", 24, 128, 8, kAtlas, kRamp)));
}

TEST(ProfileScreens, AllTimeAloneIsUnderlined) {
    const auto content = contentOf({}, GameState::PROFILE);
    EXPECT_TRUE(drawn(content, Glyphs("all-time", 48, 68, 8, kAtlas, kRamp,
                                      kirpich::render::GlyphUnderline{.offset = {.y = 1}})))
        << "a pixel clear of the letters";
    EXPECT_EQ(std::count_if(content.begin(), content.end(),
                            [](const retropp::Sprite& s) {
                                return std::string_view{s.key.value}.starts_with("glyph-line-");
                            }),
              8);
}

// With no username set the profile says so: `player` where the name stands, and a question mark where the
// face does. The figures show all the same.
TEST(ProfileScreens, APlayerWithNoUsernameIsAQuestionMark) {
    const auto content = contentOf({}, GameState::PROFILE);
    EXPECT_TRUE(drawn(content, Glyphs("player", 104, 52, 8, kAtlas, kRamp)));
    EXPECT_TRUE(drawn(content,
                      kirpich::render::QuestionMark("profile-unnamed", 72, 28, kAtlas, kRamp)));
    EXPECT_FALSE(named(content, "profile-face-tl").has_value());

    const auto set = contentOf({}, GameState::PROFILE, {.name = nameOf("mario")});
    EXPECT_TRUE(named(set, "profile-face-tl").has_value());
    EXPECT_FALSE(named(set, "profile-unnamed-tl").has_value());
    EXPECT_TRUE(drawn(content, Glyphs("0", 144, 80, 8, kAtlas, kRamp))) << "an empty score reads 0";
}

// The picture is the icon once one is saved, Mario's face before, and the question mark for a player with no
// username, icon or none.
TEST(ProfileScreens, ASavedIconStandsInTheFacesPlace) {
    const auto drawnIcon =
        contentOf({}, GameState::PROFILE, {.name = nameOf("mario"), .iconEdited = true});
    const auto icon = named(drawnIcon, "profile-icon");
    ASSERT_TRUE(icon.has_value());
    EXPECT_EQ(icon->x, 72);
    EXPECT_EQ(icon->y, 28);
    EXPECT_EQ(icon->atlas, kOwnIcon.id);
    EXPECT_FALSE(named(drawnIcon, "profile-face-tl").has_value());

    const auto undrawn = contentOf({}, GameState::PROFILE, {.name = nameOf("mario")});
    EXPECT_FALSE(named(undrawn, "profile-icon").has_value());
    EXPECT_TRUE(named(undrawn, "profile-face-tl").has_value());

    const auto unnamed = contentOf({}, GameState::PROFILE, {.iconEdited = true});
    EXPECT_FALSE(named(unnamed, "profile-icon").has_value());
    EXPECT_TRUE(named(unnamed, "profile-unnamed-tl").has_value());
}

TEST(ProfileScreens, TheProfilesCursorBlinksBeforeEditProfile) {
    const auto cursor = Glyphs("-", 8, 128, 8, kAtlas, kRamp);
    EXPECT_TRUE(drawn(contentOf({}, GameState::PROFILE, {}, {}, true), cursor));
    EXPECT_FALSE(drawn(contentOf({}, GameState::PROFILE, {}, {}, false), cursor));
}

// The three rows about the icon stand indented under their heading, with the cursor indented as they are; the
// setting's value takes the line under its row, so `exit` stands a line further down.
TEST(ProfileScreens, TheEditMenuDrawsItsRowsAndCursor) {
    struct Row {
        EditProfileRow   row;
        std::string_view word;
        int              x, y;
    };
    const PlayerProfile player{.iconEdited = true};
    for (const Row& at : {Row{EditProfileRow::USERNAME, "username", 24, 32},
                          Row{EditProfileRow::ICON_EDITOR, "icon editor", 40, 56},
                          Row{EditProfileRow::ICON_LIBRARY, "icon library", 40, 68},
                          Row{EditProfileRow::RESET_ICON, "reset icon", 40, 80},
                          Row{EditProfileRow::HIDE_STATS, "hide my 1p stats", 24, 92},
                          Row{EditProfileRow::EXIT, "exit", 24, 116}}) {
        const auto content = contentOf({.editRow = at.row}, GameState::EDIT_PROFILE, player);
        const auto cursor  = Glyphs("-", at.x - 16, at.y, 8, kAtlas, kRamp);
        EXPECT_TRUE(drawn(content, Glyphs("edit profile", 32, 16, 8, kAtlas, kRamp)));
        EXPECT_TRUE(drawn(content, Glyphs("user icon", 24, 44, 8, kAtlas, kRamp))) << "the heading";
        EXPECT_TRUE(drawn(content, Glyphs(at.word, at.x, at.y, 8, kAtlas, kRamp))) << at.word;
        EXPECT_TRUE(drawn(content, cursor)) << at.word;
        EXPECT_FALSE(drawn(contentOf({.editRow = at.row}, GameState::EDIT_PROFILE, player, {}, false), cursor))
            << at.word;
        for (const retropp::Sprite& glyph : content) {
            EXPECT_LE(glyph.y, 116) << "nothing stands under `exit`";
        }
    }
}

// `reset icon` is dimmed until there is an icon, and its question takes the menu's place.
TEST(ProfileScreens, TheEditMenuDimsResetIcon) {
    const ProfileScreenState onReset{.editRow = EditProfileRow::RESET_ICON};
    auto                     content = contentOf(onReset, GameState::EDIT_PROFILE);
    EXPECT_TRUE(drawn(content, DimGlyphs("reset icon", 40, 80, 8, kAtlas, kRamp)));
    EXPECT_TRUE(drawn(content, Glyphs("-", 24, 80, 8, kAtlas, kRamp))) << "the cursor still stands there";
    content = contentOf(onReset, GameState::EDIT_PROFILE, {.iconEdited = true});
    EXPECT_TRUE(drawn(content, Glyphs("reset icon", 40, 80, 8, kAtlas, kRamp)));

    const auto asking   = contentOf({.askingReset = true}, GameState::EDIT_PROFILE, {.iconEdited = true});
    const auto question = std::get<retropp::SpriteContent>(
        kirpich::render::YesNoQuestion("expected", "reset icon", "erase", "your icon", false, true, kAtlas,
                                       kRamp).content).sprites;
    EXPECT_TRUE(drawn(asking, {question.begin(), question.end()}));
    EXPECT_EQ(asking.size(), question.size());
}

// The name screen stands in the menu's place: its title and the eight centered places, the picked one
// with its arrows, and an underscore in every empty place, so the name's length always shows.
TEST(ProfileScreens, TheNameScreenDrawsTheField) {
    ProfileScreenState ui{.naming = true};
    sys::openTextField(ui.name.field, 8, sys::kNameWheel, sys::TextFieldEntry::IN_ORDER);
    sys::typeIntoTextField(ui.name.field, "abc");
    ui.name.entered    = true;
    const auto content = contentOf(ui, GameState::EDIT_PROFILE);

    EXPECT_TRUE(drawn(content, Glyphs("username", 48, 16, 8, kAtlas, kRamp))) << "the title";
    EXPECT_TRUE(drawn(content, SelectedGlyphs("abc", 48, 64, 8, kAtlas, kRamp)));
    EXPECT_TRUE(drawn(content, SelectedGlyphs("_____", 72, 64, 8, kAtlas, kRamp)));
    EXPECT_EQ(glyphsAt(content, 64), 8) << "all eight places show";
    const auto up = named(content, "profile-field-up");
    ASSERT_TRUE(up.has_value());
    EXPECT_EQ(up->x, 72) << "over the fourth place";
    EXPECT_EQ(up->y, 56);
    EXPECT_TRUE(named(content, "profile-field-down").has_value());
    EXPECT_FALSE(drawn(content, Glyphs("exit", 24, 116, 8, kAtlas, kRamp))) << "the menu is gone";

    EXPECT_FALSE(named(content, "back-button").has_value()) << "no mouse";
    ui.name.mouseHere = true;
    for (const GameState state : {GameState::EDIT_PROFILE, GameState::USERNAME_REQUIRED}) {
        EXPECT_TRUE(named(contentOf(ui, state), "back-button").has_value());
    }
    ui.name.mouseHere = false;

    const auto overNotice = contentOf(ui, GameState::USERNAME_REQUIRED);
    EXPECT_TRUE(drawn(overNotice, {content.begin(), content.end()})) << "the same screen over the notice";
    EXPECT_EQ(overNotice.size(), content.size());
}

// The notice's two sentences, each wrapped on its words and centered a line at a time, over its presses.
TEST(ProfileScreens, TheNoticeDrawsItsLinesAndPresses) {
    const auto content = contentOf({}, GameState::USERNAME_REQUIRED);
    struct Line {
        std::string_view text;
        int              x, y;
    };
    std::size_t glyphs = 0;
    for (const Line& at : {Line{"a username is", 28, 28}, Line{"required for", 32, 40},
                           Line{"online play.", 32, 52}, Line{"an optional icon", 16, 64},
                           Line{"can be selected or", 8, 76}, Line{"created in the", 24, 88},
                           Line{"profile editor", 24, 100}, Line{"a continue  b back", 8, 132}}) {
        const auto line = Glyphs(at.text, at.x, at.y, 8, kAtlas, kRamp);
        EXPECT_TRUE(drawn(content, line)) << at.text;
        glyphs += line.size();
    }
    EXPECT_EQ(content.size(), glyphs) << "and nothing else: no heading and no cursor";

    namespace layout = kirpich::render::profile;
    EXPECT_EQ(kirpich::render::noticeLineCount(layout::kRequiredPassages, layout::kNoticeWidth),
              layout::kRequiredMaxLines);
}

// ── The profile's pages ─────────────────────────────────────────────────────────────────────────

using kirpich::ProfilePage;

// Left and Right step the page with TINK, Single Player at the left end and Multiplayer at the right, each an end
// stop that says nothing. The screen opens on All-Time.
TEST(ProfileScreens, TheProfileStepsItsPages) {
    GameContext game = atProfile();
    EXPECT_EQ(game.profileScreen.page, ProfilePage::ALL_TIME);
    struct Step {
        Action      press;
        ProfilePage page;
        SquareSfxId cue;
    };
    for (const Step& s : {Step{Action::MenuLeft, ProfilePage::SINGLE_PLAYER, SquareSfxId::TINK},
                          Step{Action::MenuLeft, ProfilePage::SINGLE_PLAYER, SquareSfxId::NONE},
                          Step{Action::MenuRight, ProfilePage::ALL_TIME, SquareSfxId::TINK},
                          Step{Action::MenuRight, ProfilePage::MULTIPLAYER, SquareSfxId::TINK},
                          Step{Action::MenuRight, ProfilePage::MULTIPLAYER, SquareSfxId::NONE}}) {
        frame(game, {}, {s.press});
        EXPECT_EQ(game.profileScreen.page, s.page);
        EXPECT_EQ(game.audioCues.square, s.cue);
        EXPECT_EQ(game.flow.gameState, GameState::PROFILE);
    }

    sys::openProfile(game);
    EXPECT_EQ(game.profileScreen.page, ProfilePage::ALL_TIME) << "opening the profile again starts on All-Time";
}

// The page selector is the shared selector: a click on a page's arrow steps the page as Left and Right do, where
// no arrow is drawn a click does nothing, and a click on the word - anywhere on its line - cycles to the next page,
// round from the last to the first.
TEST(ProfileScreens, ThePageSelectorTakesAClick) {
    const auto click = [](int x) {
        return sys::PointerState{.cursor = {x, 70}, .onScreen = true, .clicked = true};
    };
    GameContext game = atProfile();
    frame(game, {}, {}, {}, click(34));  // All-Time's left arrow, at 32
    EXPECT_EQ(game.profileScreen.page, ProfilePage::SINGLE_PLAYER);
    EXPECT_EQ(game.audioCues.square, SquareSfxId::TINK);
    frame(game, {}, {}, {}, click(14));  // where Single Player's left arrow would stand
    EXPECT_EQ(game.profileScreen.page, ProfilePage::SINGLE_PLAYER);
    EXPECT_EQ(game.audioCues.square, SquareSfxId::NONE);
    frame(game, {}, {}, {}, click(142));  // Single Player's right arrow, at 140
    EXPECT_EQ(game.profileScreen.page, ProfilePage::ALL_TIME);
    frame(game, {}, {}, {}, click(121));  // All-Time's right arrow, at 120
    EXPECT_EQ(game.profileScreen.page, ProfilePage::MULTIPLAYER);
    frame(game, {}, {}, {}, click(80));  // the word itself, at the last page: round to the first
    EXPECT_EQ(game.profileScreen.page, ProfilePage::SINGLE_PLAYER);
    EXPECT_EQ(game.audioCues.square, SquareSfxId::TINK);
    frame(game, {}, {}, {}, click(80));  // the word cycles on
    EXPECT_EQ(game.profileScreen.page, ProfilePage::ALL_TIME);
    frame(game, {}, {}, {}, click(4));  // anywhere on the word's line is the selector's
    EXPECT_EQ(game.profileScreen.page, ProfilePage::MULTIPLAYER);
    EXPECT_EQ(game.flow.gameState, GameState::PROFILE);
}

// Each page's word is centered and underlined with its arrows a glyph's space either side, where a page lies.
TEST(ProfileScreens, EachPageDrawsItsWordAndArrows) {
    struct Page {
        ProfilePage           page;
        std::string_view      word;
        int                   x;
        std::optional<int>    left, right;
    };
    for (const Page& at : {Page{ProfilePage::SINGLE_PLAYER, "single player", 28, std::nullopt, 140},
                           Page{ProfilePage::ALL_TIME, "all-time", 48, 32, 120},
                           Page{ProfilePage::MULTIPLAYER, "multiplayer", 36, 20, std::nullopt}}) {
        const auto content = contentOf({.page = at.page}, GameState::PROFILE);
        EXPECT_TRUE(drawn(content, Glyphs(at.word, at.x, 68, 8, kAtlas, kRamp,
                                          kirpich::render::GlyphUnderline{.offset = {.y = 1}})))
            << at.word;
        const auto left  = named(content, "profile-page-left");
        const auto right = named(content, "profile-page-right");
        ASSERT_EQ(left.has_value(), at.left.has_value()) << at.word;
        ASSERT_EQ(right.has_value(), at.right.has_value()) << at.word;
        if (left) EXPECT_EQ(left->x, *at.left) << at.word;
        if (right) EXPECT_EQ(right->x, *at.right) << at.word;
        if (left) EXPECT_EQ(left->y, 68);
        if (right) EXPECT_EQ(right->y, 68);
    }
}

// Each page's four rows: Single Player the three game types' rounds, score, lines and tetrises; All-Time the
// score, achievements, play time and won-lost record; Multiplayer the matches, those won and lost, and the rounds.
TEST(ProfileScreens, EachPageDrawsItsFigures) {
    const ProfileFigures figures{.score             = 9,
                                 .achievements      = 8,
                                 .playSeconds       = 60,
                                 .onePlayerRounds   = 11,
                                 .onePlayerScore    = 22,
                                 .onePlayerLines    = 33,
                                 .onePlayerTetrises = 44,
                                 .matches           = 7,
                                 .matchesWon        = 5,
                                 .matchesLost       = 2,
                                 .twoPlayerRounds   = 31};
    struct Figure {
        std::string_view label;
        std::string_view value;
    };
    struct Page {
        ProfilePage                page;
        std::array<Figure, 4>      rows;
    };
    for (const Page& at :
         {Page{ProfilePage::SINGLE_PLAYER, {{{"rounds", "11"}, {"score", "22"}, {"lines", "33"}, {"tetrises", "44"}}}},
          Page{ProfilePage::ALL_TIME,
               {{{"score", "9"}, {"achievements", "8"}, {"play time", "1m 00s"}, {"won-lost", "5-2"}}}},
          Page{ProfilePage::MULTIPLAYER, {{{"matches", "7"}, {"won", "5"}, {"lost", "2"}, {"rounds", "31"}}}}}) {
        const auto content = contentOf({.page = at.page}, GameState::PROFILE, {}, figures);
        int        y       = 80;
        for (const Figure& row : at.rows) {
            EXPECT_TRUE(drawn(content, Glyphs(row.label, 16, y, 8, kAtlas, kRamp))) << row.label;
            const int valueX = 152 - static_cast<int>(row.value.size()) * 8;
            EXPECT_TRUE(drawn(content, Glyphs(row.value, valueX, y, 8, kAtlas, kRamp))) << row.label;
            const auto inked = [](std::string_view text) {
                return std::count_if(text.begin(), text.end(), [](char c) { return c != ' '; });
            };
            EXPECT_EQ(glyphsAt(content, y), inked(row.label) + inked(row.value))
                << "the row is its label and its value, a space drawing nothing: " << row.label;
            y += 12;
        }
    }
}

// Another player's profile is the same screen without `edit profile` and its cursor, the face of the role they
// take for an undrawn icon, and, while they hide their one-player figures, no Single Player page: All-Time has no
// left arrow, and a page state left on Single Player draws All-Time.
TEST(ProfileScreens, AnotherPlayersProfileIsTheSameScreenToView) {
    kirpich::LinkedProfile other{.name = nameOf("luigi")};
    other.figures.score = 1'234;
    const auto view = [&other](const ProfileScreenState& ui) {
        const auto layers = kirpich::render::ProfileScreen(
            ui, GameState::PROFILE, kirpich::render::subjectOf(other, kOwnIcon, kirpich::SerialRole::SLAVE), false,
            true, kAtlas, kRamp);
        const auto sprites = std::get<retropp::SpriteContent>(layers.at(1).content).sprites;
        return std::vector<retropp::Sprite>{sprites.begin(), sprites.end()};
    };

    const auto shown = view({});
    EXPECT_TRUE(drawn(shown, Glyphs("luigi", 112, 52, 8, kAtlas, kRamp)));
    EXPECT_TRUE(drawn(shown, Glyphs("1234", 120, 80, 8, kAtlas, kRamp)));
    EXPECT_TRUE(drawn(shown, kirpich::render::RoleFace("profile-face", kirpich::SerialRole::SLAVE, 72, 28, kAtlas,
                                                        kRamp)))
        << "the role they take";
    EXPECT_EQ(glyphsAt(shown, 128), 0) << "no edit profile and no cursor";
    EXPECT_TRUE(named(shown, "profile-page-left").has_value()) << "their Single Player page is there";

    other.singlePlayerShown = false;
    const auto hidden       = view({});
    EXPECT_FALSE(named(hidden, "profile-page-left").has_value());
    EXPECT_TRUE(named(hidden, "profile-page-right").has_value());
    const auto stale = view({.page = ProfilePage::SINGLE_PLAYER});
    EXPECT_TRUE(drawn(stale, Glyphs("all-time", 48, 68, 8, kAtlas, kRamp))) << "drawn as All-Time";
    EXPECT_FALSE(named(stale, "profile-page-left").has_value());
    EXPECT_TRUE(drawn(stale, Glyphs("1234", 120, 80, 8, kAtlas, kRamp)));
}

TEST(ProfileScreens, APageStepsOnlyWhereOneLies) {
    EXPECT_TRUE(kirpich::pageCanStep(ProfilePage::ALL_TIME, true, -1));
    EXPECT_FALSE(kirpich::pageCanStep(ProfilePage::ALL_TIME, false, -1)) << "no Single Player page to step to";
    EXPECT_TRUE(kirpich::pageCanStep(ProfilePage::ALL_TIME, false, +1));
    EXPECT_FALSE(kirpich::pageCanStep(ProfilePage::SINGLE_PLAYER, true, -1));
    EXPECT_FALSE(kirpich::pageCanStep(ProfilePage::MULTIPLAYER, true, +1));
    EXPECT_TRUE(kirpich::pageCanStep(ProfilePage::MULTIPLAYER, false, -1));
}

// ── Hide My 1P Stats ────────────────────────────────────────────────────────────────────────────

namespace {

// A player's settings, and every set of settings the wiring was asked to save.
struct PlayerSettings {
    kirpich::Settings              settings;
    std::vector<kirpich::Settings> saved;

    ProfileWiring wiring() {
        return {.settings = {.settings = &settings,
                             .save     = [this](const kirpich::Settings& s) { saved.push_back(s); }}};
    }
};

}  // namespace

// The setting's value stands on the line under its row: `off` with the arrow to its right, `on` with the arrow to
// its left.
TEST(ProfileScreens, TheEditMenuDrawsHideMyStats) {
    const auto off = contentOf({.editRow = EditProfileRow::HIDE_STATS}, GameState::EDIT_PROFILE, {}, {}, true, false);
    EXPECT_TRUE(drawn(off, Glyphs("hide my 1p stats", 24, 92, 8, kAtlas, kRamp)));
    EXPECT_TRUE(drawn(off, Glyphs("off", 80, 104, 8, kAtlas, kRamp)));
    const auto right = named(off, "profile-hide-stats-right");
    ASSERT_TRUE(right.has_value());
    EXPECT_EQ(right->x, 144);
    EXPECT_EQ(right->y, 104);
    EXPECT_FALSE(named(off, "profile-hide-stats-left").has_value());

    const auto on = contentOf({.editRow = EditProfileRow::HIDE_STATS}, GameState::EDIT_PROFILE, {}, {}, true, true);
    EXPECT_TRUE(drawn(on, Glyphs("on", 80, 104, 8, kAtlas, kRamp)));
    const auto left = named(on, "profile-hide-stats-left");
    ASSERT_TRUE(left.has_value());
    EXPECT_EQ(left->x, 72);
    EXPECT_EQ(left->y, 104);
    EXPECT_FALSE(named(on, "profile-hide-stats-right").has_value());
}

// A or Start gives the setting its other value, Right turns it on and Left off, each a change of the settings with
// TINK that is saved; a press that changes nothing says nothing and saves nothing.
TEST(ProfileScreens, HideMyStatsTakesThePad) {
    PlayerSettings      player;
    const ProfileWiring w    = player.wiring();
    GameContext         game = atEditProfile(EditProfileRow::HIDE_STATS);
    struct Step {
        Action      press;
        bool        hidden;
        SquareSfxId cue;
    };
    for (const Step& s : {Step{Action::Confirm, true, SquareSfxId::TINK}, Step{Action::Start, false, SquareSfxId::TINK},
                          Step{Action::MenuRight, true, SquareSfxId::TINK},
                          Step{Action::MenuRight, true, SquareSfxId::NONE},
                          Step{Action::MenuLeft, false, SquareSfxId::TINK},
                          Step{Action::MenuLeft, false, SquareSfxId::NONE}}) {
        frame(game, w, {s.press});
        EXPECT_EQ(player.settings.hideSinglePlayerStats, s.hidden);
        EXPECT_EQ(game.audioCues.square, s.cue);
        EXPECT_EQ(game.flow.gameState, GameState::EDIT_PROFILE);
        EXPECT_EQ(game.profileScreen.editRow, EditProfileRow::HIDE_STATS);
    }
    ASSERT_EQ(player.saved.size(), 4u) << "one save a change";
    EXPECT_TRUE(player.saved[0].hideSinglePlayerStats);
    EXPECT_FALSE(player.saved[3].hideSinglePlayerStats);

    // On any other row Left and Right do nothing.
    for (const EditProfileRow row : {EditProfileRow::USERNAME, EditProfileRow::RESET_ICON, EditProfileRow::EXIT}) {
        GameContext other = atEditProfile(row);
        frame(other, w, {Action::MenuRight});
        EXPECT_FALSE(player.settings.hideSinglePlayerStats) << static_cast<int>(row);
        EXPECT_EQ(other.audioCues.square, SquareSfxId::NONE);
    }

    // With no settings behind the wiring nothing changes.
    GameContext unwired = atEditProfile(EditProfileRow::HIDE_STATS);
    frame(unwired, {}, {Action::Confirm});
    EXPECT_EQ(unwired.flow.gameState, GameState::EDIT_PROFILE);
    EXPECT_EQ(unwired.audioCues.square, SquareSfxId::NONE);
}

// A click on the setting's row or on its value gives it its other value and puts the cursor there.
TEST(ProfileScreens, HideMyStatsTakesAClick) {
    PlayerSettings      player;
    const ProfileWiring w    = player.wiring();
    GameContext         game = atEditProfile(EditProfileRow::USERNAME);
    frame(game, w, {}, {}, {.cursor = {40, 94}, .onScreen = true, .clicked = true});
    EXPECT_TRUE(player.settings.hideSinglePlayerStats);
    EXPECT_EQ(game.profileScreen.editRow, EditProfileRow::HIDE_STATS);
    EXPECT_EQ(game.audioCues.square, SquareSfxId::TINK);
    frame(game, w, {}, {}, {.cursor = {84, 106}, .onScreen = true, .clicked = true});
    EXPECT_FALSE(player.settings.hideSinglePlayerStats) << "the value is its row's";
}

// The setting is the player's own: it changes what crosses to another player, never their own profile, which
// shows every page.
TEST(ProfileScreens, HidingMyStatsLeavesMyOwnProfileWhole) {
    const auto content = contentOf({}, GameState::PROFILE, {}, {}, true, true);
    EXPECT_TRUE(named(content, "profile-page-left").has_value());
    GameContext game = atProfile();
    frame(game, {}, {Action::MenuLeft});
    EXPECT_EQ(game.profileScreen.page, ProfilePage::SINGLE_PLAYER);
}

// ── Another player's profile, from the Room menu ────────────────────────────────────────────────

namespace {

// A room of three, this copy on the Room menu with its cursor on the second seat, which opens that player's
// profile. `singlePlayerShown` is whether that player shows their one-player figures.
GameContext viewingSecondSeat(bool singlePlayerShown = true) {
    GameContext game;
    game.room.inRoom = true;
    for (const std::string_view name : {"ann", "bob", "cid"}) {
        kirpich::LinkedProfile seat;
        seat.name              = nameOf(name);
        seat.singlePlayerShown = singlePlayerShown;
        game.room.roster.push_back(seat);
    }
    game.flow.gameState              = GameState::ROOM_MENU;
    game.roomScreen.menu.cursor      = 1;
    game.roomScreen.menu.view        = kirpich::RoomMenuView::CARD_MENU;
    game.roomScreen.menu.seats       = 3;
    sys::openProfileOf(game, 1);
    return game;
}

}  // namespace

// openProfileOf opens the Profile screen on All-Time for the seat it names, with the screen-change cue.
TEST(ProfileScreens, AnotherPlayersProfileOpensOnAllTime) {
    GameContext game = viewingSecondSeat();
    EXPECT_EQ(game.flow.gameState, GameState::PROFILE);
    EXPECT_EQ(game.profileScreen.viewingSeat, std::optional<std::uint8_t>{1});
    EXPECT_EQ(game.profileScreen.page, ProfilePage::ALL_TIME);
    EXPECT_EQ(game.audioCues.square, SquareSfxId::CHANGE_SCREEN);
    EXPECT_TRUE(game.screens.cursorVisible);
}

// Another player's profile is not this player's to edit: A, Start and a click on the edit row do nothing.
TEST(ProfileScreens, AnotherPlayersProfileCannotBeEdited) {
    Player player;
    for (const Action press : {Action::Confirm, Action::Start}) {
        GameContext game = viewingSecondSeat();
        frame(game, player.wiring(), {press});
        EXPECT_EQ(game.flow.gameState, GameState::PROFILE) << static_cast<int>(press);
        EXPECT_EQ(game.audioCues.square, SquareSfxId::NONE);
    }
    GameContext game = viewingSecondSeat();
    frame(game, player.wiring(), {}, {},
          sys::PointerState{.cursor = {60, kirpich::render::profile::kEditProfileRowY + 2},
                            .onScreen = true,
                            .clicked  = true});
    EXPECT_EQ(game.flow.gameState, GameState::PROFILE);
    EXPECT_TRUE(player.saved.empty());
}

// B, the back arrow and the right button return to the Room menu's cards, its cursor where it was.
TEST(ProfileScreens, AnotherPlayersProfileReturnsToTheRoomMenu) {
    const std::array<sys::PointerState, 3> ways{
        sys::PointerState{},
        sys::PointerState{.cursor = {6, 6}, .onScreen = true, .clicked = true},
        sys::PointerState{.cursor = {80, 80}, .onScreen = true, .rightClicked = true},
    };
    for (std::size_t way = 0; way < ways.size(); ++way) {
        GameContext game = viewingSecondSeat();
        if (way == 0) {
            frame(game, {}, {Action::Back});
        } else {
            frame(game, {}, {}, {}, ways[way]);
        }
        EXPECT_EQ(game.flow.gameState, GameState::ROOM_MENU) << way;
        EXPECT_EQ(game.roomScreen.menu.view, kirpich::RoomMenuView::CARDS) << way;
        EXPECT_EQ(game.roomScreen.menu.cursor, 1) << way;
        EXPECT_FALSE(game.profileScreen.viewingSeat.has_value()) << way;
        EXPECT_EQ(game.audioCues.square, SquareSfxId::CHANGE_SCREEN) << way;
    }
}

// Its pages are the ones that player shows: with their one-player figures hidden, All-Time is the first.
TEST(ProfileScreens, AnotherPlayersProfileStepsTheirPages) {
    GameContext hidden = viewingSecondSeat(false);
    frame(hidden, {}, {Action::MenuLeft});
    EXPECT_EQ(hidden.profileScreen.page, ProfilePage::ALL_TIME);
    EXPECT_EQ(hidden.audioCues.square, SquareSfxId::NONE);
    frame(hidden, {}, {}, {}, sys::PointerState{.cursor = {34, 70}, .onScreen = true, .clicked = true});
    EXPECT_EQ(hidden.profileScreen.page, ProfilePage::ALL_TIME) << "no arrow to click";

    GameContext shown = viewingSecondSeat(true);
    frame(shown, {}, {Action::MenuLeft});
    EXPECT_EQ(shown.profileScreen.page, ProfilePage::SINGLE_PLAYER);
    EXPECT_EQ(shown.audioCues.square, SquareSfxId::TINK);
}

// It gives way to the Room menu on the frame the room has something for the menu - a match starting, a match's end
// not yet shown, the room's end, a player leaving, whose seat moves the seats behind it - or that player's seat is no
// longer held.
TEST(ProfileScreens, AnotherPlayersProfileGivesWayToTheRoom) {
    for (int event = 0; event < 6; ++event) {
        GameContext game = viewingSecondSeat();
        switch (event) {
            case 0: game.room.matchStart = kirpich::RoomMatchStart{}; break;
            case 1: game.room.lastMatch = kirpich::MatchEnd{.winner = 0, .loser = 2}; break;
            case 2: game.room.phase = kirpich::RoomPhase::OVER; break;
            case 3: game.room.roster.resize(1); break;
            case 4:
                game.room.watching                     = true;
                game.room.watched.screen.roundOnScreen = true;
                break;
            case 5: game.room.roster.erase(game.room.roster.begin()); break;  // a seat ahead leaves
        }
        frame(game, {});
        EXPECT_EQ(game.flow.gameState, GameState::ROOM_MENU) << event;
    }

    // Opened from a menu over the watched match, the match going on is nothing new.
    GameContext watching                       = viewingSecondSeat();
    watching.roomScreen.menu.returnTo          = GameState::SPECTATING;
    watching.room.watching                     = true;
    watching.room.watched.screen.roundOnScreen = true;
    frame(watching, {});
    EXPECT_EQ(watching.flow.gameState, GameState::PROFILE);
}


// Another player's profile without its Single Player page: the selector counts two pages, so a click on the word
// cycles All-Time to Multiplayer and round to All-Time, never onto a page that is not shown.
TEST(ProfileScreens, AHiddenSinglePlayerPageIsNotInTheCycle) {
    GameContext game = viewingSecondSeat(/*singlePlayerShown=*/false);
    ASSERT_EQ(game.profileScreen.page, ProfilePage::ALL_TIME);
    const sys::PointerState onTheWord{.cursor = {80, 70}, .onScreen = true, .clicked = true};
    frame(game, {}, {}, {}, onTheWord);
    EXPECT_EQ(game.profileScreen.page, ProfilePage::MULTIPLAYER);
    frame(game, {}, {}, {}, onTheWord);
    EXPECT_EQ(game.profileScreen.page, ProfilePage::ALL_TIME) << "round past the hidden page";
    frame(game, {}, {Action::MenuLeft});
    EXPECT_EQ(game.profileScreen.page, ProfilePage::ALL_TIME) << "Left at the first shown page is its end stop";
}
