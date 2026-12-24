// The icon library - behavioral tests over its logic (src/render/screens/icon_library/icon_library.h), its
// layout (layout.h beside it) and its picture (screen.h beside it).
//
// Device-free. The logic reaches the player's profile and the two libraries it offers only through its wiring, so
// every case drives the handler with a profile, a built-in library and kept icons of its own, and saves that record
// what they were handed. The picture is a pure function over the screen's state, so the atlas and the icons' sheets
// are plain values with distinguishable handles.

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
#include "render/components/selector.h"
#include "render/components/yes_no_question.h"
#include "render/icon_library.h"
#include "render/screens/icon_library/icon_library.h"
#include "render/screens/icon_library/layout.h"
#include "render/screens/icon_library/screen.h"
#include "render/tile_atlas.h"
#include "retropp/input.h"
#include "state/custom_icons.h"
#include "state/player_profile.h"
#include "systems/game_context.h"
#include "systems/game_state_dispatcher.h"
#include "systems/settings_screen.h"  // kScreenBlinkFrames

namespace {

namespace sys    = kirpich::systems;
namespace layout = kirpich::render::icon_library;
using kirpich::Action;
using kirpich::CustomIcons;
using kirpich::EditProfileRow;
using kirpich::GameState;
using kirpich::IconLibraryChoice;
using kirpich::IconLibraryQuestion;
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

// A player's profile, a built-in library of `count` icons, `kept` icons of their own numbered from 20, and every
// profile and every set of kept icons the wiring was asked to save.
struct Player {
    explicit Player(std::size_t count = 2, std::size_t keptCount = 0) {
        for (std::size_t i = 0; i < count; ++i) icons.push_back(iconNumbered(i));
        for (std::size_t i = 0; i < keptCount; ++i) kept.icons.push_back(iconNumbered(20 + i));
    }

    PlayerProfile              profile;
    std::vector<ProfileIcon>   icons;
    CustomIcons                kept;
    std::vector<PlayerProfile> saved;
    std::vector<CustomIcons>   keptSaved;

    void has(const ProfileIcon& icon) {
        profile.icon       = icon;
        profile.iconEdited = true;
    }

    IconLibraryWiring wiring() {
        return {.profile         = &profile,
                .save            = [this](const PlayerProfile& p) { saved.push_back(p); },
                .builtIn         = icons,
                .custom          = &kept,
                .saveCustomIcons = [this](const CustomIcons& c) { keptSaved.push_back(c); }};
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

// Each region of `got` is the one of `want` at its place: the same key, fill and points.
void expectRegions(const std::vector<retropp::Region>& got, const kirpich::render::Regions& want) {
    ASSERT_EQ(got.size(), want.size());
    for (std::size_t i = 0; i < want.size(); ++i) {
        EXPECT_EQ(got[i].key.value, want[i].key.value);
        EXPECT_EQ(got[i].effects[0].fill, want[i].effects[0].fill);
        ASSERT_EQ(got[i].shape.points.size(), want[i].shape.points.size());
        for (std::size_t p = 0; p < want[i].shape.points.size(); ++p) {
            EXPECT_EQ(got[i].shape.points[p].x, want[i].shape.points[p].x) << got[i].key.value;
            EXPECT_EQ(got[i].shape.points[p].y, want[i].shape.points[p].y) << got[i].key.value;
        }
    }
}

// `count` kept icons' sheets, numbered from 90.
std::vector<kirpich::render::IconSheet> keptSheets(std::size_t count) {
    std::vector<kirpich::render::IconSheet> sheets;
    for (std::size_t i = 0; i < count; ++i) {
        sheets.push_back({.id = static_cast<retropp::AtlasId>(90 + i), .uploaded = true});
    }
    return sheets;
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
    game.iconLibrary   = {.library = IconLibraryChoice::CUSTOM, .onSelector = true, .cursor = 1,
                          .question = IconLibraryQuestion::REPLACE, .answerYes = true};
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
    EXPECT_EQ(opened({.builtIn = player.icons}).iconLibrary.cursor, 0u) << "no profile";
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
    game.iconLibrary.cursor = 6;
    frame(game, w, {Action::MenuDown});
    EXPECT_EQ(game.iconLibrary.cursor, 6u) << "the last row";
    EXPECT_EQ(game.audioCues.square, SquareSfxId::NONE);
    frame(game, w, {Action::MenuUp});
    EXPECT_EQ(game.iconLibrary.cursor, 0u);
    EXPECT_FALSE(game.iconLibrary.onSelector);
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
    EXPECT_EQ(game.iconLibrary.question, IconLibraryQuestion::NONE);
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
        EXPECT_EQ(game.iconLibrary.question, IconLibraryQuestion::REPLACE);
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
    EXPECT_EQ(game.iconLibrary.question, IconLibraryQuestion::NONE);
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

// With no icons, or no profile to write one to, nothing is taken and B still leaves.
TEST(IconLibrary, WithNothingToTakeOrWriteAPickDoesNothing) {
    Player       empty{0};
    Player       player;
    const auto   none      = empty.wiring();
    const auto   noProfile = IconLibraryWiring{.builtIn = player.icons};
    for (const IconLibraryWiring* w : {&none, &noProfile}) {
        GameContext game = opened(*w);
        for (const Action press : {Action::MenuDown, Action::Confirm, Action::Start, Action::Confirm}) {
            frame(game, *w, {press});
            EXPECT_EQ(game.flow.gameState, GameState::ICON_LIBRARY);
            EXPECT_EQ(game.iconLibrary.question, IconLibraryQuestion::NONE);
        }
        frame(game, *w, {Action::Back});
        expectBackAtTheMenu(game);
    }
    EXPECT_EQ(empty.profile, PlayerProfile{});
    EXPECT_TRUE(empty.saved.empty());
}

TEST(IconLibrary, HoldsAnIconPixelForPixel) {
    const Player player{3, 2};
    EXPECT_TRUE(sys::libraryHolds(player.icons, nullptr, player.icons[2]));
    EXPECT_TRUE(sys::libraryHolds(player.icons, &player.kept, player.kept.icons[1])) << "a kept icon";
    EXPECT_TRUE(sys::libraryHolds({}, &player.kept, player.kept.icons[0]));
    ProfileIcon touched = player.icons[2];
    touched.back()      = 0;
    EXPECT_FALSE(sys::libraryHolds(player.icons, &player.kept, touched));
    EXPECT_FALSE(sys::libraryHolds({}, nullptr, player.icons[0]));
    EXPECT_FALSE(sys::libraryHolds(player.icons, nullptr, player.kept.icons[0])) << "no custom library";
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
    EXPECT_EQ(layout::slotY(0), 44);
    EXPECT_EQ(layout::slotX(5) + 16, 148) << "the same margin at both ends";
    EXPECT_EQ(layout::slotX(6), 12);
    EXPECT_EQ(layout::slotY(6), 68);
    EXPECT_EQ(layout::kLibraryCapacity, 24u);
    EXPECT_EQ(layout::slotY(23) + 16, 132) << "a margin under the last row";

    EXPECT_EQ(layout::slotAt(8, 40), std::size_t{0});
    EXPECT_EQ(layout::slotAt(31, 63), std::size_t{0});
    EXPECT_EQ(layout::slotAt(32, 63), std::size_t{1});
    EXPECT_EQ(layout::slotAt(31, 64), std::size_t{6});
    EXPECT_EQ(layout::slotAt(151, 135), std::size_t{23});
    for (const auto& [x, y] : {std::pair{7, 44}, std::pair{12, 39}, std::pair{152, 44}, std::pair{12, 136}}) {
        EXPECT_FALSE(layout::slotAt(x, y).has_value()) << x << "," << y;
    }
}

// ── The picture ─────────────────────────────────────────────────────────────────────────────────

TEST(IconLibrary, DrawsEachIconInItsSlot) {
    const auto library = libraryOf(7);
    const auto layers  = kirpich::render::IconLibraryScreen({}, library, {}, true, kAtlas, kRamp);
    ASSERT_EQ(layers.size(), 2u);
    const auto content  = spritesOf(layers[1]);
    const auto heading  = Glyphs("icon library", 32, 16, 8, kAtlas, kRamp);
    const auto selector = kirpich::render::Selector(layout::selectorLayout(IconLibraryChoice::BUILT_IN), "",
                                                    "built-in", 0, 2, false, kAtlas, kRamp);
    EXPECT_TRUE(drawn(content, heading));
    EXPECT_TRUE(drawn(content, selector));
    EXPECT_EQ(content.size(), heading.size() + selector.size() + 7);
    for (std::size_t slot = 0; slot < 7; ++slot) {
        const auto icon = named(content, "library-icon-" + std::to_string(slot));
        ASSERT_TRUE(icon.has_value()) << slot;
        EXPECT_EQ(icon->x, slot == 6 ? 12 : 12 + static_cast<int>(slot) * 24) << slot;
        EXPECT_EQ(icon->y, slot == 6 ? 68 : 44) << slot;
        EXPECT_EQ(icon->atlas, library.sheets[slot].id) << slot;
        EXPECT_EQ(icon->palette, kAtlas.palettes[kRamp].content) << slot;
    }
}

TEST(IconLibrary, BracketsTheCursorsIconWhileItBlinksOn) {
    const auto library = libraryOf(2);
    const auto on      = kirpich::render::IconLibraryScreen({.cursor = 1}, library, {}, true, kAtlas, kRamp);
    const auto want    = kirpich::render::SelectionCorners("library-cursor", 34, 42, 20, 20,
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
    const auto off = kirpich::render::IconLibraryScreen({.cursor = 1}, library, {}, false, kAtlas, kRamp);
    EXPECT_TRUE(off[1].regions.empty());
    const auto empty = kirpich::render::IconLibraryScreen({}, {}, {}, true, kAtlas, kRamp);
    EXPECT_TRUE(empty[1].regions.empty()) << "an empty library has nothing to bracket";
}

// The shared arrow, while the mouse is here and the grid is up.
TEST(IconLibrary, DrawsTheBackArrowForTheMouse) {
    const auto library = libraryOf(2);
    const auto arrow   = [&](const IconLibraryState& ui) {
        const auto layers = kirpich::render::IconLibraryScreen(ui, library, {}, true, kAtlas, kRamp);
        return named(spritesOf(layers[1]), "back-button").has_value();
    };
    EXPECT_TRUE(arrow({.mouseHere = true}));
    EXPECT_FALSE(arrow({}));
    EXPECT_FALSE(arrow({.mouseHere = true, .question = IconLibraryQuestion::REPLACE}))
        << "the question has answers of its own";
}

TEST(IconLibrary, TheQuestionTakesTheGridsPlace) {
    const auto layers = kirpich::render::IconLibraryScreen(
        {.question = IconLibraryQuestion::REPLACE, .answerYes = true}, libraryOf(2), {}, true, kAtlas, kRamp);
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

// ── The two libraries ───────────────────────────────────────────────────────────────────────────

TEST(IconLibrary, OpensOnTheLibraryThatHoldsTheIcon) {
    Player player{3, 4};
    player.has(player.kept.icons[2]);
    GameContext game = opened(player.wiring());
    EXPECT_EQ(game.iconLibrary,
              (IconLibraryState{.library = IconLibraryChoice::CUSTOM, .cursor = 2})) << "a kept icon";

    player.has(player.icons[1]);
    EXPECT_EQ(opened(player.wiring()).iconLibrary, (IconLibraryState{.cursor = 1})) << "a built-in icon";

    player.kept.icons.push_back(player.icons[1]);
    EXPECT_EQ(opened(player.wiring()).iconLibrary.library, IconLibraryChoice::BUILT_IN) << "built-in first";

    player.has(kDrawn);
    EXPECT_EQ(opened(player.wiring()).iconLibrary, IconLibraryState{}) << "neither holds it";
}

TEST(IconLibrary, AnEmptyLibraryOpensOnTheSelector) {
    Player      empty{0, 0};
    GameContext game = opened(empty.wiring());
    EXPECT_TRUE(game.iconLibrary.onSelector);
    EXPECT_EQ(game.iconLibrary.library, IconLibraryChoice::BUILT_IN);
    EXPECT_TRUE(opened({}).iconLibrary.onSelector) << "nothing wired";
    EXPECT_FALSE(opened(Player{}.wiring()).iconLibrary.onSelector);
}

TEST(IconLibrary, UpFromTheTopRowReachesTheSelectorAndDownReturns) {
    Player      player{8};
    const auto  w    = player.wiring();
    GameContext game = opened(w);
    game.iconLibrary.cursor    = 2;
    game.screens.cursorVisible = false;
    frame(game, w, {Action::MenuUp});
    EXPECT_TRUE(game.iconLibrary.onSelector);
    EXPECT_EQ(game.iconLibrary.cursor, 2u) << "kept for the way back";
    EXPECT_EQ(game.audioCues.square, SquareSfxId::TINK);
    EXPECT_TRUE(game.screens.cursorVisible);

    frame(game, w, {Action::MenuUp});
    EXPECT_TRUE(game.iconLibrary.onSelector) << "an end stop";
    EXPECT_EQ(game.audioCues.square, SquareSfxId::NONE);

    frame(game, w, {Action::MenuDown});
    EXPECT_FALSE(game.iconLibrary.onSelector);
    EXPECT_EQ(game.iconLibrary.cursor, 2u);
    EXPECT_EQ(game.audioCues.square, SquareSfxId::TINK);
}

TEST(IconLibrary, TheSelectorChangesTheLibrary) {
    Player      player{8, 3};
    const auto  w    = player.wiring();
    GameContext game = opened(w);
    game.iconLibrary.cursor = 4;
    frame(game, w, {Action::MenuUp});
    ASSERT_TRUE(game.iconLibrary.onSelector);

    frame(game, w, {Action::MenuLeft});
    EXPECT_EQ(game.iconLibrary.library, IconLibraryChoice::BUILT_IN) << "an end stop";
    EXPECT_EQ(game.audioCues.square, SquareSfxId::NONE);
    EXPECT_EQ(game.iconLibrary.cursor, 4u);

    frame(game, w, {Action::MenuRight});
    EXPECT_EQ(game.iconLibrary.library, IconLibraryChoice::CUSTOM);
    EXPECT_EQ(game.iconLibrary.cursor, 0u) << "on the first icon";
    EXPECT_TRUE(game.iconLibrary.onSelector) << "the cursor stays on the selector";
    EXPECT_EQ(game.audioCues.square, SquareSfxId::TINK);
    frame(game, w, {Action::MenuRight});
    EXPECT_EQ(game.iconLibrary.library, IconLibraryChoice::CUSTOM) << "an end stop";
    EXPECT_EQ(game.audioCues.square, SquareSfxId::NONE);
    frame(game, w, {Action::MenuLeft});
    EXPECT_EQ(game.iconLibrary.library, IconLibraryChoice::BUILT_IN);

    frame(game, w, {Action::Confirm});
    EXPECT_EQ(game.iconLibrary.library, IconLibraryChoice::CUSTOM) << "A changes it";
    frame(game, w, {Action::Start});
    EXPECT_EQ(game.iconLibrary.library, IconLibraryChoice::BUILT_IN) << "so does Start";
    EXPECT_EQ(game.flow.gameState, GameState::ICON_LIBRARY);
    EXPECT_TRUE(player.saved.empty());

    frame(game, w, {Action::Back});
    expectBackAtTheMenu(game);
}

TEST(IconLibrary, DownFromTheSelectorOverAnEmptyLibraryDoesNothing) {
    Player      player{2, 0};
    const auto  w    = player.wiring();
    GameContext game = opened(w);
    frame(game, w, {Action::MenuUp});
    frame(game, w, {Action::MenuRight});
    ASSERT_EQ(game.iconLibrary.library, IconLibraryChoice::CUSTOM);
    frame(game, w, {Action::MenuDown});
    EXPECT_TRUE(game.iconLibrary.onSelector);
    EXPECT_EQ(game.audioCues.square, SquareSfxId::NONE);
}

TEST(IconLibrary, TakesAKeptIcon) {
    Player      player{2, 3};
    const auto  w    = player.wiring();
    GameContext game = opened(w);
    frame(game, w, {Action::MenuUp});
    frame(game, w, {Action::MenuRight});
    frame(game, w, {Action::MenuDown});
    frame(game, w, {Action::MenuRight});
    frame(game, w, {Action::Confirm});
    EXPECT_EQ(player.profile, (PlayerProfile{.iconEdited = true, .icon = player.kept.icons[1]}));
    ASSERT_EQ(player.saved.size(), 1u);
    EXPECT_TRUE(player.keptSaved.empty()) << "a pick changes no kept icon";
    expectBackAtTheMenu(game);
}

// A drawing the player kept can be taken again, so nothing is lost by replacing it.
TEST(IconLibrary, ReplacesAKeptDrawingWithoutAsking) {
    Player player{2, 3};
    player.has(player.kept.icons[0]);
    const auto  w    = player.wiring();
    GameContext game = opened(w);
    game.iconLibrary.library = IconLibraryChoice::BUILT_IN;
    game.iconLibrary.cursor  = 1;
    frame(game, w, {Action::Confirm});
    EXPECT_EQ(game.iconLibrary.question, IconLibraryQuestion::NONE);
    EXPECT_EQ(player.profile.icon, player.icons[1]);
    expectBackAtTheMenu(game);
}

// ── Deleting a kept icon ────────────────────────────────────────────────────────────────────────

namespace {

// The custom library with the cursor on `slot`.
GameContext onKept(const IconLibraryWiring& w, std::size_t slot) {
    GameContext game         = opened(w);
    game.iconLibrary.library = IconLibraryChoice::CUSTOM;
    game.iconLibrary.cursor  = slot;
    return game;
}

// Start on the icon under the cursor, then "yes".
void deleteAt(GameContext& game, const IconLibraryWiring& w) {
    frame(game, w, {Action::Start});
    frame(game, w, {Action::MenuRight});
    frame(game, w, {Action::Confirm});
}

}  // namespace

TEST(IconLibrary, StartOnAKeptIconAsksToDeleteIt) {
    Player            player{2, 3};
    const CustomIcons before = player.kept;
    const auto        w      = player.wiring();
    GameContext       game   = onKept(w, 1);

    for (const Action no : {Action::Confirm, Action::Back}) {
        frame(game, w, {Action::Start});
        EXPECT_EQ(game.iconLibrary.question, IconLibraryQuestion::DELETE_ICON);
        EXPECT_FALSE(game.iconLibrary.answerYes) << "it opens on no";
        EXPECT_EQ(game.audioCues.square, SquareSfxId::CHANGE_SCREEN);
        frame(game, w, {no});
        EXPECT_EQ(game.iconLibrary,
                  (IconLibraryState{.library = IconLibraryChoice::CUSTOM, .cursor = 1}))
            << "the grid, its cursor where it was";
        EXPECT_EQ(player.kept, before);
        EXPECT_TRUE(player.keptSaved.empty());
    }

    frame(game, w, {Action::Start});
    frame(game, w, {Action::MenuRight});
    frame(game, w, {Action::Confirm});
    EXPECT_EQ(player.kept.icons, (std::vector<ProfileIcon>{before.icons[0], before.icons[2]}));
    ASSERT_EQ(player.keptSaved.size(), 1u);
    EXPECT_EQ(player.keptSaved[0], player.kept);
    EXPECT_EQ(game.iconLibrary,
              (IconLibraryState{.library = IconLibraryChoice::CUSTOM, .cursor = 1}))
        << "on the icon that closed up into its place";
    EXPECT_EQ(game.flow.gameState, GameState::ICON_LIBRARY);
    EXPECT_EQ(game.audioCues.square, SquareSfxId::CHANGE_SCREEN) << "the question's closing cue";
    EXPECT_TRUE(player.saved.empty()) << "the profile is not written";
}

TEST(IconLibrary, AfterTheLastIconGoesTheCursorMovesBack) {
    Player      player{2, 2};
    const auto  w    = player.wiring();
    GameContext game = onKept(w, 1);
    deleteAt(game, w);
    EXPECT_EQ(player.kept.icons.size(), 1u);
    EXPECT_EQ(game.iconLibrary.cursor, 0u) << "onto the last icon";
    EXPECT_FALSE(game.iconLibrary.onSelector);

    deleteAt(game, w);
    EXPECT_TRUE(player.kept.icons.empty());
    EXPECT_TRUE(game.iconLibrary.onSelector) << "nothing is left";
    EXPECT_EQ(game.iconLibrary.cursor, 0u);
    EXPECT_EQ(player.keptSaved.size(), 2u);
}

TEST(IconLibrary, DeletingAKeptIconLeavesTheProfilesIcon) {
    Player player{2, 3};
    player.has(player.kept.icons[1]);
    const PlayerProfile before = player.profile;
    const auto          w      = player.wiring();
    GameContext         game   = opened(w);
    ASSERT_EQ(game.iconLibrary.cursor, 1u);
    deleteAt(game, w);
    EXPECT_EQ(player.profile, before);
    EXPECT_TRUE(player.saved.empty());

    game.iconLibrary.library = IconLibraryChoice::BUILT_IN;
    game.iconLibrary.cursor  = 0;
    frame(game, w, {Action::Confirm});
    EXPECT_EQ(game.iconLibrary.question, IconLibraryQuestion::REPLACE) << "no library holds it now";
}

TEST(IconLibrary, OnlyStartOnAKeptIconDeletes) {
    Player      player{2, 3};
    const auto  w    = player.wiring();
    GameContext game = onKept(w, 2);
    frame(game, w, {Action::Confirm});
    EXPECT_EQ(player.profile.icon, player.kept.icons[2]) << "A takes a kept icon";
    EXPECT_EQ(player.kept.icons.size(), 3u);
    expectBackAtTheMenu(game);

    Player      none{2, 0};
    const auto  nw    = none.wiring();
    GameContext empty = onKept(nw, 0);
    empty.iconLibrary.onSelector = false;
    frame(empty, nw, {Action::Start});
    EXPECT_EQ(empty.iconLibrary.question, IconLibraryQuestion::NONE) << "no icon to delete";
    EXPECT_EQ(empty.flow.gameState, GameState::ICON_LIBRARY);

    sys::PointerState click = over(0);
    click.clicked           = true;
    GameContext byMouse     = onKept(w, 0);
    frame(byMouse, w, {}, click);
    EXPECT_EQ(byMouse.iconLibrary.question, IconLibraryQuestion::NONE) << "the mouse picks";
    EXPECT_EQ(player.kept.icons.size(), 3u);
}

// ── The selector and the mouse ──────────────────────────────────────────────────────────────────

TEST(IconLibrary, TheSelectorsRowSpansTheScreenAroundItsWord) {
    EXPECT_EQ(layout::kSelectorY, 28);
    EXPECT_TRUE(layout::selectorRowAt(0, 26));
    EXPECT_TRUE(layout::selectorRowAt(159, 37));
    EXPECT_FALSE(layout::selectorRowAt(80, 25));
    EXPECT_FALSE(layout::selectorRowAt(80, 38));
    EXPECT_FALSE(layout::selectorRowAt(160, 30));

    const auto builtIn = layout::selectorLayout(IconLibraryChoice::BUILT_IN);
    EXPECT_EQ(builtIn.valueX, 48);
    EXPECT_EQ(builtIn.leftArrowX, 32);
    EXPECT_EQ(builtIn.rightArrowX, 120);
    const auto custom = layout::selectorLayout(IconLibraryChoice::CUSTOM);
    EXPECT_EQ(custom.valueX, 56);
    EXPECT_EQ(custom.leftArrowX, 40);
    EXPECT_EQ(custom.rightArrowX, 112);
}

TEST(IconLibrary, TheMousePutsTheCursorOnTheSelectorOrAnIcon) {
    Player      player{3, 2};
    const auto  w    = player.wiring();
    GameContext game = opened(w);
    game.iconLibrary.cursor    = 2;
    game.screens.cursorVisible = false;
    frame(game, w, {}, {.cursor = {150, 30}, .onScreen = true, .moved = true});
    EXPECT_TRUE(game.iconLibrary.onSelector);
    EXPECT_TRUE(game.screens.cursorVisible);
    EXPECT_EQ(game.audioCues.square, SquareSfxId::NONE) << "the mouse cues nothing";
    EXPECT_EQ(game.iconLibrary.cursor, 2u);

    frame(game, w, {}, over(2));
    EXPECT_FALSE(game.iconLibrary.onSelector) << "back onto the icon it was on";
    EXPECT_EQ(game.iconLibrary.cursor, 2u);
    frame(game, w, {}, {.cursor = {150, 30}, .onScreen = true, .moved = true});
    frame(game, w, {}, over(5));
    EXPECT_TRUE(game.iconLibrary.onSelector) << "a slot with no icon in it";
}

TEST(IconLibrary, AClickOnTheSelectorChangesTheLibrary) {
    Player      player{3, 2};
    const auto  w     = player.wiring();
    GameContext game  = opened(w);
    const auto  click = [&](int x) {
        frame(game, w, {}, {.cursor = {x, 30}, .onScreen = true, .clicked = true});
    };
    click(36);
    EXPECT_EQ(game.iconLibrary.library, IconLibraryChoice::BUILT_IN) << "where the left arrow would stand";
    EXPECT_TRUE(game.iconLibrary.onSelector) << "the click puts the cursor there";
    click(124);
    EXPECT_EQ(game.iconLibrary.library, IconLibraryChoice::CUSTOM) << "the right arrow";
    EXPECT_EQ(game.audioCues.square, SquareSfxId::TINK);
    click(44);
    EXPECT_EQ(game.iconLibrary.library, IconLibraryChoice::BUILT_IN) << "custom's left arrow";
    click(80);
    EXPECT_EQ(game.iconLibrary.library, IconLibraryChoice::CUSTOM) << "the word cycles";
    click(5);
    EXPECT_EQ(game.iconLibrary.library, IconLibraryChoice::BUILT_IN) << "anywhere else on the row";
    EXPECT_EQ(game.flow.gameState, GameState::ICON_LIBRARY);
}

// ── The selector's picture ──────────────────────────────────────────────────────────────────────

TEST(IconLibrary, DrawsTheSelectorUnderTheHeading) {
    const auto library = libraryOf(2);
    const auto sheets  = keptSheets(3);
    const auto onBuilt = spritesOf(kirpich::render::IconLibraryScreen({}, library, sheets, true, kAtlas, kRamp)[1]);
    EXPECT_TRUE(drawn(onBuilt, Glyphs("built-in", 48, 28, 8, kAtlas, kRamp)));
    EXPECT_TRUE(named(onBuilt, "-right").has_value());
    EXPECT_EQ(named(onBuilt, "-right")->x, 120);
    EXPECT_EQ(named(onBuilt, "-right")->y, 28);
    EXPECT_FALSE(named(onBuilt, "-left").has_value()) << "nothing lies that way";
    EXPECT_EQ(named(onBuilt, "library-icon-0")->atlas, library.sheets[0].id);
    EXPECT_FALSE(named(onBuilt, "library-icon-2").has_value());

    const auto onCustom = spritesOf(kirpich::render::IconLibraryScreen(
        {.library = IconLibraryChoice::CUSTOM}, library, sheets, true, kAtlas, kRamp)[1]);
    EXPECT_TRUE(drawn(onCustom, Glyphs("custom", 56, 28, 8, kAtlas, kRamp)));
    EXPECT_EQ(named(onCustom, "-left")->x, 40);
    EXPECT_FALSE(named(onCustom, "-right").has_value());
    for (std::size_t slot = 0; slot < 3; ++slot) {
        const auto icon = named(onCustom, "library-icon-" + std::to_string(slot));
        ASSERT_TRUE(icon.has_value()) << slot;
        EXPECT_EQ(icon->atlas, sheets[slot].id) << slot;
        EXPECT_EQ(icon->x, 12 + static_cast<int>(slot) * 24) << slot;
        EXPECT_EQ(icon->y, 44) << slot;
    }
}

TEST(IconLibrary, BracketsTheSelectorsWordWhileTheCursorIsThere) {
    const auto library = libraryOf(2);
    const auto ink     = kirpich::render::shadesOf(kAtlas, kRamp)[0];
    const auto onBuilt = kirpich::render::IconLibraryScreen({.onSelector = true}, library, {}, true, kAtlas, kRamp);
    expectRegions(onBuilt[1].regions, kirpich::render::SelectionCorners("library-cursor", 46, 26, 68, 12, ink));
    const auto onCustom = kirpich::render::IconLibraryScreen(
        {.library = IconLibraryChoice::CUSTOM, .onSelector = true}, library, {}, true, kAtlas, kRamp);
    // An empty library: the selector's brackets alone.
    expectRegions(onCustom[1].regions, kirpich::render::SelectionCorners("library-cursor", 54, 26, 52, 12, ink));
    EXPECT_TRUE(kirpich::render::IconLibraryScreen({.onSelector = true}, library, {}, false, kAtlas, kRamp)[1]
                    .regions.empty());
    const auto onSlot = kirpich::render::IconLibraryScreen({.library = IconLibraryChoice::CUSTOM, .cursor = 1},
                                                           library, keptSheets(2), true, kAtlas, kRamp);
    expectRegions(onSlot[1].regions, kirpich::render::SelectionCorners("library-cursor", 34, 42, 20, 20, ink));
}

TEST(IconLibrary, TheDeleteQuestionTakesTheGridsPlace) {
    const auto layers = kirpich::render::IconLibraryScreen(
        {.library = IconLibraryChoice::CUSTOM, .question = IconLibraryQuestion::DELETE_ICON}, libraryOf(2),
        keptSheets(2), true, kAtlas, kRamp);
    const auto want = kirpich::render::YesNoQuestion("expected", "icon library", "delete icon?", "", false, true,
                                                     kAtlas, kRamp);
    ASSERT_EQ(layers.size(), 2u);
    const auto question = spritesOf(want);
    EXPECT_TRUE(drawn(spritesOf(layers[1]), {question.begin(), question.end()}));
    EXPECT_EQ(spritesOf(layers[1]).size(), question.size());
    EXPECT_TRUE(layers[1].regions.empty());
}
