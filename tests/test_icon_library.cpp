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
#include "render/components/arrow.h"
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
#include "state/platform.h"

namespace {

// A screen's state as it opens on this platform: where a finger is the pointer, the mouse is here from the first frame.
template <typename State>
State asOpened(State state) {
    state.mouseHere = kirpich::kFingerIsThePointer;
    return state;
}

namespace sys    = kirpich::systems;
namespace layout = kirpich::render::icon_library;
using kirpich::Action;
using kirpich::CustomIcons;
using kirpich::EditProfileRow;
using kirpich::GameState;
using kirpich::IconLibraryChoice;
using kirpich::IconLibraryQuestion;
using kirpich::IconLibraryState;
using kirpich::IconLibraryView;
using kirpich::PlayerProfile;
using kirpich::ProfileIcon;
using kirpich::SquareSfxId;
using kirpich::render::Glyphs;
using sys::GameContext;
using sys::IconLibraryWiring;

// An icon told from every other by its first pixels: `n` written across them in two bits each.
ProfileIcon iconNumbered(std::size_t n) {
    ProfileIcon icon = kirpich::blankProfileIcon();
    for (std::size_t i = 0; i < 6; ++i) icon[i] = static_cast<std::uint8_t>(n >> (2 * i) & 3);
    return icon;
}

// What a player draws: in no library these tests make.
const ProfileIcon kDrawn = iconNumbered(400);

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

// The grid of `choice`'s set, its cursor on `cursor`.
GameContext onGrid(const IconLibraryWiring& w, std::size_t cursor = 0,
                   IconLibraryChoice choice = IconLibraryChoice::BUILT_IN) {
    GameContext game         = opened(w);
    game.iconLibrary.view    = IconLibraryView::GRID;
    game.iconLibrary.library = choice;
    game.iconLibrary.cursor  = cursor;
    return game;
}

// A left click at a pixel of the screen.
sys::PointerState clickAt(int x, int y) { return {.cursor = {x, y}, .onScreen = true, .clicked = true}; }

// The mouse over the middle of `slot`, moved there this tick.
sys::PointerState over(std::size_t slot) {
    return {.cursor   = {layout::slotX(slot) + 8, layout::slotY(slot) + 8},
            .onScreen = true,
            .moved    = true};
}

void expectOnTheSets(const GameContext& game, IconLibraryChoice on) {
    EXPECT_EQ(game.flow.gameState, GameState::ICON_LIBRARY);
    EXPECT_EQ(game.iconLibrary.view, IconLibraryView::SETS);
    EXPECT_EQ(game.iconLibrary.library, on);
    EXPECT_EQ(game.audioCues.square, SquareSfxId::CHANGE_SCREEN);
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

TEST(IconLibrary, OpensOnTheSetsScreen) {
    Player player{3};
    player.has(player.icons[2]);
    GameContext game;
    game.iconLibrary   = {.view = IconLibraryView::GRID, .library = IconLibraryChoice::CUSTOM, .cursor = 1,
                          .question = IconLibraryQuestion::REPLACE, .answerYes = true};
    const auto wiring  = player.wiring();
    sys::openIconLibrary(game, wiring);
    EXPECT_EQ(game.flow.gameState, GameState::ICON_LIBRARY);
    EXPECT_EQ(game.iconLibrary, asOpened(IconLibraryState{}));
    EXPECT_EQ(game.audioCues.square, SquareSfxId::CHANGE_SCREEN);
    EXPECT_TRUE(game.screens.cursorVisible);
    EXPECT_EQ(game.flow.timer1, sys::kScreenBlinkFrames);
}

TEST(IconLibrary, OpensOnTheSetThatHoldsTheIcon) {
    Player player{3, 4};
    player.has(player.kept.icons[2]);
    EXPECT_EQ(opened(player.wiring()).iconLibrary, asOpened(IconLibraryState{.library = IconLibraryChoice::CUSTOM}))
        << "a kept icon";
    player.has(player.icons[1]);
    EXPECT_EQ(opened(player.wiring()).iconLibrary.library, IconLibraryChoice::BUILT_IN) << "a built-in icon";
    player.kept.icons.push_back(player.icons[1]);
    EXPECT_EQ(opened(player.wiring()).iconLibrary.library, IconLibraryChoice::BUILT_IN) << "built-in first";
    player.has(kDrawn);
    EXPECT_EQ(opened(player.wiring()).iconLibrary.library, IconLibraryChoice::BUILT_IN) << "neither holds it";
    player.has(player.kept.icons[0]);
    player.profile.iconEdited = false;
    EXPECT_EQ(opened(player.wiring()).iconLibrary.library, IconLibraryChoice::BUILT_IN) << "an icon nothing shows";
    EXPECT_EQ(opened({}).iconLibrary, asOpened(IconLibraryState{})) << "nothing wired";
}

// ── The sets screen ─────────────────────────────────────────────────────────────────────────────

TEST(IconLibrary, TheSetsScreenWalksItsTwoRows) {
    Player      player;
    const auto  w    = player.wiring();
    GameContext game = opened(w);
    frame(game, w, {Action::MenuUp});
    EXPECT_EQ(game.iconLibrary.library, IconLibraryChoice::BUILT_IN) << "an end stop";
    EXPECT_EQ(game.audioCues.square, SquareSfxId::NONE);
    frame(game, w, {Action::MenuDown});
    EXPECT_EQ(game.iconLibrary.library, IconLibraryChoice::CUSTOM);
    EXPECT_EQ(game.audioCues.square, SquareSfxId::TINK);
    frame(game, w, {Action::MenuDown});
    EXPECT_EQ(game.iconLibrary.library, IconLibraryChoice::CUSTOM) << "an end stop";
    EXPECT_EQ(game.audioCues.square, SquareSfxId::NONE);
    frame(game, w, {Action::MenuUp});
    EXPECT_EQ(game.iconLibrary.library, IconLibraryChoice::BUILT_IN);
    EXPECT_EQ(game.iconLibrary.view, IconLibraryView::SETS);
}

// A or Start opens the set's grid, on the profile's icon when the set holds it and on its first icon otherwise.
TEST(IconLibrary, AOrStartOpensTheSetsGrid) {
    for (const Action press : {Action::Confirm, Action::Start}) {
        Player player{3, 5};
        player.has(player.kept.icons[3]);
        const auto  w    = player.wiring();
        GameContext game = opened(w);
        ASSERT_EQ(game.iconLibrary.library, IconLibraryChoice::CUSTOM);
        game.screens.cursorVisible = false;
        frame(game, w, {press});
        EXPECT_EQ(game.iconLibrary,
                  asOpened(IconLibraryState{.view = IconLibraryView::GRID, .library = IconLibraryChoice::CUSTOM, .cursor = 3}));
        EXPECT_EQ(game.audioCues.square, SquareSfxId::CHANGE_SCREEN);
        EXPECT_TRUE(game.screens.cursorVisible);
        EXPECT_TRUE(player.saved.empty());

        frame(game, w, {Action::Back});
        frame(game, w, {Action::MenuUp});
        frame(game, w, {press});
        EXPECT_EQ(game.iconLibrary,
                  asOpened(IconLibraryState{.view = IconLibraryView::GRID, .library = IconLibraryChoice::BUILT_IN}))
            << "the built-in set does not hold it";
    }
}

TEST(IconLibrary, BOnTheSetsScreenReturnsToTheMenu) {
    Player      player;
    const auto  w    = player.wiring();
    GameContext game = opened(w);
    frame(game, w, {Action::MenuDown});
    frame(game, w, {Action::Back});
    EXPECT_EQ(game.audioCues.square, SquareSfxId::CHANGE_SCREEN);
    EXPECT_TRUE(player.saved.empty());
    expectBackAtTheMenu(game);
}

TEST(IconLibrary, TheMouseOnTheSetsScreen) {
    Player      player{2, 2};
    const auto  w    = player.wiring();
    GameContext game = opened(w);
    game.screens.cursorVisible = false;
    frame(game, w, {}, {.cursor = {120, 46}, .onScreen = true, .moved = true});
    EXPECT_EQ(game.iconLibrary.library, IconLibraryChoice::CUSTOM) << "the row's whole width";
    EXPECT_TRUE(game.screens.cursorVisible);
    EXPECT_EQ(game.audioCues.square, SquareSfxId::NONE) << "the mouse cues nothing";
    frame(game, w, {}, {.cursor = {120, 60}, .onScreen = true, .moved = true});
    EXPECT_EQ(game.iconLibrary.library, IconLibraryChoice::CUSTOM) << "off the rows";

    frame(game, w, {}, clickAt(4, 33));
    EXPECT_EQ(game.iconLibrary,
              (IconLibraryState{.view = IconLibraryView::GRID, .library = IconLibraryChoice::BUILT_IN,
                                .mouseHere = true}))
        << "a click on built-in enters it";

    for (const sys::PointerState back : {clickAt(8, 8), sys::PointerState{.cursor = {80, 80}, .onScreen = true,
                                                                          .rightClicked = true}}) {
        GameContext sets = opened(w);
        frame(sets, w, {}, back);
        expectBackAtTheMenu(sets);
    }
}

TEST(IconLibrary, ASetsRowIsTheScreensWidthAndItsPitch) {
    EXPECT_EQ(layout::setRowY(IconLibraryChoice::BUILT_IN), 32);
    EXPECT_EQ(layout::setRowY(IconLibraryChoice::CUSTOM), 44);
    EXPECT_EQ(layout::setRowAt(0, 30), IconLibraryChoice::BUILT_IN);
    EXPECT_EQ(layout::setRowAt(159, 41), IconLibraryChoice::BUILT_IN);
    EXPECT_EQ(layout::setRowAt(0, 42), IconLibraryChoice::CUSTOM);
    EXPECT_EQ(layout::setRowAt(80, 53), IconLibraryChoice::CUSTOM);
    EXPECT_FALSE(layout::setRowAt(80, 29).has_value());
    EXPECT_FALSE(layout::setRowAt(80, 54).has_value());
    EXPECT_FALSE(layout::setRowAt(160, 32).has_value());
}

// ── The grid's cursor ───────────────────────────────────────────────────────────────────────────

TEST(IconLibrary, LeftAndRightStopAtTheRowsEndsAndTheLastIcon) {
    Player      player{8};
    const auto  w    = player.wiring();
    GameContext game = onGrid(w);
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
    GameContext game = onGrid(w, 6);
    frame(game, w, {Action::MenuDown});
    EXPECT_EQ(game.iconLibrary.cursor, 6u) << "the last row";
    EXPECT_EQ(game.audioCues.square, SquareSfxId::NONE);
    frame(game, w, {Action::MenuUp});
    EXPECT_EQ(game.iconLibrary.cursor, 0u);
    frame(game, w, {Action::MenuUp});
    EXPECT_EQ(game.iconLibrary.cursor, 0u) << "the first page's top row is an end stop";
    EXPECT_EQ(game.audioCues.square, SquareSfxId::NONE);
    EXPECT_EQ(game.iconLibrary.view, IconLibraryView::GRID);
    frame(game, w, {Action::MenuDown});
    EXPECT_EQ(game.iconLibrary.cursor, 6u);
    EXPECT_EQ(game.audioCues.square, SquareSfxId::TINK);

    game.iconLibrary.cursor = 1;
    frame(game, w, {Action::MenuDown});
    EXPECT_EQ(game.iconLibrary.cursor, 1u) << "nothing stands under the second icon, and no page follows";
    EXPECT_EQ(game.audioCues.square, SquareSfxId::NONE);
}

// Down from a page's bottom row is the next page's top row, or its last icon when that place is empty; Up from a
// page's top row is the page before's bottom row.
TEST(IconLibrary, UpAndDownCrossThePages) {
    Player      player{30};
    const auto  w    = player.wiring();
    GameContext game = onGrid(w, 20);
    frame(game, w, {Action::MenuDown});
    EXPECT_EQ(game.iconLibrary.cursor, 26u);
    EXPECT_EQ(game.audioCues.square, SquareSfxId::TINK);
    frame(game, w, {Action::MenuUp});
    EXPECT_EQ(game.iconLibrary.cursor, 20u);
    EXPECT_EQ(game.audioCues.square, SquareSfxId::TINK);

    Player      shorter{26};
    const auto  s    = shorter.wiring();
    GameContext last = onGrid(s, 22);
    frame(last, s, {Action::MenuDown});
    EXPECT_EQ(last.iconLibrary.cursor, 25u) << "nothing under it on the next page: its last icon";
    frame(last, s, {Action::MenuDown});
    EXPECT_EQ(last.iconLibrary.cursor, 25u) << "the last page's end";
    EXPECT_EQ(last.audioCues.square, SquareSfxId::NONE);
}

TEST(IconLibrary, AClickOnAPageArrowTurnsThePage) {
    Player      player{30};
    const auto  w    = player.wiring();
    GameContext game = onGrid(w, 3);
    frame(game, w, {}, clickAt(layout::kPageArrowX - 2, layout::kPageUpArrowY));
    EXPECT_EQ(game.iconLibrary.cursor, 3u) << "no page above the first";
    frame(game, w, {}, clickAt(layout::kPageArrowX + 4, layout::kPageDownArrowY + 4));
    EXPECT_EQ(game.iconLibrary.cursor, 27u) << "the same place on the next page";
    EXPECT_EQ(game.audioCues.square, SquareSfxId::TINK);
    frame(game, w, {}, clickAt(layout::kPageArrowX + 4, layout::kPageDownArrowY + 4));
    EXPECT_EQ(game.iconLibrary.cursor, 27u) << "no page below the last";
    frame(game, w, {}, clickAt(layout::kPageArrowX + 9, layout::kPageUpArrowY - 2));
    EXPECT_EQ(game.iconLibrary.cursor, 3u) << "the arrow's reach";

    game.iconLibrary.cursor = 5;
    frame(game, w, {}, clickAt(layout::kPageArrowX, layout::kPageDownArrowY));
    EXPECT_EQ(game.iconLibrary.cursor, 29u) << "nothing at that place: the last icon";
    EXPECT_EQ(game.flow.gameState, GameState::ICON_LIBRARY);
    EXPECT_TRUE(player.saved.empty());
}

TEST(IconLibrary, ThePageArrowsTakeNoSlotsPixels) {
    EXPECT_EQ(layout::kPageArrowX, 76);
    EXPECT_EQ(layout::kPageUpArrowY, 28);
    EXPECT_EQ(layout::kPageDownArrowY, 132);
    EXPECT_EQ(layout::pageArrowAt(76, 26), -1);
    EXPECT_EQ(layout::pageArrowAt(76, 35), -1);
    EXPECT_EQ(layout::pageArrowAt(76, 36), 0) << "the top row's reach";
    EXPECT_EQ(layout::slotAt(76, 36), std::size_t{2});
    EXPECT_EQ(layout::pageArrowAt(85, 131), 0) << "the bottom row's reach";
    EXPECT_EQ(layout::slotAt(85, 131), std::size_t{21});
    EXPECT_EQ(layout::pageArrowAt(85, 132), +1);
    EXPECT_EQ(layout::pageArrowAt(85, 141), +1);
    EXPECT_EQ(layout::pageArrowAt(86, 141), 0);
    EXPECT_EQ(layout::pageArrowAt(73, 30), 0);
    EXPECT_EQ(layout::pageCount(0), 1u);
    EXPECT_EQ(layout::pageCount(24), 1u);
    EXPECT_EQ(layout::pageCount(25), 2u);
    EXPECT_EQ(layout::pageOf(23), 0u);
    EXPECT_EQ(layout::pageOf(24), 1u);
}

TEST(IconLibrary, BOnTheGridReturnsToTheSets) {
    Player      player{2, 2};
    const auto  w    = player.wiring();
    GameContext game = onGrid(w, 1, IconLibraryChoice::CUSTOM);
    frame(game, w, {Action::Back});
    expectOnTheSets(game, IconLibraryChoice::CUSTOM);
    EXPECT_TRUE(player.saved.empty());
}

// ── The pick ────────────────────────────────────────────────────────────────────────────────────

TEST(IconLibrary, TakesTheIconUnderTheCursor) {
    for (const Action press : {Action::Confirm, Action::Start}) {
        Player      player;
        const auto  w    = player.wiring();
        GameContext game = onGrid(w);
        frame(game, w, {Action::MenuRight});
        frame(game, w, {press});
        EXPECT_EQ(player.profile, (PlayerProfile{.iconEdited = true, .icon = player.icons[1]}));
        ASSERT_EQ(player.saved.size(), 1u);
        EXPECT_EQ(player.saved[0], player.profile);
        EXPECT_EQ(game.audioCues.square, SquareSfxId::TINK);
        expectBackAtTheMenu(game);
    }
}

TEST(IconLibrary, TakesAnIconOnALaterPage) {
    Player      player{30};
    const auto  w    = player.wiring();
    GameContext game = onGrid(w, 27);
    frame(game, w, {Action::Confirm});
    EXPECT_EQ(player.profile.icon, player.icons[27]);
    expectBackAtTheMenu(game);
}

TEST(IconLibrary, ReplacesOneOfItsOwnWithoutAsking) {
    Player player;
    player.has(player.icons[1]);
    const auto  w    = player.wiring();
    GameContext game = onGrid(w, 1);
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
    GameContext         game   = onGrid(w, 1);

    for (const Action no : {Action::Confirm, Action::Back}) {
        frame(game, w, {Action::Confirm});
        EXPECT_EQ(game.iconLibrary.question, IconLibraryQuestion::REPLACE);
        EXPECT_FALSE(game.iconLibrary.answerYes) << "it opens on no";
        frame(game, w, {no});
        EXPECT_EQ(game.iconLibrary, asOpened(IconLibraryState{.view = IconLibraryView::GRID, .cursor = 1}))
            << "the grid, its cursor where it was";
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

// With no icons, or no profile to write one to, nothing is taken, and B still leaves, by way of the sets screen.
TEST(IconLibrary, WithNothingToTakeOrWriteAPickDoesNothing) {
    Player       empty{0};
    Player       player;
    const auto   none      = empty.wiring();
    const auto   noProfile = IconLibraryWiring{.builtIn = player.icons};
    for (const IconLibraryWiring* w : {&none, &noProfile}) {
        GameContext game = onGrid(*w);
        for (const Action press : {Action::MenuDown, Action::Confirm, Action::Start, Action::Confirm}) {
            frame(game, *w, {press});
            EXPECT_EQ(game.flow.gameState, GameState::ICON_LIBRARY);
            EXPECT_EQ(game.iconLibrary.question, IconLibraryQuestion::NONE);
            EXPECT_EQ(game.iconLibrary.view, IconLibraryView::GRID);
        }
        frame(game, *w, {Action::Back});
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
    EXPECT_FALSE(sys::libraryHolds(player.icons, nullptr, player.kept.icons[0])) << "no custom set";
}

// ── The grid's mouse ────────────────────────────────────────────────────────────────────────────

TEST(IconLibrary, TheCursorFollowsTheMouseOntoAnIcon) {
    Player      player;
    const auto  w    = player.wiring();
    GameContext game = onGrid(w);
    game.screens.cursorVisible = false;
    frame(game, w, {}, over(1));
    EXPECT_EQ(game.iconLibrary.cursor, 1u);
    EXPECT_TRUE(game.screens.cursorVisible) << "shown where it has gone";
    EXPECT_EQ(game.audioCues.square, SquareSfxId::NONE) << "the mouse cues nothing";

    frame(game, w, {}, over(4));
    EXPECT_EQ(game.iconLibrary.cursor, 1u) << "a slot with no icon in it";
    frame(game, w, {}, {.cursor = {80, 141}, .onScreen = true, .moved = true});
    EXPECT_EQ(game.iconLibrary.cursor, 1u) << "off the grid";

    sys::PointerState still = over(0);
    still.moved             = false;
    frame(game, w, {}, still);
    EXPECT_EQ(game.iconLibrary.cursor, 1u) << "a mouse lying still leaves the cursor to the pad";
    frame(game, w, {Action::MenuLeft}, still);
    EXPECT_EQ(game.iconLibrary.cursor, 0u);
}

// A slot is a place on the page the cursor is on.
TEST(IconLibrary, TheMouseReadsThePageShown) {
    Player      player{30};
    const auto  w    = player.wiring();
    GameContext game = onGrid(w, 26);
    frame(game, w, {}, over(1));
    EXPECT_EQ(game.iconLibrary.cursor, 25u);
    frame(game, w, {}, over(6));
    EXPECT_EQ(game.iconLibrary.cursor, 25u) << "nothing there on this page";
}

TEST(IconLibrary, TheMousesButtonsTakeAndGoBack) {
    Player            player;
    const auto        w     = player.wiring();
    GameContext       game  = onGrid(w);
    sys::PointerState click = over(1);
    click.moved             = false;
    click.clicked           = true;
    frame(game, w, {}, click);
    EXPECT_EQ(player.profile.icon, player.icons[1]);
    EXPECT_EQ(player.saved.size(), 1u);
    expectBackAtTheMenu(game);

    game = onGrid(w);
    frame(game, w, {}, clickAt(80, 141));
    EXPECT_EQ(game.iconLibrary.view, IconLibraryView::GRID) << "a click off the grid takes nothing";
    frame(game, w, {}, {.cursor = {80, 141}, .onScreen = true, .rightClicked = true});
    EXPECT_EQ(player.saved.size(), 1u);
    expectOnTheSets(game, IconLibraryChoice::BUILT_IN);
}

TEST(IconLibrary, TheBackArrowGoesBack) {
    Player      player;
    const auto  w    = player.wiring();
    GameContext game = onGrid(w);
    EXPECT_EQ(game.iconLibrary.mouseHere, kirpich::kFingerIsThePointer);
    frame(game, w, {}, over(1));
    EXPECT_TRUE(game.iconLibrary.mouseHere);
    frame(game, w);
    EXPECT_EQ(game.iconLibrary.mouseHere, kirpich::kFingerIsThePointer) << "gone from the window";
    frame(game, w, {}, clickAt(8, 8));
    expectOnTheSets(game, IconLibraryChoice::BUILT_IN);
    frame(game, w, {}, clickAt(8, 8));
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
    EXPECT_EQ(layout::kPageIcons, 24u);
    EXPECT_EQ(layout::slotY(23) + 16, 128);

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

TEST(IconLibrary, DrawsTheSetsScreen) {
    const auto library = libraryOf(2);
    const auto layers  = kirpich::render::IconLibraryScreen({.library = IconLibraryChoice::CUSTOM}, library, {}, true,
                                                            kAtlas, kRamp);
    ASSERT_EQ(layers.size(), 2u);
    EXPECT_EQ(std::string_view{layers[1].key.value}, "icon-library");
    const auto content = spritesOf(layers[1]);
    const auto heading = Glyphs("icon library", 32, 16, 8, kAtlas, kRamp);
    const auto builtIn = Glyphs("built-in", 24, 32, 8, kAtlas, kRamp);
    const auto custom  = Glyphs("custom", 24, 44, 8, kAtlas, kRamp);
    const auto cursor  = Glyphs("-", 8, 44, 8, kAtlas, kRamp);
    EXPECT_TRUE(drawn(content, heading));
    EXPECT_TRUE(drawn(content, builtIn));
    EXPECT_TRUE(drawn(content, custom));
    EXPECT_TRUE(drawn(content, cursor));
    EXPECT_EQ(content.size(), heading.size() + builtIn.size() + custom.size() + cursor.size());
    EXPECT_TRUE(layers[1].regions.empty());
    EXPECT_FALSE(named(content, "library-icon-0").has_value()) << "no icons on the sets screen";

    const auto off = kirpich::render::IconLibraryScreen({}, library, {}, false, kAtlas, kRamp);
    EXPECT_FALSE(drawn(spritesOf(off[1]), Glyphs("-", 8, 32, 8, kAtlas, kRamp))) << "the cursor blinks";
}

TEST(IconLibrary, DrawsEachIconInItsSlotUnderTheSetsName) {
    const auto library = libraryOf(7);
    const auto layers  = kirpich::render::IconLibraryScreen({.view = IconLibraryView::GRID}, library, {}, true,
                                                            kAtlas, kRamp);
    ASSERT_EQ(layers.size(), 2u);
    const auto content = spritesOf(layers[1]);
    const auto heading = Glyphs("built-in", 48, 16, 8, kAtlas, kRamp);
    EXPECT_TRUE(drawn(content, heading));
    EXPECT_EQ(content.size(), heading.size() + 7) << "one page: no arrows";
    for (std::size_t slot = 0; slot < 7; ++slot) {
        const auto icon = named(content, "library-icon-" + std::to_string(slot));
        ASSERT_TRUE(icon.has_value()) << slot;
        EXPECT_EQ(icon->x, slot == 6 ? 12 : 12 + static_cast<int>(slot) * 24) << slot;
        EXPECT_EQ(icon->y, slot == 6 ? 64 : 40) << slot;
        EXPECT_EQ(icon->atlas, library.sheets[slot].id) << slot;
        EXPECT_EQ(icon->palette, kAtlas.palettes[kRamp].content) << slot;
    }
    const auto onCustom = spritesOf(kirpich::render::IconLibraryScreen(
        {.view = IconLibraryView::GRID, .library = IconLibraryChoice::CUSTOM}, library, keptSheets(3), true, kAtlas,
        kRamp)[1]);
    EXPECT_TRUE(drawn(onCustom, Glyphs("custom", 56, 16, 8, kAtlas, kRamp)));
    EXPECT_EQ(named(onCustom, "library-icon-2")->atlas, keptSheets(3)[2].id);
}

// The page that holds the cursor, its icons from the page's first slot; the arrow over them while a page lies
// above, and the one under them while one lies below.
TEST(IconLibrary, DrawsThePageThatHoldsTheCursorAndItsArrows) {
    const auto sheets = keptSheets(30);
    const auto page   = [&](std::size_t cursor) {
        return kirpich::render::IconLibraryScreen(
            {.view = IconLibraryView::GRID, .library = IconLibraryChoice::CUSTOM, .cursor = cursor}, {}, sheets, true,
            kAtlas, kRamp);
    };
    const auto first = spritesOf(page(5)[1]);
    EXPECT_EQ(named(first, "library-icon-23")->atlas, sheets[23].id);
    const auto down = kirpich::render::Arrow("library-page-down", 76, 132, kirpich::render::ArrowDirection::DOWN, 30,
                                             kAtlas, kRamp);
    const auto up = kirpich::render::Arrow("library-page-up", 76, 28, kirpich::render::ArrowDirection::UP, 30, kAtlas,
                                           kRamp);
    EXPECT_TRUE(drawn(first, down));
    EXPECT_FALSE(named(first, "library-page-up").has_value());

    const auto second = spritesOf(page(26)[1]);
    for (std::size_t slot = 0; slot < 6; ++slot) {
        const auto icon = named(second, "library-icon-" + std::to_string(slot));
        ASSERT_TRUE(icon.has_value()) << slot;
        EXPECT_EQ(icon->atlas, sheets[24 + slot].id) << slot;
        EXPECT_EQ(icon->x, 12 + static_cast<int>(slot) * 24) << slot;
        EXPECT_EQ(icon->y, 40) << slot;
    }
    EXPECT_FALSE(named(second, "library-icon-6").has_value());
    EXPECT_TRUE(drawn(second, up));
    EXPECT_FALSE(named(second, "library-page-down").has_value());
    EXPECT_EQ(named(second, "library-page-up")->z, 30);
}

TEST(IconLibrary, BracketsTheCursorsIconWhileItBlinksOn) {
    const auto library = libraryOf(2);
    const auto ink     = kirpich::render::shadesOf(kAtlas, kRamp)[0];
    const IconLibraryState ui{.view = IconLibraryView::GRID, .cursor = 1};
    expectRegions(kirpich::render::IconLibraryScreen(ui, library, {}, true, kAtlas, kRamp)[1].regions,
                  kirpich::render::SelectionCorners("library-cursor", 34, 38, 20, 20, ink));
    EXPECT_TRUE(kirpich::render::IconLibraryScreen(ui, library, {}, false, kAtlas, kRamp)[1].regions.empty());
    EXPECT_TRUE(kirpich::render::IconLibraryScreen({.view = IconLibraryView::GRID}, {}, {}, true, kAtlas, kRamp)[1]
                    .regions.empty())
        << "an empty set has nothing to bracket";
    // On a later page, around its slot there.
    expectRegions(kirpich::render::IconLibraryScreen({.view = IconLibraryView::GRID,
                                                      .library = IconLibraryChoice::CUSTOM, .cursor = 31},
                                                     library, keptSheets(32), true, kAtlas, kRamp)[1]
                      .regions,
                  kirpich::render::SelectionCorners("library-cursor", 34, 62, 20, 20, ink));
}

// The shared arrow, while the mouse is here, on either screen.
TEST(IconLibrary, DrawsTheBackArrowForTheMouse) {
    const auto library = libraryOf(2);
    const auto arrow   = [&](const IconLibraryState& ui) {
        const auto layers = kirpich::render::IconLibraryScreen(ui, library, {}, true, kAtlas, kRamp);
        return named(spritesOf(layers[1]), "back-button").has_value();
    };
    EXPECT_TRUE(arrow({.mouseHere = true}));
    EXPECT_TRUE(arrow({.view = IconLibraryView::GRID, .mouseHere = true}));
    EXPECT_FALSE(arrow({}));
    EXPECT_FALSE(arrow({.view = IconLibraryView::GRID}));
    EXPECT_FALSE(arrow({.view = IconLibraryView::GRID, .mouseHere = true, .question = IconLibraryQuestion::REPLACE}))
        << "the question has answers of its own";
}

TEST(IconLibrary, TheQuestionTakesTheGridsPlace) {
    const auto layers = kirpich::render::IconLibraryScreen(
        {.view = IconLibraryView::GRID, .question = IconLibraryQuestion::REPLACE, .answerYes = true}, libraryOf(2), {},
        true, kAtlas, kRamp);
    const auto want = kirpich::render::YesNoQuestion("expected", "icon library", "replace", "your icon", true, true,
                                                     kAtlas, kRamp);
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
    EXPECT_EQ(game.iconLibrary.view, IconLibraryView::GRID);
    dispatcher.tick(game, {});
    dispatcher.tick(game, confirm);
    EXPECT_EQ(player.saved.size(), 1u);
    EXPECT_EQ(game.flow.gameState, GameState::EDIT_PROFILE);
}

// ── The custom set ──────────────────────────────────────────────────────────────────────────────

TEST(IconLibrary, TakesAKeptIcon) {
    Player      player{2, 3};
    const auto  w    = player.wiring();
    GameContext game = opened(w);
    frame(game, w, {Action::MenuDown});
    frame(game, w, {Action::Confirm});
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
    GameContext game = onGrid(w, 1);
    frame(game, w, {Action::Confirm});
    EXPECT_EQ(game.iconLibrary.question, IconLibraryQuestion::NONE);
    EXPECT_EQ(player.profile.icon, player.icons[1]);
    expectBackAtTheMenu(game);
}

// The icon editor's import answered `icon library`: the custom grid, its cursor on the icon, wherever it is.
TEST(IconLibrary, OpensTheCustomGridOnAnIcon) {
    Player      player{2, 30};
    const auto  w = player.wiring();
    GameContext game;
    game.iconLibrary.question = IconLibraryQuestion::DELETE_ICON;
    sys::openCustomIconsAt(game, w, player.kept.icons[27]);
    EXPECT_EQ(game.flow.gameState, GameState::ICON_LIBRARY);
    EXPECT_EQ(game.iconLibrary,
              asOpened(IconLibraryState{.view = IconLibraryView::GRID, .library = IconLibraryChoice::CUSTOM, .cursor = 27}));
    EXPECT_EQ(game.audioCues.square, SquareSfxId::CHANGE_SCREEN);
    EXPECT_TRUE(game.screens.cursorVisible);

    sys::openCustomIconsAt(game, w, kDrawn);
    EXPECT_EQ(game.iconLibrary.cursor, 0u) << "an icon the set does not hold: its first";
    frame(game, w, {Action::Back});
    expectOnTheSets(game, IconLibraryChoice::CUSTOM);
}

// ── Deleting a kept icon ────────────────────────────────────────────────────────────────────────

namespace {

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
    GameContext       game   = onGrid(w, 1, IconLibraryChoice::CUSTOM);
    const IconLibraryState onIt =
        asOpened(IconLibraryState{.view = IconLibraryView::GRID, .library = IconLibraryChoice::CUSTOM, .cursor = 1});

    for (const Action no : {Action::Confirm, Action::Back}) {
        frame(game, w, {Action::Start});
        EXPECT_EQ(game.iconLibrary.question, IconLibraryQuestion::DELETE_ICON);
        EXPECT_FALSE(game.iconLibrary.answerYes) << "it opens on no";
        EXPECT_EQ(game.audioCues.square, SquareSfxId::CHANGE_SCREEN);
        frame(game, w, {no});
        EXPECT_EQ(game.iconLibrary, onIt) << "the grid, its cursor where it was";
        EXPECT_EQ(player.kept, before);
        EXPECT_TRUE(player.keptSaved.empty());
    }

    deleteAt(game, w);
    EXPECT_EQ(player.kept.icons, (std::vector<ProfileIcon>{before.icons[0], before.icons[2]}));
    ASSERT_EQ(player.keptSaved.size(), 1u);
    EXPECT_EQ(player.keptSaved[0], player.kept);
    EXPECT_EQ(game.iconLibrary, onIt) << "on the icon that closed up into its place";
    EXPECT_EQ(game.flow.gameState, GameState::ICON_LIBRARY);
    EXPECT_EQ(game.audioCues.square, SquareSfxId::CHANGE_SCREEN) << "the question's closing cue";
    EXPECT_TRUE(player.saved.empty()) << "the profile is not written";
}

TEST(IconLibrary, AfterTheLastIconGoesTheCursorMovesBack) {
    Player      player{2, 2};
    const auto  w    = player.wiring();
    GameContext game = onGrid(w, 1, IconLibraryChoice::CUSTOM);
    deleteAt(game, w);
    EXPECT_EQ(player.kept.icons.size(), 1u);
    EXPECT_EQ(game.iconLibrary.cursor, 0u) << "onto the last icon";

    deleteAt(game, w);
    EXPECT_TRUE(player.kept.icons.empty());
    EXPECT_EQ(game.iconLibrary.view, IconLibraryView::GRID) << "an empty grid";
    EXPECT_EQ(game.iconLibrary.cursor, 0u);
    EXPECT_EQ(player.keptSaved.size(), 2u);

    Player      paged{2, 25};
    const auto  pw   = paged.wiring();
    GameContext back = onGrid(pw, 24, IconLibraryChoice::CUSTOM);
    deleteAt(back, pw);
    EXPECT_EQ(back.iconLibrary.cursor, 23u) << "the second page's last icon gone: back onto the first page";
}

TEST(IconLibrary, DeletingAKeptIconLeavesTheProfilesIcon) {
    Player player{2, 3};
    player.has(player.kept.icons[1]);
    const PlayerProfile before = player.profile;
    const auto          w      = player.wiring();
    GameContext         game   = opened(w);
    frame(game, w, {Action::Confirm});
    ASSERT_EQ(game.iconLibrary.cursor, 1u);
    deleteAt(game, w);
    EXPECT_EQ(player.profile, before);
    EXPECT_TRUE(player.saved.empty());

    game.iconLibrary.library = IconLibraryChoice::BUILT_IN;
    game.iconLibrary.cursor  = 0;
    frame(game, w, {Action::Confirm});
    EXPECT_EQ(game.iconLibrary.question, IconLibraryQuestion::REPLACE) << "no set holds it now";
}

TEST(IconLibrary, OnlyStartOnAKeptIconDeletes) {
    Player      player{2, 3};
    const auto  w    = player.wiring();
    GameContext game = onGrid(w, 2, IconLibraryChoice::CUSTOM);
    frame(game, w, {Action::Confirm});
    EXPECT_EQ(player.profile.icon, player.kept.icons[2]) << "A takes a kept icon";
    EXPECT_EQ(player.kept.icons.size(), 3u);
    expectBackAtTheMenu(game);

    Player      none{2, 0};
    const auto  nw    = none.wiring();
    GameContext empty = onGrid(nw, 0, IconLibraryChoice::CUSTOM);
    frame(empty, nw, {Action::Start});
    EXPECT_EQ(empty.iconLibrary.question, IconLibraryQuestion::NONE) << "no icon to delete";
    EXPECT_EQ(empty.flow.gameState, GameState::ICON_LIBRARY);

    sys::PointerState click = over(0);
    click.clicked           = true;
    GameContext byMouse     = onGrid(w, 0, IconLibraryChoice::CUSTOM);
    frame(byMouse, w, {}, click);
    EXPECT_EQ(byMouse.iconLibrary.question, IconLibraryQuestion::NONE) << "the mouse picks";
    EXPECT_EQ(player.kept.icons.size(), 3u);
}

TEST(IconLibrary, TheDeleteQuestionTakesTheGridsPlace) {
    const auto layers = kirpich::render::IconLibraryScreen(
        {.view = IconLibraryView::GRID, .library = IconLibraryChoice::CUSTOM, .question = IconLibraryQuestion::DELETE_ICON},
        libraryOf(2), keptSheets(2), true, kAtlas, kRamp);
    const auto want = kirpich::render::YesNoQuestion("expected", "icon library", "delete icon?", "", false, true,
                                                     kAtlas, kRamp);
    ASSERT_EQ(layers.size(), 2u);
    const auto question = spritesOf(want);
    EXPECT_TRUE(drawn(spritesOf(layers[1]), {question.begin(), question.end()}));
    EXPECT_EQ(spritesOf(layers[1]).size(), question.size());
    EXPECT_TRUE(layers[1].regions.empty());
}
