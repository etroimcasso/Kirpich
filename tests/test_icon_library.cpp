// The icon library - behavioral tests over its logic (src/render/screens/icon_library/icon_library.h), its
// layout (layout.h beside it) and its picture (screen.h beside it).
//
// Device-free. The logic reaches the player's profile and the icons it offers only through its wiring, so
// every case drives the handler with a profile and a library of its own, and a save that records what it was
// handed. The picture is a pure function over the screen's state, so the atlas and the icons' sheets are
// plain values with distinguishable handles.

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
#include "render/components/selection_corners.h"
#include "render/components/yes_no_question.h"
#include "render/icon_library.h"
#include "render/screens/icon_library/icon_library.h"
#include "render/screens/icon_library/layout.h"
#include "render/screens/icon_library/screen.h"
#include "render/tile_atlas.h"
#include "retropp/input.h"
#include "state/player_profile.h"
#include "systems/game_context.h"
#include "systems/game_state_dispatcher.h"
#include "systems/settings_screen.h"  // kScreenBlinkFrames

namespace {

namespace sys    = kirpich::systems;
namespace layout = kirpich::render::icon_library;
using kirpich::Action;
using kirpich::EditProfileRow;
using kirpich::GameState;
using kirpich::IconLibraryState;
using kirpich::PlayerProfile;
using kirpich::ProfileIcon;
using kirpich::SquareSfxId;
using kirpich::render::Glyphs;
using sys::GameContext;
using sys::IconLibraryWiring;

// An icon told from every other by its first pixels: `n` written across them in two bits each.
ProfileIcon iconNumbered(std::size_t n) {
    ProfileIcon icon = kirpich::blankProfileIcon();
    for (std::size_t i = 0; i < 3; ++i) icon[i] = static_cast<std::uint8_t>(n >> (2 * i) & 3);
    return icon;
}

// What a player draws: in no library these tests make.
const ProfileIcon kDrawn = iconNumbered(40);

// A player's profile, a library of `count` icons, and every profile the wiring was asked to save.
struct Player {
    explicit Player(std::size_t count = 2) {
        for (std::size_t i = 0; i < count; ++i) icons.push_back(iconNumbered(i));
    }

    PlayerProfile              profile;
    std::vector<ProfileIcon>   icons;
    std::vector<PlayerProfile> saved;

    void has(const ProfileIcon& icon) {
        profile.icon       = icon;
        profile.iconEdited = true;
    }

    IconLibraryWiring wiring() {
        return {.profile = &profile,
                .save    = [this](const PlayerProfile& p) { saved.push_back(p); },
                .icons   = icons};
    }
};

// One frame with `as` newly pressed and the mouse as given, which is off the picture unless it is.
void frame(GameContext& game, const IconLibraryWiring& w, std::initializer_list<Action> as = {},
           sys::PointerState mouse = {}) {
    retropp::ActionSet set;
    for (const Action a : as) set.set(retropp::actionId(a), true);
    game.joypad.pressed = set;
    game.joypad.held    = set;
    game.joypad.pointer = mouse;
    game.audioCues      = sys::AudioCues{};
    sys::iconLibrary(game, w);
}

GameContext opened(const IconLibraryWiring& w) {
    GameContext game;
    sys::openIconLibrary(game, w);
    return game;
}

// The mouse over the middle of `slot`, moved there this tick.
sys::PointerState over(std::size_t slot) {
    return {.cursor   = {layout::slotX(slot) + 8, layout::slotY(slot) + 8},
            .onScreen = true,
            .moved    = true};
}

void expectBackAtTheMenu(const GameContext& game) {
    EXPECT_EQ(game.flow.gameState, GameState::EDIT_PROFILE);
    EXPECT_EQ(game.profileScreen.editRow, EditProfileRow::ICON_LIBRARY);
    EXPECT_TRUE(game.screens.cursorVisible);
    EXPECT_EQ(game.flow.timer1, sys::kScreenBlinkFrames);
}

// ── The picture's atlas ─────────────────────────────────────────────────────────────────────────

constexpr std::uint8_t kRamp = 3;

kirpich::render::TileAtlas makeAtlas() {
    kirpich::render::TileAtlas atlas{.font = static_cast<retropp::AtlasId>(11)};
    auto&                      set = atlas.palettes[kRamp];
    set.font                       = static_cast<retropp::PaletteId>(101);
    set.content                    = static_cast<retropp::PaletteId>(102);
    set.fontSprite                 = static_cast<retropp::PaletteId>(104);
    return atlas;
}

const kirpich::render::TileAtlas kAtlas = makeAtlas();

// `count` icons on sheets numbered from 70.
kirpich::render::IconLibrary libraryOf(std::size_t count) {
    kirpich::render::IconLibrary library;
    for (std::size_t i = 0; i < count; ++i) {
        library.icons.push_back(iconNumbered(i));
        library.sheets.push_back({.id = static_cast<retropp::AtlasId>(70 + i), .uploaded = true});
    }
    return library;
}

std::span<const retropp::Sprite> spritesOf(const retropp::DrawLayer& layer) {
    return std::get<retropp::SpriteContent>(layer.content).sprites;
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
               return got && got->tile == want.tile && got->x == want.x && got->y == want.y &&
                      got->palette == want.palette;
           });
}

}  // namespace

// ── Opening ─────────────────────────────────────────────────────────────────────────────────────

TEST(IconLibrary, OpensOnTheProfilesIcon) {
    Player player{3};
    player.has(player.icons[2]);
    GameContext game;
    game.iconLibrary   = {.cursor = 1, .asking = true, .answerYes = true};
    const auto wiring  = player.wiring();
    sys::openIconLibrary(game, wiring);
    EXPECT_EQ(game.flow.gameState, GameState::ICON_LIBRARY);
    EXPECT_EQ(game.iconLibrary, (IconLibraryState{.cursor = 2}));
    EXPECT_EQ(game.audioCues.square, SquareSfxId::CHANGE_SCREEN);
    EXPECT_TRUE(game.screens.cursorVisible);
    EXPECT_EQ(game.flow.timer1, sys::kScreenBlinkFrames);
}

TEST(IconLibrary, OpensOnTheFirstIconWhenTheProfileHasNoneOfThem) {
    Player player{3};
    player.has(kDrawn);
    EXPECT_EQ(opened(player.wiring()).iconLibrary.cursor, 0u) << "an icon the player drew";

    player.has(player.icons[2]);
    player.profile.iconEdited = false;
    EXPECT_EQ(opened(player.wiring()).iconLibrary.cursor, 0u) << "an icon nothing shows";
    EXPECT_EQ(opened({.icons = player.icons}).iconLibrary.cursor, 0u) << "no profile";
}

// ── The cursor ──────────────────────────────────────────────────────────────────────────────────

TEST(IconLibrary, LeftAndRightStopAtTheRowsEndsAndTheLastIcon) {
    Player      player{8};
    const auto  w    = player.wiring();
    GameContext game = opened(w);
    frame(game, w, {Action::MenuLeft});
    EXPECT_EQ(game.iconLibrary.cursor, 0u);
    EXPECT_EQ(game.audioCues.square, SquareSfxId::NONE) << "an end stop says nothing";
    for (std::size_t slot = 1; slot < 6; ++slot) {
        frame(game, w, {Action::MenuRight});
        EXPECT_EQ(game.iconLibrary.cursor, slot);
        EXPECT_EQ(game.audioCues.square, SquareSfxId::TINK);
    }
    frame(game, w, {Action::MenuRight});
    EXPECT_EQ(game.iconLibrary.cursor, 5u) << "the row's end, with another row under it";
    EXPECT_EQ(game.audioCues.square, SquareSfxId::NONE);
    frame(game, w, {Action::MenuLeft});
    EXPECT_EQ(game.iconLibrary.cursor, 4u);

    game.iconLibrary.cursor = 6;
    frame(game, w, {Action::MenuLeft});
    EXPECT_EQ(game.iconLibrary.cursor, 6u) << "the second row's start does not lead to the first's end";
    frame(game, w, {Action::MenuRight});
    frame(game, w, {Action::MenuRight});
    EXPECT_EQ(game.iconLibrary.cursor, 7u) << "the last icon, with room after it";
}

TEST(IconLibrary, UpAndDownChangeRowsOnlyOntoAnIcon) {
    Player      player{7};
    const auto  w    = player.wiring();
    GameContext game = opened(w);
    frame(game, w, {Action::MenuUp});
    EXPECT_EQ(game.iconLibrary.cursor, 0u);
    frame(game, w, {Action::MenuDown});
    EXPECT_EQ(game.iconLibrary.cursor, 6u);
    EXPECT_EQ(game.audioCues.square, SquareSfxId::TINK);
    frame(game, w, {Action::MenuDown});
    EXPECT_EQ(game.iconLibrary.cursor, 6u);
    frame(game, w, {Action::MenuUp});
    EXPECT_EQ(game.iconLibrary.cursor, 0u);

    frame(game, w, {Action::MenuRight});
    frame(game, w, {Action::MenuDown});
    EXPECT_EQ(game.iconLibrary.cursor, 1u) << "nothing stands under the second icon";
    EXPECT_EQ(game.audioCues.square, SquareSfxId::NONE);

    Player      full{layout::kLibraryCapacity};
    const auto  all   = full.wiring();
    GameContext whole = opened(all);
    frame(whole, all, {Action::MenuRight});
    for (const std::size_t slot : {7u, 13u, 19u, 19u}) {
        frame(whole, all, {Action::MenuDown});
        EXPECT_EQ(whole.iconLibrary.cursor, slot) << "a row at a time, to the last";
    }
}

// ── The pick ────────────────────────────────────────────────────────────────────────────────────

TEST(IconLibrary, TakesTheIconUnderTheCursor) {
    for (const Action press : {Action::Confirm, Action::Start}) {
        Player      player;
        const auto  w    = player.wiring();
        GameContext game = opened(w);
        frame(game, w, {Action::MenuRight});
        frame(game, w, {press});
        EXPECT_EQ(player.profile, (PlayerProfile{.iconEdited = true, .icon = player.icons[1]}));
        ASSERT_EQ(player.saved.size(), 1u);
        EXPECT_EQ(player.saved[0], player.profile);
        EXPECT_EQ(game.audioCues.square, SquareSfxId::TINK);
        expectBackAtTheMenu(game);
    }
}

TEST(IconLibrary, ReplacesOneOfItsOwnWithoutAsking) {
    Player player;
    player.has(player.icons[1]);
    const auto  w    = player.wiring();
    GameContext game = opened(w);
    frame(game, w, {Action::MenuLeft});
    frame(game, w, {Action::Confirm});
    EXPECT_FALSE(game.iconLibrary.asking);
    EXPECT_EQ(player.profile.icon, player.icons[0]);
    EXPECT_EQ(player.saved.size(), 1u);
    expectBackAtTheMenu(game);
}

TEST(IconLibrary, AsksBeforeReplacingADrawnIcon) {
    Player player;
    player.has(kDrawn);
    const PlayerProfile before = player.profile;
    const auto          w      = player.wiring();
    GameContext         game   = opened(w);
    frame(game, w, {Action::MenuRight});

    for (const Action no : {Action::Confirm, Action::Back}) {
        frame(game, w, {Action::Confirm});
        EXPECT_TRUE(game.iconLibrary.asking);
        EXPECT_FALSE(game.iconLibrary.answerYes) << "it opens on no";
        frame(game, w, {no});
        EXPECT_EQ(game.iconLibrary, (IconLibraryState{.cursor = 1})) << "the grid, its cursor where it was";
        EXPECT_EQ(game.flow.gameState, GameState::ICON_LIBRARY);
        EXPECT_EQ(player.profile, before);
        EXPECT_TRUE(player.saved.empty());
    }

    frame(game, w, {Action::Confirm});
    frame(game, w, {Action::MenuRight});
    frame(game, w, {Action::Confirm});
    EXPECT_EQ(player.profile.icon, player.icons[1]);
    EXPECT_EQ(player.saved.size(), 1u);
    EXPECT_FALSE(game.iconLibrary.asking);
    EXPECT_EQ(game.audioCues.square, SquareSfxId::CHANGE_SCREEN) << "the question's closing cue";
    expectBackAtTheMenu(game);
}

TEST(IconLibrary, BackLeavesTheProfileAlone) {
    Player      player;
    const auto  w    = player.wiring();
    GameContext game = opened(w);
    frame(game, w, {Action::MenuRight});
    frame(game, w, {Action::Back});
    EXPECT_EQ(player.profile, PlayerProfile{});
    EXPECT_TRUE(player.saved.empty());
    EXPECT_EQ(game.audioCues.square, SquareSfxId::CHANGE_SCREEN);
    expectBackAtTheMenu(game);
}

// With no icons, or no profile to write one to, a pick does nothing and B still leaves.
TEST(IconLibrary, WithNothingToTakeOrWriteAPickDoesNothing) {
    Player       empty{0};
    Player       player;
    const auto   none      = empty.wiring();
    const auto   noProfile = IconLibraryWiring{.icons = player.icons};
    for (const IconLibraryWiring* w : {&none, &noProfile}) {
        GameContext game = opened(*w);
        for (const Action press : {Action::MenuUp, Action::MenuDown, Action::Confirm, Action::Start}) {
            frame(game, *w, {press});
            EXPECT_EQ(game.flow.gameState, GameState::ICON_LIBRARY);
            EXPECT_EQ(game.iconLibrary, IconLibraryState{});
        }
        frame(game, *w, {Action::Back});
        expectBackAtTheMenu(game);
    }
    EXPECT_EQ(empty.profile, PlayerProfile{});
    EXPECT_TRUE(empty.saved.empty());
}

TEST(IconLibrary, HoldsAnIconPixelForPixel) {
    const Player player{3};
    EXPECT_TRUE(sys::libraryHolds(player.icons, player.icons[2]));
    ProfileIcon touched = player.icons[2];
    touched.back()      = 0;
    EXPECT_FALSE(sys::libraryHolds(player.icons, touched));
    EXPECT_FALSE(sys::libraryHolds({}, player.icons[0]));
}

// ── The mouse ───────────────────────────────────────────────────────────────────────────────────

TEST(IconLibrary, TheCursorFollowsTheMouseOntoAnIcon) {
    Player      player;
    const auto  w    = player.wiring();
    GameContext game = opened(w);
    game.screens.cursorVisible = false;
    frame(game, w, {}, over(1));
    EXPECT_EQ(game.iconLibrary.cursor, 1u);
    EXPECT_TRUE(game.screens.cursorVisible) << "shown where it has gone";
    EXPECT_EQ(game.audioCues.square, SquareSfxId::NONE) << "the mouse cues nothing";

    frame(game, w, {}, over(4));
    EXPECT_EQ(game.iconLibrary.cursor, 1u) << "a slot with no icon in it";
    frame(game, w, {}, {.cursor = {80, 136}, .onScreen = true, .moved = true});
    EXPECT_EQ(game.iconLibrary.cursor, 1u) << "off the grid";

    sys::PointerState still = over(0);
    still.moved             = false;
    frame(game, w, {}, still);
    EXPECT_EQ(game.iconLibrary.cursor, 1u) << "a mouse lying still leaves the cursor to the pad";
    frame(game, w, {Action::MenuLeft}, still);
    EXPECT_EQ(game.iconLibrary.cursor, 0u);
}

TEST(IconLibrary, TheMousesButtonsTakeAndLeave) {
    Player            player;
    const auto        w     = player.wiring();
    GameContext       game  = opened(w);
    sys::PointerState click = over(1);
    click.moved             = false;
    click.clicked           = true;
    frame(game, w, {}, click);
    EXPECT_EQ(player.profile.icon, player.icons[1]);
    EXPECT_EQ(player.saved.size(), 1u);
    expectBackAtTheMenu(game);

    game          = opened(w);
    click.cursor  = {80, 136};
    frame(game, w, {}, click);
    EXPECT_EQ(game.flow.gameState, GameState::ICON_LIBRARY) << "a click off the grid takes nothing";
    frame(game, w, {}, {.cursor = {80, 136}, .onScreen = true, .rightClicked = true});
    EXPECT_EQ(player.saved.size(), 1u);
    expectBackAtTheMenu(game);
}

TEST(IconLibrary, TheBackArrowReturnsToTheMenu) {
    Player      player;
    const auto  w    = player.wiring();
    GameContext game = opened(w);
    EXPECT_FALSE(game.iconLibrary.mouseHere);
    frame(game, w, {}, over(1));
    EXPECT_TRUE(game.iconLibrary.mouseHere);
    frame(game, w);
    EXPECT_FALSE(game.iconLibrary.mouseHere) << "gone from the window";
    frame(game, w, {}, {.cursor = {8, 8}, .onScreen = true, .clicked = true});
    EXPECT_EQ(game.audioCues.square, SquareSfxId::CHANGE_SCREEN);
    EXPECT_TRUE(player.saved.empty());
    expectBackAtTheMenu(game);

    game.joypad.pointer = over(0);
    sys::openIconLibrary(game, w);
    EXPECT_TRUE(game.iconLibrary.mouseHere) << "already in the window";
}

// The slots share the space between them, half the gap each, and the grid ends half a gap past its own edge.
TEST(IconLibrary, EveryPixelOfTheGridIsASlots) {
    EXPECT_EQ(layout::slotX(0), 12);
    EXPECT_EQ(layout::slotY(0), 40);
    EXPECT_EQ(layout::slotX(5) + 16, 148) << "the same margin at both ends";
    EXPECT_EQ(layout::slotX(6), 12);
    EXPECT_EQ(layout::slotY(6), 64);
    EXPECT_EQ(layout::kLibraryCapacity, 24u);
    EXPECT_EQ(layout::slotY(23) + 16, 128) << "a margin under the last row";

    EXPECT_EQ(layout::slotAt(8, 36), std::size_t{0});
    EXPECT_EQ(layout::slotAt(31, 59), std::size_t{0});
    EXPECT_EQ(layout::slotAt(32, 59), std::size_t{1});
    EXPECT_EQ(layout::slotAt(31, 60), std::size_t{6});
    EXPECT_EQ(layout::slotAt(151, 131), std::size_t{23});
    for (const auto& [x, y] : {std::pair{7, 40}, std::pair{12, 35}, std::pair{152, 40}, std::pair{12, 132}}) {
        EXPECT_FALSE(layout::slotAt(x, y).has_value()) << x << "," << y;
    }
}

// ── The picture ─────────────────────────────────────────────────────────────────────────────────

TEST(IconLibrary, DrawsEachIconInItsSlot) {
    const auto library = libraryOf(7);
    const auto layers  = kirpich::render::IconLibraryScreen({}, library, true, kAtlas, kRamp);
    ASSERT_EQ(layers.size(), 2u);
    const auto content = spritesOf(layers[1]);
    const auto heading = Glyphs("icon library", 32, 16, 8, kAtlas, kRamp);
    EXPECT_TRUE(drawn(content, heading));
    EXPECT_EQ(content.size(), heading.size() + 7);
    for (std::size_t slot = 0; slot < 7; ++slot) {
        const auto icon = named(content, "library-icon-" + std::to_string(slot));
        ASSERT_TRUE(icon.has_value()) << slot;
        EXPECT_EQ(icon->x, slot == 6 ? 12 : 12 + static_cast<int>(slot) * 24) << slot;
        EXPECT_EQ(icon->y, slot == 6 ? 64 : 40) << slot;
        EXPECT_EQ(icon->atlas, library.sheets[slot].id) << slot;
        EXPECT_EQ(icon->palette, kAtlas.palettes[kRamp].content) << slot;
    }
}

TEST(IconLibrary, BracketsTheCursorsIconWhileItBlinksOn) {
    const auto library = libraryOf(2);
    const auto on      = kirpich::render::IconLibraryScreen({.cursor = 1}, library, true, kAtlas, kRamp);
    const auto want    = kirpich::render::SelectionCorners("library-cursor", 34, 38, 20, 20,
                                                        kirpich::render::shadesOf(kAtlas, kRamp)[0]);
    ASSERT_EQ(on[1].regions.size(), want.size());
    for (std::size_t i = 0; i < want.size(); ++i) {
        const retropp::Region& got = on[1].regions[i];
        EXPECT_EQ(got.key.value, want[i].key.value);
        EXPECT_EQ(got.effects[0].fill, want[i].effects[0].fill);
        ASSERT_EQ(got.shape.points.size(), want[i].shape.points.size());
        for (std::size_t p = 0; p < want[i].shape.points.size(); ++p) {
            EXPECT_EQ(got.shape.points[p].x, want[i].shape.points[p].x) << got.key.value;
            EXPECT_EQ(got.shape.points[p].y, want[i].shape.points[p].y) << got.key.value;
        }
    }
    const auto off = kirpich::render::IconLibraryScreen({.cursor = 1}, library, false, kAtlas, kRamp);
    EXPECT_TRUE(off[1].regions.empty());
    const auto empty = kirpich::render::IconLibraryScreen({}, {}, true, kAtlas, kRamp);
    EXPECT_TRUE(empty[1].regions.empty()) << "an empty library has nothing to bracket";
}

// The shared arrow, while the mouse is here and the grid is up.
TEST(IconLibrary, DrawsTheBackArrowForTheMouse) {
    const auto library = libraryOf(2);
    const auto arrow   = [&](const IconLibraryState& ui) {
        const auto layers = kirpich::render::IconLibraryScreen(ui, library, true, kAtlas, kRamp);
        return named(spritesOf(layers[1]), "back-button").has_value();
    };
    EXPECT_TRUE(arrow({.mouseHere = true}));
    EXPECT_FALSE(arrow({}));
    EXPECT_FALSE(arrow({.mouseHere = true, .asking = true})) << "the question has answers of its own";
}

TEST(IconLibrary, TheQuestionTakesTheGridsPlace) {
    const auto layers = kirpich::render::IconLibraryScreen({.asking = true, .answerYes = true}, libraryOf(2),
                                                           true, kAtlas, kRamp);
    const auto want   = kirpich::render::YesNoQuestion("expected", "icon library", "replace", "your icon",
                                                       true, true, kAtlas, kRamp);
    ASSERT_EQ(layers.size(), 2u);
    const auto question = spritesOf(want);
    EXPECT_TRUE(drawn(spritesOf(layers[1]), {question.begin(), question.end()}));
    EXPECT_EQ(spritesOf(layers[1]).size(), question.size());
    EXPECT_TRUE(layers[1].regions.empty());
}

TEST(IconLibrary, OnlyItsStateDrawsThroughIt) {
    for (std::size_t i = 0; i < sys::kGameStateCount; ++i) {
        const auto state = static_cast<GameState>(i);
        EXPECT_EQ(kirpich::render::iconLibraryShown(state), state == GameState::ICON_LIBRARY) << i;
    }
}

TEST(IconLibrary, TheInstallerFillsItsSlot) {
    Player                   player;
    sys::GameStateDispatcher dispatcher;
    sys::installIconLibrary(dispatcher, player.wiring());
    GameContext game = opened(player.wiring());
    retropp::ActionSet confirm;
    confirm.set(retropp::actionId(Action::Confirm), true);
    dispatcher.tick(game, confirm);
    EXPECT_EQ(player.saved.size(), 1u);
    EXPECT_EQ(game.flow.gameState, GameState::EDIT_PROFILE);
}
