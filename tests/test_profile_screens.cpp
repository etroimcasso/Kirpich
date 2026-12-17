// The profile screens - behavioral tests over their logic (src/render/screens/profile/profile.h), their
// pictures (src/render/screens/profile/screen.h) and the connection menu's `user` group, which opens
// them (src/render/screens/connect/).
//
// Device-free. The logic reaches the player's profile only through its wiring, so every case drives the
// handlers with a profile of its own and a save that records what it was handed. The pictures are pure
// functions over the screens' state, so the atlas is a plain value with distinguishable handles. The
// screens are the port's own, so every asserted value comes from their stated behavior.

#include <gtest/gtest.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

#include <kirpich/action.h>
#include <kirpich/game_state.h>

#include "data/sfx.h"
#include "render/components/glyphs.h"
#include "render/components/question_mark.h"
#include "render/components/role_face.h"
#include "render/components/yes_no_question.h"
#include "render/glyph_extras.h"
#include "render/screens/connect/connect.h"
#include "render/screens/connect/menu_rows.h"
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

// One frame of whichever screen is up, with `as` newly pressed (and held) and `typed` typed.
void frame(GameContext& game, const ProfileWiring& w, std::initializer_list<Action> as = {},
           std::string_view typed = {}) {
    game.joypad.pressed = actionSet(as);
    game.joypad.held    = actionSet(as);
    game.joypad.typed   = {};
    for (const char c : typed) game.joypad.typed.push_back(c);
    game.audioCues = sys::AudioCues{};
    switch (game.flow.gameState) {
        case GameState::CONNECT_MENU: sys::connectMenu(game, {}); return;
        case GameState::PROFILE:      sys::profileScreen(game, w); return;
        case GameState::EDIT_PROFILE: sys::editProfile(game, w); return;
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

GameContext atNameScreen(const ProfileWiring& w) {
    GameContext game = atEditProfile();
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
                                       bool blinkOn = true) {
    const auto layers =
        kirpich::render::ProfileScreen(ui, state, player, figures, kOwnIcon, blinkOn, kAtlas, kRamp);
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
    for (const ConnectMenuRow row : {ConnectMenuRow::DIRECT, ConnectMenuRow::SEARCH,
                                     ConnectMenuRow::HOST_GAME, ConnectMenuRow::PROFILE}) {
        EXPECT_TRUE(sys::connectMenuRowSelectable(row)) << static_cast<int>(row);
    }
    for (const ConnectMenuRow row : {ConnectMenuRow::JOIN_TOURNAMENT, ConnectMenuRow::HOST_ROOM,
                                     ConnectMenuRow::HOST_TOURNAMENT, ConnectMenuRow::SETTINGS}) {
        EXPECT_FALSE(sys::connectMenuRowSelectable(row)) << static_cast<int>(row);
    }
}

// Between `game` and `profile` the cursor steps over `room` and `tournament` both ways, in one move and one
// cue.
TEST(ProfileScreens, TheMenuCursorStepsFromGameToProfile) {
    GameContext game = atMenu(ConnectMenuRow::HOST_GAME);
    frame(game, {}, {Action::MenuDown});
    EXPECT_EQ(game.connect.menuRow, ConnectMenuRow::PROFILE);
    EXPECT_EQ(game.audioCues.square, SquareSfxId::TINK);
    frame(game, {}, {Action::MenuUp});
    EXPECT_EQ(game.connect.menuRow, ConnectMenuRow::HOST_GAME);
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
    EXPECT_TRUE(drawn(rows, DimGlyphs("settings", 40, 130, 8, kAtlas, kRamp))) << "dimmed, as room is";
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
    for (const Action press : {Action::MenuUp, Action::MenuDown, Action::MenuLeft, Action::MenuRight,
                               Action::Select}) {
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
    for (const EditProfileRow row :
         {EditProfileRow::USER_ICON, EditProfileRow::EXIT, EditProfileRow::RESET_ICON}) {
        frame(game, {}, {Action::MenuDown});
        EXPECT_EQ(game.profileScreen.editRow, row);
        EXPECT_EQ(game.audioCues.square, SquareSfxId::TINK);
    }
    frame(game, {}, {Action::MenuDown});
    EXPECT_EQ(game.profileScreen.editRow, EditProfileRow::RESET_ICON);
    EXPECT_EQ(game.audioCues.square, SquareSfxId::NONE);
    frame(game, {}, {Action::MenuUp});
    EXPECT_EQ(game.profileScreen.editRow, EditProfileRow::EXIT);
}

TEST(ProfileScreens, ExitAndBackReturnToTheProfile) {
    GameContext exit = atEditProfile(EditProfileRow::EXIT);
    frame(exit, {}, {Action::Confirm});
    EXPECT_EQ(exit.flow.gameState, GameState::PROFILE);
    EXPECT_EQ(exit.audioCues.square, SquareSfxId::CHANGE_SCREEN);

    for (const EditProfileRow row :
         {EditProfileRow::USERNAME, EditProfileRow::USER_ICON, EditProfileRow::EXIT,
          EditProfileRow::RESET_ICON}) {
        GameContext back = atEditProfile(row);
        frame(back, {}, {Action::Back});
        EXPECT_EQ(back.flow.gameState, GameState::PROFILE) << static_cast<int>(row);
    }
}

// `user icon` hands the frame to whatever the host opens, and does nothing on a host that opens nothing.
TEST(ProfileScreens, UserIconOpensTheEditor) {
    for (const Action press : {Action::Confirm, Action::Start}) {
        Player        player;
        ProfileWiring w     = player.wiring();
        int           opens = 0;
        w.openIconEditor    = [&opens](GameContext& g) {
            ++opens;
            g.flow.gameState = GameState::ICON_EDITOR;
        };
        GameContext game = atEditProfile(EditProfileRow::USER_ICON);
        frame(game, w, {press});
        EXPECT_EQ(opens, 1);
        EXPECT_EQ(game.flow.gameState, GameState::ICON_EDITOR);
    }

    Player      player;
    GameContext game = atEditProfile(EditProfileRow::USER_ICON);
    frame(game, player.wiring(), {Action::Confirm});
    EXPECT_EQ(game.flow.gameState, GameState::EDIT_PROFILE);
    EXPECT_FALSE(game.profileScreen.naming);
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

// ── The name screen ─────────────────────────────────────────────────────────────────────────────

TEST(ProfileScreens, TheNameScreenOpensHoldingTheUsername) {
    Player player;
    player.profile.name = nameOf("mario");
    GameContext game    = atNameScreen(player.wiring());
    EXPECT_EQ(game.flow.gameState, GameState::EDIT_PROFILE) << "a mode of the menu's state";
    EXPECT_TRUE(game.profileScreen.naming);
    EXPECT_EQ(sys::textFieldValue(game.profileScreen.name), "mario");
    EXPECT_EQ(game.profileScreen.name.limit, 8u);
    EXPECT_EQ(game.profileScreen.name.place, 0u);
    EXPECT_EQ(game.profileScreen.name.entry, sys::TextFieldEntry::IN_ORDER);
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
    EXPECT_EQ(game.profileScreen.name.place, 7u);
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
        EXPECT_FALSE(game.profileScreen.naming);
        EXPECT_EQ(game.flow.gameState, GameState::EDIT_PROFILE);
        EXPECT_EQ(game.profileScreen.editRow, EditProfileRow::USERNAME);
        EXPECT_EQ(game.audioCues.square, SquareSfxId::CHANGE_SCREEN);
        EXPECT_EQ(player.profile.name, nameOf("mario"));
        EXPECT_TRUE(player.saved.empty());
    }
}

TEST(ProfileScreens, ANameOfSpacesLeavesNoUsernameSet) {
    Player player;
    player.profile.name = nameOf("mario");
    const auto  w       = player.wiring();
    GameContext game    = atNameScreen(w);
    sys::openTextField(game.profileScreen.name, 8, sys::kNameWheel, sys::TextFieldEntry::IN_ORDER);
    frame(game, w, {Action::Start});
    EXPECT_EQ(player.profile.name, std::nullopt);
    EXPECT_EQ(player.saved.size(), 1u);
}

TEST(ProfileScreens, WithNoProfileTheNameScreenChangesNothing) {
    GameContext game = atNameScreen({});
    EXPECT_EQ(sys::textFieldValue(game.profileScreen.name), "");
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
}

// ── The installer ───────────────────────────────────────────────────────────────────────────────

TEST(ProfileScreens, TheInstallerFillsBothSlots) {
    Player                   player;
    sys::GameStateDispatcher dispatcher;
    sys::installProfileScreens(dispatcher, player.wiring());

    GameContext game = atProfile();
    dispatcher.tick(game, actionSet({Action::Confirm}));
    EXPECT_EQ(game.flow.gameState, GameState::EDIT_PROFILE);
    dispatcher.tick(game, {});
    dispatcher.tick(game, actionSet({Action::Confirm}));
    EXPECT_TRUE(game.profileScreen.naming);
    dispatcher.tick(game, {}, "ab");
    dispatcher.tick(game, actionSet({Action::Start}));
    EXPECT_EQ(player.profile.name, nameOf("ab"));
    EXPECT_EQ(player.saved.size(), 1u);
}

// ── The pictures ────────────────────────────────────────────────────────────────────────────────

TEST(ProfileScreens, OnlyTheTwoStatesDrawThroughIt) {
    for (std::size_t i = 0; i < sys::kGameStateCount; ++i) {
        const auto state = static_cast<GameState>(i);
        EXPECT_EQ(kirpich::render::profileScreenShown(state),
                  state == GameState::PROFILE || state == GameState::EDIT_PROFILE)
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
    EXPECT_TRUE(drawn(content, Glyphs("edit profile", 24, 124, 8, kAtlas, kRamp)));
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
    const auto cursor = Glyphs("-", 8, 124, 8, kAtlas, kRamp);
    EXPECT_TRUE(drawn(contentOf({}, GameState::PROFILE, {}, {}, true), cursor));
    EXPECT_FALSE(drawn(contentOf({}, GameState::PROFILE, {}, {}, false), cursor));
}

TEST(ProfileScreens, TheEditMenuDrawsItsRowsAndCursor) {
    struct Row {
        EditProfileRow   row;
        std::string_view word;
        int              y;
    };
    for (const Row& at : {Row{EditProfileRow::USERNAME, "username", 32},
                          Row{EditProfileRow::USER_ICON, "user icon", 44},
                          Row{EditProfileRow::EXIT, "exit", 56}}) {
        const auto content = contentOf({.editRow = at.row}, GameState::EDIT_PROFILE);
        EXPECT_TRUE(drawn(content, Glyphs("edit profile", 32, 16, 8, kAtlas, kRamp)));
        EXPECT_TRUE(drawn(content, Glyphs(at.word, 24, at.y, 8, kAtlas, kRamp))) << at.word;
        EXPECT_TRUE(drawn(content, Glyphs("-", 8, at.y, 8, kAtlas, kRamp))) << at.word;
        EXPECT_FALSE(drawn(contentOf({.editRow = at.row}, GameState::EDIT_PROFILE, {}, {}, false),
                           Glyphs("-", 8, at.y, 8, kAtlas, kRamp)))
            << at.word;
    }
}

// `tools` stands under the three rows with `reset icon` indented beneath it, dimmed until there is an icon.
TEST(ProfileScreens, TheEditMenuDrawsItsTools) {
    const ProfileScreenState onReset{.editRow = EditProfileRow::RESET_ICON};
    auto                     content = contentOf(onReset, GameState::EDIT_PROFILE);
    EXPECT_TRUE(drawn(content, Glyphs("tools", 24, 76, 8, kAtlas, kRamp)));
    EXPECT_TRUE(drawn(content, DimGlyphs("reset icon", 40, 88, 8, kAtlas, kRamp)));
    EXPECT_TRUE(drawn(content, Glyphs("-", 24, 88, 8, kAtlas, kRamp))) << "the cursor, indented with the row";
    content = contentOf(onReset, GameState::EDIT_PROFILE, {.iconEdited = true});
    EXPECT_TRUE(drawn(content, Glyphs("reset icon", 40, 88, 8, kAtlas, kRamp)));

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
    sys::openTextField(ui.name, 8, sys::kNameWheel, sys::TextFieldEntry::IN_ORDER);
    sys::typeIntoTextField(ui.name, "abc");
    const auto content = contentOf(ui, GameState::EDIT_PROFILE);

    EXPECT_TRUE(drawn(content, Glyphs("username", 48, 16, 8, kAtlas, kRamp))) << "the title";
    EXPECT_TRUE(drawn(content, SelectedGlyphs("abc", 48, 64, 8, kAtlas, kRamp)));
    EXPECT_TRUE(drawn(content, SelectedGlyphs("_____", 72, 64, 8, kAtlas, kRamp)));
    EXPECT_EQ(glyphsAt(content, 64), 8) << "all eight places show";
    const auto up = named(content, "profile-field-username-up");
    ASSERT_TRUE(up.has_value());
    EXPECT_EQ(up->x, 72) << "over the fourth place";
    EXPECT_EQ(up->y, 56);
    EXPECT_TRUE(named(content, "profile-field-username-down").has_value());
    EXPECT_FALSE(drawn(content, Glyphs("exit", 24, 56, 8, kAtlas, kRamp))) << "the menu is gone";
}
