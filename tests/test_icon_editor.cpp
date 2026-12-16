// The icon editor - behavioral tests over its logic (src/render/screens/icon_editor/icon_editor.h) and its
// picture (src/render/screens/icon_editor/screen.h).
//
// Device-free. The logic reaches the player's profile, palettes and canvas colors only through its wiring, so
// every case drives the handler with stand-ins that record what they were handed. The pictures are pure
// functions over the screen's state, so the atlas is a plain value with distinguishable handles.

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
#include <variant>
#include <vector>

#include <kirpich/action.h>
#include <kirpich/game_state.h>

#include "data/sfx.h"
#include "render/components/glyphs.h"
#include "render/components/selection_corners.h"
#include "render/components/yes_no_question.h"
#include "render/glyph_extras.h"
#include "render/palettes.h"
#include "render/screens/icon_editor/icon_editor.h"
#include "render/screens/icon_editor/screen.h"
#include "render/screens/icon_editor/tool_icon.h"
#include "render/tile_atlas.h"
#include "retropp/input.h"
#include "state/custom_palettes.h"
#include "state/player_profile.h"
#include "state/settings.h"
#include "systems/game_context.h"
#include "systems/game_state_dispatcher.h"
#include "systems/settings_screen.h"  // kScreenBlinkFrames

namespace {

namespace sys = kirpich::systems;
using kirpich::Action;
using kirpich::CanvasCell;
using kirpich::EditProfileRow;
using kirpich::GameState;
using kirpich::IconEditorFocus;
using kirpich::IconEditorQuestion;
using kirpich::IconEditorState;
using kirpich::IconMenuRow;
using kirpich::IconTool;
using kirpich::PlayerProfile;
using kirpich::ProfileIcon;
using kirpich::SidebarItem;
using kirpich::SquareSfxId;
using kirpich::blankProfileIcon;
using kirpich::render::DimGlyphs;
using kirpich::render::Glyphs;
using kirpich::render::ShadeRamp;
using sys::GameContext;
using sys::IconEditorWiring;
using sys::PaletteChoice;
using sys::PointerState;

std::size_t at(int x, int y) { return static_cast<std::size_t>(y * 16 + x); }

// A face for an undrawn icon to open on: a light canvas with one dark pixel.
ProfileIcon face() {
    ProfileIcon icon = blankProfileIcon();
    icon[at(3, 3)]   = 1;
    return icon;
}

// What the editor works on, and everything it asked of the host.
struct Player {
    PlayerProfile              profile;
    kirpich::Settings          settings;
    kirpich::CustomPalettes    palettes;
    std::vector<PlayerProfile> saved;
    std::vector<ShadeRamp>     shown;

    IconEditorWiring wiring() {
        return {.profile       = &profile,
                .save          = [this](const PlayerProfile& p) { saved.push_back(p); },
                .unpaintedIcon = [] { return std::optional{face()}; },
                .settings      = &settings,
                .palettes      = &palettes,
                .applyPreview  = [this](const ShadeRamp& s) { shown.push_back(s); }};
    }
};

retropp::ActionSet actionSet(std::initializer_list<Action> as) {
    retropp::ActionSet s;
    for (const Action a : as) s.set(retropp::actionId(a), true);
    return s;
}

// One frame with `press` newly pressed, `hold` held from before, and the mouse as given.
void frame(GameContext& game, const IconEditorWiring& w, std::initializer_list<Action> press = {},
           std::initializer_list<Action> hold = {}, PointerState pointer = {}) {
    game.joypad.pressed = actionSet(press);
    game.joypad.held    = actionSet(press);
    for (const Action a : hold) game.joypad.held.set(retropp::actionId(a), true);
    game.joypad.pointer = pointer;
    game.audioCues      = {};
    sys::iconEditor(game, w);
}

void mouse(GameContext& game, const IconEditorWiring& w, PointerState pointer) {
    frame(game, w, {}, {}, pointer);
}

// The mouse over the middle of a canvas pixel.
PointerState over(int x, int y, bool held = false, bool clicked = false) {
    return {.cursor = {x * 8 + 4, 16 + y * 8 + 4}, .onScreen = true, .held = held, .clicked = clicked};
}

GameContext opened(const IconEditorWiring& w) {
    GameContext game;
    sys::openIconEditor(game, w);
    return game;
}

// The editor with the sidebar's cursor on `item`.
GameContext onSidebar(const IconEditorWiring& w, SidebarItem item) {
    GameContext game      = opened(w);
    game.iconEditor.focus = IconEditorFocus::SIDEBAR;
    game.iconEditor.item  = item;
    return game;
}

// The Start menu up with its cursor on `row`, over a canvas with one pixel drawn since the last save.
GameContext atMenu(const IconEditorWiring& w, IconMenuRow row, bool unsaved = true) {
    GameContext game = opened(w);
    if (unsaved) frame(game, w, {Action::Confirm});
    frame(game, w, {Action::Start});
    game.iconEditor.menuRow = row;
    return game;
}

int changedPixels(const ProfileIcon& a, const ProfileIcon& b) {
    int n = 0;
    for (std::size_t i = 0; i < a.size(); ++i) n += a[i] != b[i];
    return n;
}

}  // namespace

// ── Opening ─────────────────────────────────────────────────────────────────────────────────────

TEST(IconEditor, AnUndrawnIconOpensOnTheFace) {
    Player      player;
    GameContext game;
    game.iconEditor.shade    = 2;
    game.iconEditor.menuOpen = true;
    sys::openIconEditor(game, player.wiring());
    EXPECT_EQ(game.flow.gameState, GameState::ICON_EDITOR);
    EXPECT_EQ(game.iconEditor.canvas, face());
    EXPECT_FALSE(sys::iconUnsaved(game.iconEditor)) << "the face is not a change";
    EXPECT_EQ(game.iconEditor.shade, 0) << "opened afresh";
    EXPECT_FALSE(game.iconEditor.menuOpen);
    EXPECT_EQ(game.iconEditor.focus, IconEditorFocus::CANVAS);
    EXPECT_TRUE(game.screens.cursorVisible);
    EXPECT_EQ(game.flow.timer1, sys::kScreenBlinkFrames);
    EXPECT_EQ(game.audioCues.square, SquareSfxId::CHANGE_SCREEN);
}

TEST(IconEditor, ASavedIconOpensAsItIs) {
    Player player;
    player.profile.iconEdited      = true;
    player.profile.icon[at(15, 0)] = 2;
    EXPECT_EQ(opened(player.wiring()).iconEditor.canvas, player.profile.icon);
}

TEST(IconEditor, WithNoFaceTheCanvasIsBlank) {
    Player player;
    auto   w        = player.wiring();
    w.unpaintedIcon = [] { return std::optional<ProfileIcon>{}; };
    EXPECT_EQ(opened(w).iconEditor.canvas, blankProfileIcon());
    EXPECT_EQ(opened({}).iconEditor.canvas, blankProfileIcon()) << "nothing wired at all";
}

// The canvas opens in the player's own palette, handed over once.
TEST(IconEditor, TheCanvasOpensInThePlayersPalette) {
    Player player;
    player.settings.shadeRamp = 4;
    GameContext game          = opened(player.wiring());
    EXPECT_EQ(game.iconEditor.preview, (PaletteChoice{.value = 4}));
    ASSERT_EQ(player.shown.size(), 1u);
    EXPECT_EQ(player.shown[0].darkest, kirpich::render::kShadeRamps[4].darkest);
    EXPECT_EQ(player.shown[0].lightest, kirpich::render::kShadeRamps[4].lightest);
}

// A custom palette saved in no slot is on no stop of the walk, and is still what the canvas shows.
TEST(IconEditor, AnUnsavedCustomPaletteShowsAsItself) {
    Player player;
    player.settings.customPalette        = true;
    player.palettes.working.darkest.r    = 201;
    GameContext game                     = opened(player.wiring());
    EXPECT_EQ(game.iconEditor.preview, std::nullopt);
    ASSERT_EQ(player.shown.size(), 1u);
    EXPECT_EQ(player.shown[0], player.palettes.working);
}

// ── The canvas ──────────────────────────────────────────────────────────────────────────────────

TEST(IconEditor, ThePadMovesAPixelAndStopsAtEveryEdge) {
    struct Edge {
        Action     toward, away;
        CanvasCell corner, inside;
    };
    for (const Edge& e :
         {Edge{Action::MenuUp, Action::MenuDown, {0, 0}, {0, 1}},
          Edge{Action::MenuLeft, Action::MenuRight, {0, 0}, {1, 0}},
          Edge{Action::MenuDown, Action::MenuUp, {15, 15}, {15, 14}},
          Edge{Action::MenuRight, Action::MenuLeft, {15, 15}, {14, 15}}}) {
        GameContext game       = opened({});
        game.iconEditor.cursor = e.corner;
        frame(game, {}, {e.toward});
        EXPECT_EQ(game.iconEditor.cursor, e.corner);
        EXPECT_EQ(game.audioCues.square, SquareSfxId::NONE) << "an edge says nothing";
        frame(game, {}, {e.away});
        EXPECT_EQ(game.iconEditor.cursor, e.inside);
        EXPECT_EQ(game.audioCues.square, SquareSfxId::TINK);
    }
}

TEST(IconEditor, AHeldDirectionRepeats) {
    GameContext game = opened({});
    frame(game, {}, {Action::MenuRight});
    for (int i = 0; i < 22; ++i) frame(game, {}, {}, {Action::MenuRight});
    EXPECT_EQ(game.iconEditor.cursor.x, 1);
    frame(game, {}, {}, {Action::MenuRight});
    EXPECT_EQ(game.iconEditor.cursor.x, 2) << "after 23 frames";
    for (int i = 0; i < 9; ++i) frame(game, {}, {}, {Action::MenuRight});
    EXPECT_EQ(game.iconEditor.cursor.x, 3) << "and every 9 after that";
}

TEST(IconEditor, APaintsInTheCursorsShadeAndSaysNothing) {
    Player      player;
    const auto  w    = player.wiring();
    GameContext game = opened(w);
    frame(game, w, {Action::Back});
    frame(game, w, {Action::Back});
    frame(game, w, {Action::Confirm});
    EXPECT_EQ(game.iconEditor.canvas[at(0, 0)], 2);
    EXPECT_EQ(changedPixels(game.iconEditor.canvas, face()), 1);
    EXPECT_EQ(game.audioCues.square, SquareSfxId::NONE);
    EXPECT_FALSE(player.profile.iconEdited) << "nothing reaches the profile before it is saved";
    EXPECT_TRUE(player.saved.empty());
}

TEST(IconEditor, AHeldADrawsALine) {
    GameContext game = opened({});
    frame(game, {}, {Action::Confirm});
    for (int i = 0; i < 3; ++i) frame(game, {}, {Action::MenuRight}, {Action::Confirm});
    for (int x = 0; x < 4; ++x) EXPECT_EQ(game.iconEditor.canvas[at(x, 0)], 0) << x;
    frame(game, {});  // let go
    frame(game, {}, {Action::MenuRight});
    EXPECT_EQ(game.iconEditor.canvas[at(4, 0)], 3) << "the stroke ended with the button";
}

// A press and a direction on one frame both count: the cursor moves, and the press lands where it went.
TEST(IconEditor, APressWhileMovingIsNotLost) {
    GameContext game = opened({});
    frame(game, {}, {Action::MenuRight, Action::Confirm});
    EXPECT_EQ(game.iconEditor.canvas[at(1, 0)], 0);
    EXPECT_EQ(game.iconEditor.canvas[at(0, 0)], 3);
}

// The A that chose `user icon` is still down on the editor's first frames, and draws nothing.
TEST(IconEditor, AnAHeldFromBeforeDrawsNothing) {
    GameContext game = opened({});
    frame(game, {}, {Action::MenuRight}, {Action::Confirm});
    frame(game, {}, {Action::MenuDown}, {Action::Confirm});
    EXPECT_EQ(game.iconEditor.cursor, (CanvasCell{1, 1}));
    EXPECT_FALSE(sys::iconUnsaved(game.iconEditor));
}

TEST(IconEditor, BTurnsTheShadeAndMovingKeepsIt) {
    GameContext game = opened({});
    for (const int shade : {1, 2, 3, 0, 1}) {
        frame(game, {}, {Action::Back});
        EXPECT_EQ(game.iconEditor.shade, shade);
        EXPECT_EQ(game.audioCues.square, SquareSfxId::TINK);
    }
    frame(game, {}, {Action::MenuDown});
    EXPECT_EQ(game.iconEditor.shade, 1);
}

// ── The tools ───────────────────────────────────────────────────────────────────────────────────

TEST(IconEditor, EraseLaysDownTheLightestWhateverTheShade) {
    ProfileIcon icon = face();
    sys::applyIconTool(icon, IconTool::ERASE, {3, 3}, 0);
    EXPECT_EQ(icon, blankProfileIcon());
}

// A ring of dark pixels touching only at its corners holds the fill in; the pixels outside it are the same
// shade and stay as they are.
TEST(IconEditor, TheFillStopsAtCorners) {
    ProfileIcon icon = blankProfileIcon();
    for (const CanvasCell c : {CanvasCell{5, 3}, {4, 4}, {6, 4}, {3, 5}, {7, 5}, {4, 6}, {6, 6}, {5, 7}}) {
        icon[at(c.x, c.y)] = 0;
    }
    const ProfileIcon before = icon;
    sys::applyIconTool(icon, IconTool::FILL, {5, 5}, 1);
    for (const CanvasCell c : {CanvasCell{5, 5}, {5, 4}, {4, 5}, {6, 5}, {5, 6}}) {
        EXPECT_EQ(icon[at(c.x, c.y)], 1) << int{c.x} << "," << int{c.y};
    }
    EXPECT_EQ(changedPixels(icon, before), 5);
}

TEST(IconEditor, TheFillReachesEveryEdgeAndSkipsItsOwnShade) {
    ProfileIcon icon = blankProfileIcon();
    sys::applyIconTool(icon, IconTool::FILL, {8, 8}, 3);
    EXPECT_EQ(icon, blankProfileIcon()) << "already that shade";
    sys::applyIconTool(icon, IconTool::FILL, {8, 8}, 1);
    EXPECT_TRUE(std::all_of(icon.begin(), icon.end(), [](std::uint8_t s) { return s == 1; }));
}

// ── The sidebar ─────────────────────────────────────────────────────────────────────────────────

TEST(IconEditor, SelectGivesTheFocusAndSelectOrBGivesItBack) {
    for (const Action back : {Action::Select, Action::Back}) {
        GameContext game = opened({});
        frame(game, {}, {Action::Select});
        EXPECT_EQ(game.iconEditor.focus, IconEditorFocus::SIDEBAR);
        EXPECT_EQ(game.audioCues.square, SquareSfxId::TINK);
        frame(game, {}, {back});
        EXPECT_EQ(game.iconEditor.focus, IconEditorFocus::CANVAS);
        EXPECT_EQ(game.iconEditor.shade, 0) << "B is not the shade here";
    }
}

TEST(IconEditor, TheSidebarWalksItsItemsAndStops) {
    GameContext game = onSidebar({}, SidebarItem::PENCIL);
    frame(game, {}, {Action::MenuUp});
    EXPECT_EQ(game.iconEditor.item, SidebarItem::PENCIL);
    EXPECT_EQ(game.audioCues.square, SquareSfxId::NONE);
    for (const SidebarItem item :
         {SidebarItem::ERASE, SidebarItem::FILL, SidebarItem::PALETTE, SidebarItem::GRID}) {
        frame(game, {}, {Action::MenuDown});
        EXPECT_EQ(game.iconEditor.item, item);
        EXPECT_EQ(game.audioCues.square, SquareSfxId::TINK);
    }
    frame(game, {}, {Action::MenuDown});
    EXPECT_EQ(game.iconEditor.item, SidebarItem::GRID);
    EXPECT_EQ(game.iconEditor.cursor, CanvasCell{}) << "the canvas's cursor stays put";
}

TEST(IconEditor, APicksTheToolAndLeftAndRightDoNothingOnOne) {
    GameContext game = onSidebar({}, SidebarItem::ERASE);
    frame(game, {}, {Action::MenuRight});
    EXPECT_EQ(game.iconEditor.tool, IconTool::PENCIL);
    EXPECT_EQ(game.audioCues.square, SquareSfxId::NONE);
    frame(game, {}, {Action::Confirm});
    EXPECT_EQ(game.iconEditor.tool, IconTool::ERASE);
    EXPECT_EQ(game.audioCues.square, SquareSfxId::TINK);
    EXPECT_EQ(game.iconEditor.focus, IconEditorFocus::SIDEBAR);
}

// A shows the grid and A hides it. It is off on opening, changes nothing on the canvas, and the other items leave
// it alone.
TEST(IconEditor, TheGridTurnsOnAndOff) {
    GameContext game = onSidebar({}, SidebarItem::GRID);
    EXPECT_FALSE(game.iconEditor.grid);
    for (const bool on : {true, false, true}) {
        frame(game, {}, {Action::Confirm});
        EXPECT_EQ(game.iconEditor.grid, on);
        EXPECT_EQ(game.audioCues.square, SquareSfxId::TINK);
    }
    EXPECT_EQ(game.iconEditor.tool, IconTool::PENCIL);
    EXPECT_FALSE(sys::iconUnsaved(game.iconEditor));
    frame(game, {}, {Action::MenuRight});
    EXPECT_TRUE(game.iconEditor.grid);
    EXPECT_EQ(game.audioCues.square, SquareSfxId::NONE);
    sys::openIconEditor(game, {});
    EXPECT_FALSE(game.iconEditor.grid) << "opened afresh";
}

// Each step hands over the new stop's colors, and the settings never move.
TEST(IconEditor, ThePaletteStepsTheWalkAndLeavesTheSettingsAlone) {
    Player     player;
    const auto before         = player.settings;
    player.palettes.slots[6]  = {.present = true};
    player.palettes.slots[6].shades.darkest.g = 99;
    const auto  w             = player.wiring();
    GameContext game          = onSidebar(w, SidebarItem::PALETTE);
    player.shown.clear();

    frame(game, w, {Action::MenuLeft});
    EXPECT_EQ(game.iconEditor.preview, PaletteChoice{}) << "the first palette is an end stop";
    EXPECT_TRUE(player.shown.empty());
    EXPECT_EQ(game.audioCues.square, SquareSfxId::NONE);

    frame(game, w, {Action::Confirm});
    EXPECT_EQ(game.iconEditor.preview, (PaletteChoice{.value = 1}));
    ASSERT_EQ(player.shown.size(), 1u);
    EXPECT_EQ(player.shown[0].dark, kirpich::render::kShadeRamps[1].dark);

    game.iconEditor.preview = PaletteChoice{.value = 79};
    frame(game, w, {Action::MenuRight});
    EXPECT_EQ(game.iconEditor.preview, (PaletteChoice{.custom = true, .value = 7}));
    EXPECT_EQ(player.shown.back().darkest.g, 99);
    frame(game, w, {Action::MenuRight});
    EXPECT_EQ(game.iconEditor.preview, (PaletteChoice{.custom = true, .value = 7})) << "the last one";
    EXPECT_EQ(player.shown.size(), 2u);
    EXPECT_EQ(player.settings, before);
}

// ── The mouse ───────────────────────────────────────────────────────────────────────────────────

TEST(IconEditor, TheCursorFollowsTheMouseOnlyWhenItMoves) {
    GameContext game = opened({});
    mouse(game, {}, over(5, 9));
    EXPECT_EQ(game.iconEditor.cursor, (CanvasCell{5, 9}));
    EXPECT_EQ(game.audioCues.square, SquareSfxId::NONE);
    frame(game, {}, {Action::MenuRight}, {}, over(5, 9));
    EXPECT_EQ(game.iconEditor.cursor, (CanvasCell{6, 9})) << "a still mouse leaves the pad its cursor";
    mouse(game, {}, over(5, 9));
    EXPECT_EQ(game.iconEditor.cursor, (CanvasCell{6, 9}));
    mouse(game, {}, over(5, 8));
    EXPECT_EQ(game.iconEditor.cursor, (CanvasCell{5, 8}));
}

// The canvas's corners in viewport pixels, and the pixels just outside it.
TEST(IconEditor, TheMousesPixelIsTheCanvasPixelUnderIt) {
    struct Case {
        int                       x, y;
        std::optional<CanvasCell> cell;
    };
    for (const Case& c : {Case{0, 16, CanvasCell{0, 0}}, Case{7, 23, CanvasCell{0, 0}},
                          Case{8, 24, CanvasCell{1, 1}}, Case{127, 143, CanvasCell{15, 15}},
                          Case{0, 15, std::nullopt}, Case{128, 16, std::nullopt}}) {
        GameContext game = opened({});
        mouse(game, {}, {.cursor = {c.x, c.y}, .onScreen = true});
        EXPECT_EQ(game.iconEditor.pointerCell, c.cell) << c.x << "," << c.y;
    }
}

TEST(IconEditor, AClickPaintsAndTakesTheFocus) {
    GameContext game = onSidebar({}, SidebarItem::FILL);
    mouse(game, {}, over(2, 2, true, true));
    EXPECT_EQ(game.iconEditor.focus, IconEditorFocus::CANVAS);
    EXPECT_EQ(game.iconEditor.canvas[at(2, 2)], 0);
    EXPECT_EQ(changedPixels(game.iconEditor.canvas, game.iconEditor.saved), 1);
}

// A drag that jumps several pixels in a tick leaves no gap.
TEST(IconEditor, AFastDragDrawsAnUnbrokenLine) {
    GameContext game = opened({});
    mouse(game, {}, over(1, 1, true, true));
    mouse(game, {}, over(9, 5, true));
    const std::array<int, 9> rows{1, 2, 2, 3, 3, 4, 4, 5, 5};
    for (int x = 1; x <= 9; ++x) {
        EXPECT_EQ(game.iconEditor.canvas[at(x, rows[static_cast<std::size_t>(x - 1)])], 0) << x;
    }
    EXPECT_EQ(changedPixels(game.iconEditor.canvas, game.iconEditor.saved), 9);
    mouse(game, {}, over(9, 9));
    EXPECT_EQ(changedPixels(game.iconEditor.canvas, game.iconEditor.saved), 9) << "let go";
}

TEST(IconEditor, ADragFromOffTheCanvasDrawsNothing) {
    GameContext game = opened({});
    mouse(game, {}, {.cursor = {132, 130}, .onScreen = true, .held = true, .clicked = true});
    mouse(game, {}, over(15, 14, true));
    mouse(game, {}, over(12, 14, true));
    EXPECT_FALSE(sys::iconUnsaved(game.iconEditor));
}

// A stroke that leaves the canvas and comes back picks up where it comes in, with no line across between.
TEST(IconEditor, AStrokeThatLeavesAndReturnsIsNotJoined) {
    GameContext game = opened({});
    mouse(game, {}, over(15, 1, true, true));
    mouse(game, {}, {.cursor = {150, 130}, .onScreen = true, .held = true});
    mouse(game, {}, over(15, 12, true));
    EXPECT_EQ(changedPixels(game.iconEditor.canvas, game.iconEditor.saved), 2);
}

TEST(IconEditor, AClickOnTheSidebarIsAThere) {
    Player      player;
    const auto  w    = player.wiring();
    GameContext game = opened(w);
    const auto  clickAt = [&](int x, int y) {
        mouse(game, w, {.cursor = {x, y}, .onScreen = true, .held = true, .clicked = true});
    };
    clickAt(136, 64);  // the fill's top left corner
    EXPECT_EQ(game.iconEditor.tool, IconTool::FILL);
    EXPECT_EQ(game.iconEditor.item, SidebarItem::FILL);
    EXPECT_EQ(game.iconEditor.focus, IconEditorFocus::SIDEBAR);
    clickAt(151, 103);  // the palette's bottom right
    EXPECT_EQ(game.iconEditor.preview, (PaletteChoice{.value = 1}));
    EXPECT_EQ(game.iconEditor.tool, IconTool::FILL);
    clickAt(136, 124);  // the grid's top left
    EXPECT_TRUE(game.iconEditor.grid);
    EXPECT_EQ(game.iconEditor.item, SidebarItem::GRID);

    const IconEditorState before = game.iconEditor;
    for (const auto& [x, y] : {std::pair{135, 64}, {152, 64}, {140, 60}, {140, 104}, {140, 123}, {140, 140}, {60, 6}}) {
        clickAt(x, y);
        EXPECT_EQ(game.iconEditor, before) << x << "," << y;
    }
}

TEST(IconEditor, TheMouseOffThePictureDoesNothing) {
    GameContext game = opened({});
    mouse(game, {}, {.cursor = {60, 60}, .onScreen = false, .held = true, .clicked = true});
    EXPECT_EQ(game.iconEditor.cursor, CanvasCell{});
    EXPECT_FALSE(sys::iconUnsaved(game.iconEditor));
}

// ── The Start menu ──────────────────────────────────────────────────────────────────────────────

TEST(IconEditor, StartOpensTheMenuFromEitherSideAndBClosesIt) {
    for (const IconEditorFocus focus : {IconEditorFocus::CANVAS, IconEditorFocus::SIDEBAR}) {
        GameContext game      = opened({});
        game.iconEditor.focus = focus;
        frame(game, {}, {Action::Start});
        EXPECT_TRUE(game.iconEditor.menuOpen);
        EXPECT_EQ(game.iconEditor.menuRow, IconMenuRow::SAVE);
        EXPECT_EQ(game.audioCues.square, SquareSfxId::CHANGE_SCREEN);
        frame(game, {}, {Action::Back});
        EXPECT_FALSE(game.iconEditor.menuOpen);
        EXPECT_EQ(game.iconEditor.focus, focus);
        EXPECT_EQ(game.flow.gameState, GameState::ICON_EDITOR);
        EXPECT_EQ(game.iconEditor.shade, 0);
    }
}

TEST(IconEditor, TheMenuWalksThreeRowsAndStops) {
    GameContext game = atMenu({}, IconMenuRow::SAVE);
    frame(game, {}, {Action::MenuUp});
    EXPECT_EQ(game.iconEditor.menuRow, IconMenuRow::SAVE);
    EXPECT_EQ(game.audioCues.square, SquareSfxId::NONE);
    for (const IconMenuRow row : {IconMenuRow::REVERT, IconMenuRow::EXIT, IconMenuRow::EXIT}) {
        frame(game, {}, {Action::MenuDown});
        EXPECT_EQ(game.iconEditor.menuRow, row);
    }
    EXPECT_EQ(game.audioCues.square, SquareSfxId::NONE);
}

// Nothing is drawn on from inside the menu, by the pad or the mouse.
TEST(IconEditor, TheMenuTakesTheFrame) {
    GameContext       game   = atMenu({}, IconMenuRow::SAVE, false);
    const ProfileIcon before = game.iconEditor.canvas;
    frame(game, {}, {Action::Select}, {}, over(4, 4, true, true));
    EXPECT_EQ(game.iconEditor.canvas, before);
    EXPECT_EQ(game.iconEditor.cursor, CanvasCell{});
    EXPECT_EQ(game.iconEditor.focus, IconEditorFocus::CANVAS);
}

TEST(IconEditor, SaveMakesTheCanvasTheIconAndStays) {
    Player      player;
    const auto  w    = player.wiring();
    GameContext game = atMenu(w, IconMenuRow::SAVE);
    frame(game, w, {Action::Confirm});
    EXPECT_TRUE(player.profile.iconEdited);
    EXPECT_EQ(player.profile.icon, game.iconEditor.canvas);
    ASSERT_EQ(player.saved.size(), 1u);
    EXPECT_EQ(player.saved[0], player.profile);
    EXPECT_TRUE(game.iconEditor.menuOpen);
    EXPECT_FALSE(sys::iconUnsaved(game.iconEditor));
    EXPECT_EQ(game.audioCues.square, SquareSfxId::TINK);
}

TEST(IconEditor, WithNothingUnsavedSaveAndRevertDoNothing) {
    for (const IconMenuRow row : {IconMenuRow::SAVE, IconMenuRow::REVERT}) {
        Player      player;
        const auto  w    = player.wiring();
        GameContext game = atMenu(w, row, false);
        frame(game, w, {Action::Confirm});
        EXPECT_TRUE(player.saved.empty()) << "the face is never made the player's icon by looking at it";
        EXPECT_FALSE(player.profile.iconEdited);
        EXPECT_EQ(game.iconEditor.question, IconEditorQuestion::NONE);
        EXPECT_EQ(game.audioCues.square, SquareSfxId::NONE);
        EXPECT_FALSE(sys::iconMenuRowCanAct(row, game.iconEditor));
    }
}

TEST(IconEditor, RevertAsksAndYesPutsBackTheLastSave) {
    Player      player;
    const auto  w    = player.wiring();
    GameContext game = atMenu(w, IconMenuRow::SAVE);
    frame(game, w, {Action::Confirm});  // save one pixel
    const ProfileIcon saved = game.iconEditor.canvas;
    frame(game, w, {Action::Back});
    frame(game, w, {Action::MenuRight});
    frame(game, w, {Action::Confirm});  // and draw another
    frame(game, w, {Action::Start});
    frame(game, w, {Action::MenuDown});
    const ProfileIcon drawn = game.iconEditor.canvas;
    ASSERT_NE(drawn, saved);

    for (const Action no : {Action::Confirm, Action::Back}) {
        frame(game, w, {Action::Confirm});
        EXPECT_EQ(game.iconEditor.question, IconEditorQuestion::REVERT);
        EXPECT_FALSE(game.iconEditor.answerYes);
        frame(game, w, {no});
        EXPECT_EQ(game.iconEditor.question, IconEditorQuestion::NONE);
        EXPECT_EQ(game.iconEditor.canvas, drawn);
    }
    frame(game, w, {Action::Confirm});
    frame(game, w, {Action::MenuRight});
    frame(game, w, {Action::Confirm});
    EXPECT_EQ(game.iconEditor.canvas, saved);
    EXPECT_TRUE(game.iconEditor.menuOpen);
    EXPECT_EQ(game.flow.gameState, GameState::ICON_EDITOR);
    EXPECT_EQ(player.saved.size(), 1u) << "a revert writes nothing";
}

TEST(IconEditor, ExitLeavesAtOnceWithNothingUnsaved) {
    Player      player;
    const auto  w    = player.wiring();
    GameContext game = atMenu(w, IconMenuRow::EXIT, false);
    frame(game, w, {Action::Confirm});
    EXPECT_EQ(game.flow.gameState, GameState::EDIT_PROFILE);
    EXPECT_EQ(game.profileScreen.editRow, EditProfileRow::USER_ICON);
    EXPECT_EQ(game.audioCues.square, SquareSfxId::CHANGE_SCREEN);
    EXPECT_TRUE(player.saved.empty());
    EXPECT_FALSE(player.profile.iconEdited);
}

TEST(IconEditor, ExitAsksFirstWhileTheCanvasIsNotSaved) {
    Player      player;
    const auto  w    = player.wiring();
    GameContext game = atMenu(w, IconMenuRow::EXIT);
    frame(game, w, {Action::Confirm});
    EXPECT_EQ(game.iconEditor.question, IconEditorQuestion::EXIT);
    frame(game, w, {Action::Confirm});  // no
    EXPECT_EQ(game.flow.gameState, GameState::ICON_EDITOR);
    EXPECT_TRUE(game.iconEditor.menuOpen);
    EXPECT_TRUE(sys::iconUnsaved(game.iconEditor)) << "nothing is lost by saying no";

    frame(game, w, {Action::Start});
    frame(game, w, {Action::MenuRight});
    frame(game, w, {Action::Start});
    EXPECT_EQ(game.flow.gameState, GameState::EDIT_PROFILE);
    EXPECT_EQ(game.profileScreen.editRow, EditProfileRow::USER_ICON);
    EXPECT_TRUE(player.saved.empty());
    EXPECT_EQ(player.profile, PlayerProfile{}) << "the drawing is discarded";
}

TEST(IconEditor, TheInstallerFillsTheSlot) {
    Player                   player;
    const auto               w = player.wiring();
    sys::GameStateDispatcher dispatcher;
    sys::installIconEditor(dispatcher, w);
    GameContext game = opened(w);
    dispatcher.tick(game, {}, {}, over(7, 7, true, true));
    EXPECT_EQ(game.iconEditor.canvas[at(7, 7)], 0);
}

// ── The picture ─────────────────────────────────────────────────────────────────────────────────

namespace {

constexpr std::uint8_t kRamp = 3;

kirpich::render::TileAtlas makeAtlas() {
    kirpich::render::TileAtlas atlas;
    atlas.font        = static_cast<retropp::AtlasId>(11);
    atlas.glyphExtras = static_cast<retropp::AtlasId>(55);
    atlas.solid       = static_cast<retropp::AtlasId>(66);
    atlas.preview     = static_cast<retropp::PaletteId>(9000);
    atlas.previewShades = kirpich::render::kShadeRamps[8];
    atlas.palettes[kRamp].fontSprite    = static_cast<retropp::PaletteId>(4003);
    atlas.palettes[kRamp].fontSpriteDim = static_cast<retropp::PaletteId>(7003);
    return atlas;
}

const kirpich::render::TileAtlas kAtlas = makeAtlas();

kirpich::render::Layers screenOf(const IconEditorState& ui, bool blinkOn = true) {
    return kirpich::render::IconEditorScreen(ui, blinkOn, kAtlas, kRamp);
}

std::vector<retropp::Sprite> spritesOf(const retropp::DrawLayer& layer) {
    const auto sprites = std::get<retropp::SpriteContent>(layer.content).sprites;
    return {sprites.begin(), sprites.end()};
}

bool drawn(std::span<const retropp::Sprite> content, const kirpich::render::Sprites& expected) {
    return !expected.empty() &&
           std::all_of(expected.begin(), expected.end(), [&](const retropp::Sprite& want) {
               return std::any_of(content.begin(), content.end(), [&](const retropp::Sprite& got) {
                   return got.key.value == want.key.value && got.tile == want.tile &&
                          got.atlas == want.atlas && got.palette == want.palette && got.x == want.x &&
                          got.y == want.y;
               });
           });
}

// The regions of the cursor that is showing: all but the colored parts of the sidebar's icons.
std::vector<retropp::Region> cursorOf(const kirpich::render::Layers& layers) {
    std::vector<retropp::Region> out = layers[2].regions;
    std::erase_if(out, [](const retropp::Region& r) {
        const std::string_view key{r.key.value};
        return key.starts_with("icon-dot-") || key.starts_with("icon-paint-");
    });
    return out;
}

const retropp::Region* regionNamed(const std::vector<retropp::Region>& regions, std::string_view key) {
    for (const retropp::Region& r : regions) {
        if (r.key.value == key) return &r;
    }
    return nullptr;
}

}  // namespace

TEST(IconEditor, OnlyItsStateDrawsThroughIt) {
    for (std::size_t i = 0; i < sys::kGameStateCount; ++i) {
        const auto state = static_cast<GameState>(i);
        EXPECT_EQ(kirpich::render::iconEditorShown(state), state == GameState::ICON_EDITOR) << i;
    }
}

TEST(IconEditor, TheCanvasIsAFlatTileAPixelInItsOwnPalette) {
    IconEditorState ui;
    ui.canvas[at(0, 0)]   = 0;
    ui.canvas[at(15, 1)]  = 2;
    const auto  layers    = screenOf(ui);
    ASSERT_EQ(layers.size(), 3u);
    const auto& canvas = layers[1];
    const auto& tiles  = std::get<retropp::TileContent>(canvas.content);
    EXPECT_EQ(tiles.widthInTiles, 16);
    ASSERT_EQ(tiles.cells.size(), 256u);
    EXPECT_EQ(canvas.scroll.y, -16) << "under the heading";
    EXPECT_EQ(canvas.scroll.x, 0);
    for (std::size_t i = 0; i < 256; ++i) {
        EXPECT_EQ(tiles.cells[i].tile, ui.canvas[i]) << i;
        EXPECT_EQ(tiles.cells[i].atlas, kAtlas.solid);
        EXPECT_EQ(tiles.cells[i].palette, kAtlas.preview);
    }
    EXPECT_LT(canvas.z, layers[2].z);
}

// The outer ring is the shade the cursor carries and the inner one the palette's far end.
TEST(IconEditor, TheCursorCarriesItsShade) {
    const ShadeRamp&                    ramp = kAtlas.previewShades;
    const std::array<retropp::Rgba8, 4> outer{ramp.darkest, ramp.dark, ramp.light, ramp.lightest};
    const std::array<retropp::Rgba8, 4> inner{ramp.lightest, ramp.lightest, ramp.darkest, ramp.darkest};
    for (std::uint8_t shade = 0; shade < 4; ++shade) {
        const auto regions = cursorOf(screenOf({.cursor = {2, 3}, .shade = shade}));
        ASSERT_EQ(regions.size(), 8u);
        const auto* top   = regionNamed(regions, "icon-cursor-outer-t");
        const auto* under = regionNamed(regions, "icon-cursor-inner-t");
        ASSERT_NE(top, nullptr);
        ASSERT_NE(under, nullptr);
        EXPECT_EQ(top->effects[0].fill, outer[shade]) << int{shade};
        EXPECT_EQ(under->effects[0].fill, inner[shade]) << int{shade};
    }
}

TEST(IconEditor, OneCursorShowsAndItIsTheFocuss) {
    EXPECT_TRUE(cursorOf(screenOf({}, false)).empty());
    const IconEditorState onFill{.focus = IconEditorFocus::SIDEBAR, .item = SidebarItem::FILL};
    EXPECT_TRUE(cursorOf(screenOf(onFill, false)).empty());

    const auto regions = cursorOf(screenOf(onFill));
    const auto corners = kirpich::render::SelectionCorners(
        "icon-marker", 134, 62, 20, 20, kirpich::render::shadesOf(kAtlas, kRamp)[0]);
    ASSERT_EQ(regions.size(), corners.size());
    for (std::size_t i = 0; i < corners.size(); ++i) {
        EXPECT_EQ(regions[i].key.value, corners[i].key.value);
        EXPECT_EQ(regions[i].effects[0].fill, corners[i].effects[0].fill);
    }
}

TEST(IconEditor, TheToolInUseIsInInkAndTheOthersDim) {
    for (const IconTool tool : {IconTool::PENCIL, IconTool::ERASE, IconTool::FILL}) {
        const bool grid = tool == IconTool::ERASE;
        const auto content = spritesOf(
            screenOf({.tool = tool, .preview = PaletteChoice{.value = 11}, .grid = grid})[2]);
        for (std::size_t i = 0; i < kirpich::kSidebarItemCount; ++i) {
            const auto item = static_cast<SidebarItem>(i);
            const bool ink  = item == SidebarItem::GRID ? grid
                                                        : item == SidebarItem::PALETTE ||
                                                             i == static_cast<std::size_t>(tool);
            const int  y    = item == SidebarItem::GRID ? 124 : 16 + 24 * static_cast<int>(i);
            EXPECT_TRUE(drawn(content, kirpich::render::ToolIcon(item, ink, 136, y, kAtlas, kRamp)))
                << i;
        }
        EXPECT_TRUE(drawn(content, Glyphs("12", 136, 112, 8, kAtlas, kRamp))) << "the palette's number";
    }
}

// The grid is a layer of its own between the canvas and everything over it: one tile a pixel of the icon, inked in
// the end of the canvas's palette far from that pixel's shade.
TEST(IconEditor, TheGridRulesEveryPixelInAContrastingShade) {
    IconEditorState ui;
    for (std::size_t i = 0; i < 4; ++i) ui.canvas[i] = static_cast<std::uint8_t>(i);
    EXPECT_EQ(screenOf(ui).size(), 3u) << "nothing while it is off";
    ui.grid           = true;
    const auto layers = screenOf(ui);
    ASSERT_EQ(layers.size(), 4u);
    const auto& grid  = layers[3];
    const auto& tiles = std::get<retropp::TileContent>(grid.content);
    EXPECT_GT(grid.z, layers[1].z);
    EXPECT_LT(grid.z, layers[2].z);
    EXPECT_EQ(grid.scroll.y, layers[1].scroll.y) << "over the canvas, pixel for pixel";
    EXPECT_LT(grid.alpha, 1.0f);
    ASSERT_EQ(tiles.cells.size(), 256u);
    const int first = static_cast<int>(kAtlas.preview);
    const std::array<int, 4> ink{first + 3, first + 3, first, first};
    for (std::size_t i = 0; i < 256; ++i) {
        EXPECT_EQ(tiles.cells[i].atlas, kAtlas.glyphExtras);
        EXPECT_EQ(tiles.cells[i].tile, kirpich::render::kGridTileCell);
        EXPECT_EQ(static_cast<int>(tiles.cells[i].palette), ink[ui.canvas[i]]) << i;
    }
}

// Four of the palette icon's dots are the canvas's palette, darkest to lightest, whichever side has the focus
// and whether or not the cursor is blinked on.
TEST(IconEditor, ThePaletteIconsDotsAreTheCanvassColors) {
    const ShadeRamp&                    ramp = kAtlas.previewShades;
    const std::array<retropp::Rgba8, 4> shades{ramp.darkest, ramp.dark, ramp.light, ramp.lightest};
    const std::array<retropp::Point, 4> corners{{{139, 94}, {141, 91}, {145, 91}, {147, 95}}};
    for (const IconEditorFocus focus : {IconEditorFocus::CANVAS, IconEditorFocus::SIDEBAR}) {
        for (const bool blinkOn : {true, false}) {
            const auto regions = screenOf({.focus = focus}, blinkOn)[2].regions;
            for (std::size_t i = 0; i < shades.size(); ++i) {
                const auto* dot = regionNamed(regions, "icon-dot-" + std::to_string(i));
                ASSERT_NE(dot, nullptr) << i;
                EXPECT_EQ(dot->effects[0].fill, shades[i]) << i;
                EXPECT_EQ(dot->shape.points[0].x, corners[i].x) << i;
                EXPECT_EQ(dot->shape.points[0].y, corners[i].y) << i;
            }
        }
    }
}

// The pencil's tip and the bucket's paint are the shade a press would lay down, in the canvas's palette, whichever
// tool is in use.
TEST(IconEditor, ThePencilsTipAndThePaintAreTheShadeInHand) {
    const ShadeRamp&                    ramp = kAtlas.previewShades;
    const std::array<retropp::Rgba8, 4> shades{ramp.darkest, ramp.dark, ramp.light, ramp.lightest};
    for (const IconTool tool : {IconTool::PENCIL, IconTool::ERASE, IconTool::FILL}) {
        for (std::uint8_t shade = 0; shade < 4; ++shade) {
            const auto regions = screenOf({.shade = shade, .tool = tool}, false)[2].regions;
            for (int i = 0; i < 5; ++i) {
                const auto* paint = regionNamed(regions, "icon-paint-" + std::to_string(i));
                ASSERT_NE(paint, nullptr) << i;
                EXPECT_EQ(paint->effects[0].fill, shades[shade]) << i;
            }
            const auto* tip = regionNamed(regions, "icon-paint-0");
            EXPECT_EQ(tip->shape.points[0].x, 139);
            EXPECT_EQ(tip->shape.points[0].y, 27);
            const auto* pour = regionNamed(regions, "icon-paint-3");
            EXPECT_EQ(pour->shape.points[0].x, 148);
            EXPECT_EQ(pour->shape.points[0].y, 72);
        }
    }
}

// Every icon's four sprites name the four quarters of its own art.
TEST(IconEditor, EachToolIconIsItsOwnPicture) {
    const auto sheet = kirpich::render::glyphExtraSheet();
    const std::array arts{&kirpich::render::kPencilArt, &kirpich::render::kEraserArt,
                          &kirpich::render::kFillArt, &kirpich::render::kPaletteArt,
                          &kirpich::render::kGridArt};
    for (std::size_t i = 0; i < arts.size(); ++i) {
        const auto icon =
            kirpich::render::ToolIcon(static_cast<SidebarItem>(i), true, 0, 0, kAtlas, kRamp);
        ASSERT_EQ(icon.size(), 4u);
        for (const retropp::Sprite& quarter : icon) {
            for (int row = 0; row < 8; ++row) {
                for (int col = 0; col < 8; ++col) {
                    const char ink = (*arts[i])[static_cast<std::size_t>(quarter.y + row)]
                                               [static_cast<std::size_t>(quarter.x + col)];
                    const auto from = static_cast<std::size_t>(
                        row * kirpich::render::kGlyphExtraSheetWidth + quarter.tile * 8 + col);
                    ASSERT_EQ(sheet[from], ink == '#' ? 0 : 1) << i << " " << quarter.key.value;
                }
            }
        }
    }
}

TEST(IconEditor, TheHeadingCarriesAnAsteriskWhileUnsaved) {
    IconEditorState ui;
    const auto      star = Glyphs("*", 116, 4, 8, kAtlas, kRamp);
    EXPECT_TRUE(drawn(spritesOf(screenOf(ui)[2]), Glyphs("user icon", 44, 4, 8, kAtlas, kRamp)));
    EXPECT_FALSE(drawn(spritesOf(screenOf(ui)[2]), star));
    ui.canvas[0] = 0;
    EXPECT_TRUE(drawn(spritesOf(screenOf(ui)[2]), star));
}

TEST(IconEditor, TheMenuDimsWhatHasNothingToDo) {
    IconEditorState ui{.menuOpen = true, .menuRow = IconMenuRow::REVERT};
    auto            layers = screenOf(ui);
    ASSERT_EQ(layers.size(), 2u) << "the menu takes the screen";
    auto content = spritesOf(layers[1]);
    EXPECT_TRUE(drawn(content, Glyphs("user icon", 44, 16, 8, kAtlas, kRamp)));
    EXPECT_TRUE(drawn(content, DimGlyphs("save", 24, 32, 8, kAtlas, kRamp)));
    EXPECT_TRUE(drawn(content, DimGlyphs("revert", 24, 44, 8, kAtlas, kRamp)));
    EXPECT_TRUE(drawn(content, Glyphs("exit", 24, 56, 8, kAtlas, kRamp)));
    EXPECT_TRUE(drawn(content, Glyphs("-", 8, 44, 8, kAtlas, kRamp))) << "the cursor";
    EXPECT_FALSE(drawn(spritesOf(screenOf(ui, false)[1]), Glyphs("-", 8, 44, 8, kAtlas, kRamp)));

    ui.canvas[0] = 0;
    content      = spritesOf(screenOf(ui)[1]);
    EXPECT_TRUE(drawn(content, Glyphs("save", 24, 32, 8, kAtlas, kRamp)));
    EXPECT_TRUE(drawn(content, Glyphs("revert", 24, 44, 8, kAtlas, kRamp)));
    EXPECT_TRUE(drawn(content, Glyphs("*", 116, 16, 8, kAtlas, kRamp)));
}

// Each question is the shared one, titled with the row that raised it and asking about the same thing.
TEST(IconEditor, EachQuestionIsTitledWithItsRow) {
    struct Asked {
        IconEditorQuestion question;
        std::string_view   title;
    };
    for (const Asked& asked :
         {Asked{IconEditorQuestion::REVERT, "revert"}, Asked{IconEditorQuestion::EXIT, "exit"}}) {
        const auto layers =
            screenOf({.menuOpen = true, .question = asked.question, .answerYes = true});
        ASSERT_EQ(layers.size(), 2u);
        const auto content  = spritesOf(layers[1]);
        const auto expected = spritesOf(kirpich::render::YesNoQuestion(
            "expected", asked.title, "your icon is", "not saved", true, true, kAtlas, kRamp));
        EXPECT_EQ(content.size(), expected.size());
        EXPECT_TRUE(drawn(content, expected)) << asked.title;
    }
}
