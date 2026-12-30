// The icon editor - behavioral tests over its logic (src/render/screens/icon_editor/icon_editor.h) and its
// picture (src/render/screens/icon_editor/screen.h).
//
// Device-free. The logic reaches the player's profile, kept icons, palettes and canvas colors only through its
// wiring, so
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
#include <utility>
#include <variant>
#include <vector>

#include <kirpich/action.h>
#include <kirpich/game_state.h>

#include "data/sfx.h"
#include "render/components/glyphs.h"
#include "render/components/selection_corners.h"
#include "render/components/yes_no_question.h"
#include "render/solid_cells.h"  // kCheckerGrey
#include "render/glyph_extras.h"
#include "render/palettes.h"
#include "render/screens/icon_editor/icon_editor.h"
#include "render/screens/icon_editor/screen.h"
#include "render/screens/icon_editor/tool_icon.h"
#include "render/tile_atlas.h"
#include "retropp/input.h"
#include "state/custom_icons.h"
#include "state/custom_palettes.h"
#include "state/player_profile.h"
#include "state/settings.h"
#include "systems/game_context.h"
#include "systems/game_state_dispatcher.h"
#include "systems/settings_screen.h"  // kScreenBlinkFrames
#include "systems/yes_no_question.h"  // stackedAnswerAt
#include "state/platform.h"

namespace {

namespace sys = kirpich::systems;
using kirpich::Action;
using kirpich::CanvasCell;
using kirpich::CustomIcons;
using kirpich::EditProfileRow;
using kirpich::GameState;
using kirpich::IconEditorFocus;
using kirpich::IconEditorQuestion;
using kirpich::IconEditorState;
using kirpich::IconFileState;
using kirpich::IconMenuPage;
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
using sys::IconFileAnswer;
using sys::IconFileKind;
using sys::IconFileOutcome;
using sys::IconFileRequest;
using sys::PaletteChoice;
using sys::PointerState;

std::size_t at(int x, int y) { return static_cast<std::size_t>(y * 16 + x); }

// A face for an undrawn icon to open on: a light canvas with one dark pixel.
ProfileIcon face() {
    ProfileIcon icon{};
    icon.fill(kirpich::kLightestShade);
    icon[at(3, 3)] = 1;
    return icon;
}

// What the editor works on, and everything it asked of the host.
// One who has closed the controls page before, so the editor opens on its canvas.
struct Player {
    PlayerProfile              profile{.iconHelpSeen = true};
    kirpich::Settings          settings;
    kirpich::CustomPalettes    palettes;
    CustomIcons                kept;
    std::vector<PlayerProfile> saved;
    std::vector<ShadeRamp>     shown;
    std::vector<CustomIcons>   keptSaved;

    // The file rows' dialogs: what each asked for, the answer the next poll hands over once, and how many polls
    // there were.
    std::vector<IconFileRequest>  requests;
    std::optional<IconFileAnswer> answer;
    int                           polls = 0;

    // Every icon the custom grid was opened on.
    std::vector<ProfileIcon> openedAt;

    IconEditorWiring wiring() {
        return {.profile         = &profile,
                .save            = [this](const PlayerProfile& p) { saved.push_back(p); },
                .unpaintedIcon   = [] { return std::optional{face()}; },
                .settings        = &settings,
                .palettes        = &palettes,
                .applyPreview    = [this](const ShadeRamp& s) { shown.push_back(s); },
                .customIcons     = &kept,
                .saveCustomIcons = [this](const CustomIcons& c) { keptSaved.push_back(c); },
                .openFile        = [this](const IconFileRequest& r) { requests.push_back(r); },
                .pollFile =
                    [this] {
                        ++polls;
                        return std::exchange(answer, std::nullopt);
                    },
                .openCustomIconsAt = [this](GameContext&, const ProfileIcon& icon) { openedAt.push_back(icon); }};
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
    // As the host hands it over: moved when it is somewhere it was not on the last frame.
    const PointerState last = game.joypad.pointer;
    pointer.moved           = pointer.onScreen && pointer.cursor != last.cursor;
    game.joypad.pointer     = pointer;
    game.audioCues          = {};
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
    EXPECT_EQ(game.iconEditor.canvas[at(4, 0)], kirpich::kTransparentPixel) << "the stroke ended with the button";
}

// A press and a direction on one frame both count: the cursor moves, and the press lands where it went.
TEST(IconEditor, APressWhileMovingIsNotLost) {
    GameContext game = opened({});
    frame(game, {}, {Action::MenuRight, Action::Confirm});
    EXPECT_EQ(game.iconEditor.canvas[at(1, 0)], 0);
    EXPECT_EQ(game.iconEditor.canvas[at(0, 0)], kirpich::kTransparentPixel);
}

// A canvas opened with nothing to start from is transparent all over, and transparent is laid down like a shade.
TEST(IconEditor, ABlankCanvasIsTransparentAndTransparentDraws) {
    GameContext game = opened({});
    EXPECT_EQ(game.iconEditor.canvas, blankProfileIcon());
    EXPECT_TRUE(std::all_of(game.iconEditor.canvas.begin(), game.iconEditor.canvas.end(),
                            [](std::uint8_t p) { return p == kirpich::kTransparentPixel; }));

    frame(game, {}, {Action::Confirm});
    frame(game, {});
    EXPECT_EQ(game.iconEditor.canvas[at(0, 0)], 0);
    for (int i = 0; i < 4; ++i) frame(game, {}, {Action::Back});
    ASSERT_EQ(game.iconEditor.shade, kirpich::kTransparentPixel);
    frame(game, {}, {Action::Confirm});
    EXPECT_EQ(game.iconEditor.canvas[at(0, 0)], kirpich::kTransparentPixel) << "erased back to transparent";
}

// The A that chose `icon editor` is still down on the editor's first frames, and draws nothing.
TEST(IconEditor, AnAHeldFromBeforeDrawsNothing) {
    GameContext game = opened({});
    frame(game, {}, {Action::MenuRight}, {Action::Confirm});
    frame(game, {}, {Action::MenuDown}, {Action::Confirm});
    EXPECT_EQ(game.iconEditor.cursor, (CanvasCell{1, 1}));
    EXPECT_FALSE(sys::iconUnsaved(game.iconEditor));
}

// The lightest gives way to transparent, and transparent to the darkest.
TEST(IconEditor, BTurnsTheShadeAndMovingKeepsIt) {
    GameContext game = opened({});
    for (const int shade : {1, 2, 3, 4, 0, 1}) {
        frame(game, {}, {Action::Back});
        EXPECT_EQ(game.iconEditor.shade, shade);
        EXPECT_EQ(game.audioCues.square, SquareSfxId::TINK);
    }
    frame(game, {}, {Action::MenuDown});
    EXPECT_EQ(game.iconEditor.shade, 1);
}

// ── The tools ───────────────────────────────────────────────────────────────────────────────────

// The eyedropper reads the canvas into the cursor and leaves the canvas alone, so it is no step of the history;
// held, it reads every pixel it crosses.
TEST(IconEditor, TheEyedropperPicksUpAShade) {
    Player      player;
    const auto  w          = player.wiring();
    GameContext game       = opened(w);
    game.iconEditor.tool   = IconTool::DROPPER;
    game.iconEditor.cursor = {2, 3};
    frame(game, w, {Action::Confirm});
    EXPECT_EQ(game.iconEditor.shade, 3);
    frame(game, w, {Action::MenuRight}, {Action::Confirm});
    EXPECT_EQ(game.iconEditor.shade, 1) << "the face's one dark pixel";
    EXPECT_EQ(game.iconEditor.canvas, face());
    EXPECT_TRUE(game.iconEditor.history.empty());
    EXPECT_EQ(game.iconEditor.tool, IconTool::DROPPER) << "still held, still reading";

    frame(game, w);
    EXPECT_EQ(game.iconEditor.tool, IconTool::PENCIL);
    game.iconEditor.cursor = {9, 9};
    frame(game, w, {Action::Confirm});
    EXPECT_EQ(game.iconEditor.canvas[at(9, 9)], 1) << "and the pencil draws in it";
}

// The tool the dropper was picked up from is the one it gives way to, by the pad or the mouse, and only once it has
// been used.
TEST(IconEditor, AUsedEyedropperGivesWayToTheLastTool) {
    GameContext game     = onSidebar({}, SidebarItem::DROPPER);
    game.iconEditor.tool = IconTool::FILL;
    frame(game, {}, {Action::Confirm});
    EXPECT_EQ(game.iconEditor.tool, IconTool::DROPPER);
    frame(game, {});
    frame(game, {}, {Action::MenuRight});
    frame(game, {}, {Action::Select});
    EXPECT_EQ(game.iconEditor.tool, IconTool::DROPPER) << "not used yet";
    game.iconEditor.item = SidebarItem::DROPPER;
    frame(game, {}, {Action::Confirm});  // picked up again while in hand
    frame(game, {});
    frame(game, {}, {Action::Confirm});
    frame(game, {});
    EXPECT_EQ(game.iconEditor.tool, IconTool::FILL);

    mouse(game, {}, {.cursor = {140, 45}, .onScreen = true, .held = true, .clicked = true});
    EXPECT_EQ(game.iconEditor.tool, IconTool::DROPPER);
    mouse(game, {}, over(3, 3));
    EXPECT_EQ(game.iconEditor.tool, IconTool::DROPPER);
    mouse(game, {}, over(3, 3, true, true));
    mouse(game, {}, over(3, 3));
    EXPECT_EQ(game.iconEditor.tool, IconTool::FILL);
    EXPECT_FALSE(sys::iconUnsaved(game.iconEditor)) << "the fill laid nothing down on the way back";
}

// A ring of dark pixels touching only at its corners holds the fill in; the pixels outside it are the same
// shade and stay as they are.
TEST(IconEditor, TheFillStopsAtCorners) {
    ProfileIcon icon = blankProfileIcon();
    for (const CanvasCell c : {CanvasCell{5, 3}, {4, 4}, {6, 4}, {3, 5}, {7, 5}, {4, 6}, {6, 6}, {5, 7}}) {
        icon[at(c.x, c.y)] = 0;
    }
    const ProfileIcon before = icon;
    std::uint8_t shade = 1;
    sys::applyIconTool(icon, IconTool::FILL, {5, 5}, shade);
    for (const CanvasCell c : {CanvasCell{5, 5}, {5, 4}, {4, 5}, {6, 5}, {5, 6}}) {
        EXPECT_EQ(icon[at(c.x, c.y)], 1) << int{c.x} << "," << int{c.y};
    }
    EXPECT_EQ(changedPixels(icon, before), 5);
}

TEST(IconEditor, TheFillReachesEveryEdgeAndSkipsItsOwnShade) {
    ProfileIcon icon = blankProfileIcon();
    std::uint8_t shade = kirpich::kTransparentPixel;
    sys::applyIconTool(icon, IconTool::FILL, {8, 8}, shade);
    EXPECT_EQ(icon, blankProfileIcon()) << "already transparent";
    shade = 1;
    sys::applyIconTool(icon, IconTool::FILL, {8, 8}, shade);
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
         {SidebarItem::DROPPER, SidebarItem::FILL, SidebarItem::PALETTE, SidebarItem::GRID}) {
        frame(game, {}, {Action::MenuDown});
        EXPECT_EQ(game.iconEditor.item, item);
        EXPECT_EQ(game.audioCues.square, SquareSfxId::TINK);
    }
    frame(game, {}, {Action::MenuDown});
    EXPECT_EQ(game.iconEditor.item, SidebarItem::GRID);
    EXPECT_EQ(game.iconEditor.cursor, CanvasCell{}) << "the canvas's cursor stays put";
}

TEST(IconEditor, APicksTheToolAndLeftAndRightDoNothingOnOne) {
    GameContext game = onSidebar({}, SidebarItem::DROPPER);
    frame(game, {}, {Action::MenuRight});
    EXPECT_EQ(game.iconEditor.tool, IconTool::PENCIL);
    EXPECT_EQ(game.audioCues.square, SquareSfxId::NONE);
    frame(game, {}, {Action::Confirm});
    EXPECT_EQ(game.iconEditor.tool, IconTool::DROPPER);
    EXPECT_EQ(game.audioCues.square, SquareSfxId::TINK);
    EXPECT_EQ(game.iconEditor.focus, IconEditorFocus::CANVAS) << "ready to use it";
    EXPECT_TRUE(game.screens.cursorVisible);
    frame(game, {}, {Action::MenuRight}, {Action::Confirm});
    EXPECT_FALSE(game.iconEditor.stroking) << "the A that picked it starts no stroke";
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
    EXPECT_EQ(game.iconEditor.preview, PaletteChoice{}) << "A does nothing on it";
    EXPECT_EQ(game.iconEditor.focus, IconEditorFocus::SIDEBAR);
    EXPECT_EQ(game.audioCues.square, SquareSfxId::NONE);
    EXPECT_TRUE(player.shown.empty());

    frame(game, w, {Action::MenuRight});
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

// While the DMG look draws its tint the canvas is the handheld's green and nothing steps it; the settings' own
// palette is untouched. The look without its tint holds nothing.
TEST(IconEditor, TheDmgTintHoldsThePalette) {
    Player player;
    player.settings.shadeRamp   = 4;
    player.settings.dmg.enabled = kirpich::DmgEnabled::ALL;
    const auto  before          = player.settings;
    const auto  w               = player.wiring();
    GameContext game            = onSidebar(w, SidebarItem::PALETTE);
    ASSERT_EQ(player.shown.size(), 1u);
    EXPECT_EQ(player.shown[0].lightest,
              kirpich::render::kShadeRamps[kirpich::render::kDmgGreenRampIndex].lightest);
    for (const Action press : {Action::MenuLeft, Action::MenuRight, Action::Confirm}) {
        frame(game, w, {press});
        EXPECT_EQ(game.audioCues.square, SquareSfxId::NONE);
    }
    mouse(game, w, {.cursor = {140, 92}, .onScreen = true, .held = true, .clicked = true});
    EXPECT_EQ(player.shown.size(), 1u);
    EXPECT_EQ(player.settings, before);

    player.settings.dmg.enabled     = kirpich::DmgEnabled::CUSTOM;
    player.settings.dmg.custom.tint = false;
    game                            = onSidebar(w, SidebarItem::PALETTE);
    EXPECT_EQ(game.iconEditor.preview, (PaletteChoice{.value = 4}));
    frame(game, w, {Action::MenuRight});
    EXPECT_EQ(game.iconEditor.preview, (PaletteChoice{.value = 5}));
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
    PointerState nudged = over(5, 9);
    ++nudged.cursor.x;
    mouse(game, {}, nudged);
    EXPECT_EQ(game.iconEditor.cursor, (CanvasCell{5, 9})) << "the smallest move takes it back";
}

// The cursor shows the moment the mouse moves, however far through its blink it was.
TEST(IconEditor, TheCursorShowsWhileTheMouseMoves) {
    GameContext game = opened({});
    for (int x = 0; x < 16; ++x) {
        game.screens.cursorVisible = false;
        game.flow.timer1           = 3;
        mouse(game, {}, over(x, 4));
        EXPECT_TRUE(game.screens.cursorVisible) << x;
        EXPECT_EQ(game.flow.timer1, sys::kScreenBlinkFrames);
    }
}

// A mouse resting on the canvas when the editor opens waits to be moved.
TEST(IconEditor, AMouseAlreadyThereWaitsToMove) {
    GameContext game;
    game.joypad.pointer = over(9, 9);
    sys::openIconEditor(game, {});
    mouse(game, {}, over(9, 9));
    EXPECT_EQ(game.iconEditor.cursor, CanvasCell{});
    mouse(game, {}, over(9, 10));
    EXPECT_EQ(game.iconEditor.cursor, (CanvasCell{9, 10}));
}

// Moving onto a sidebar item takes the focus there and moving back out of the sidebar returns it, with no click.
TEST(IconEditor, TheFocusFollowsTheMouse) {
    GameContext game = opened({});
    mouse(game, {}, over(3, 3));
    mouse(game, {}, {.cursor = {140, 70}, .onScreen = true});
    EXPECT_EQ(game.iconEditor.focus, IconEditorFocus::SIDEBAR);
    EXPECT_EQ(game.iconEditor.item, SidebarItem::FILL);
    EXPECT_EQ(game.iconEditor.tool, IconTool::PENCIL) << "hovering picks nothing";
    mouse(game, {}, {.cursor = {140, 59}, .onScreen = true});
    EXPECT_EQ(game.iconEditor.item, SidebarItem::DROPPER) << "nothing lies between two items";
    mouse(game, {}, over(15, 7));
    EXPECT_EQ(game.iconEditor.focus, IconEditorFocus::CANVAS);
    EXPECT_EQ(game.iconEditor.cursor, (CanvasCell{15, 7}));

    mouse(game, {}, {.cursor = {140, 70}, .onScreen = true, .held = true, .clicked = true});
    EXPECT_EQ(game.iconEditor.tool, IconTool::FILL);
    mouse(game, {}, over(4, 4));
    EXPECT_EQ(game.iconEditor.focus, IconEditorFocus::CANVAS) << "and after a click on a tool";
    EXPECT_EQ(game.iconEditor.cursor, (CanvasCell{4, 4}));
    EXPECT_FALSE(sys::iconUnsaved(game.iconEditor));

    frame(game, {}, {Action::Select}, {}, over(4, 4));
    EXPECT_EQ(game.iconEditor.focus, IconEditorFocus::SIDEBAR);
    mouse(game, {}, over(4, 4));
    EXPECT_EQ(game.iconEditor.focus, IconEditorFocus::SIDEBAR) << "a still mouse leaves the pad its focus";
}

TEST(IconEditor, AStrokeKeepsTheFocus) {
    GameContext game = opened({});
    mouse(game, {}, over(15, 2, true, true));
    mouse(game, {}, {.cursor = {140, 70}, .onScreen = true, .held = true});
    EXPECT_EQ(game.iconEditor.focus, IconEditorFocus::CANVAS);
    EXPECT_EQ(game.iconEditor.item, SidebarItem::PENCIL);
}

TEST(IconEditor, ARightClickTurnsTheShade) {
    GameContext game = opened({});
    for (const int shade : {1, 2, 3, 4, 0}) {
        PointerState right = over(4, 4);
        right.rightClicked = true;
        mouse(game, {}, right);
        EXPECT_EQ(game.iconEditor.shade, shade);
        EXPECT_EQ(game.audioCues.square, SquareSfxId::NONE);
    }
    EXPECT_FALSE(sys::iconUnsaved(game.iconEditor)) << "it draws nothing";
}

// The heading's line: the corner at the left opens the menu, and over the sidebar the left half undoes and the right
// half redoes.
TEST(IconEditor, TheHeadingsButtonsTakeAClick) {
    const auto click = [](GameContext& game, int x, int y) {
        mouse(game, {}, {.cursor = {x, y}, .onScreen = true, .held = true, .clicked = true});
        mouse(game, {}, {.cursor = {x, y}, .onScreen = true});
    };
    for (const auto& [x, y] : {std::pair{0, 0}, {4, 4}, {19, 15}}) {
        GameContext game = opened({});
        mouse(game, {}, {.cursor = {x, y}, .onScreen = true, .held = true, .clicked = true});
        EXPECT_TRUE(game.iconEditor.menuOpen) << x << "," << y;
        EXPECT_EQ(game.audioCues.square, SquareSfxId::CHANGE_SCREEN);
    }

    GameContext game = opened({});
    mouse(game, {}, over(2, 2, true, true));
    mouse(game, {}, over(2, 2));
    const ProfileIcon drawn = game.iconEditor.canvas;
    for (const int x : {128, 143}) {
        click(game, x, 11);
        EXPECT_EQ(game.iconEditor.canvas, blankProfileIcon()) << x;
        click(game, 144, 0);
        EXPECT_EQ(game.iconEditor.canvas, drawn) << x;
    }
    click(game, 159, 5);
    EXPECT_EQ(game.iconEditor.canvas, drawn) << "nothing further on";
    EXPECT_FALSE(game.iconEditor.menuOpen);
}

// The mouse is here from its first move until it leaves. One that has never moved is reported at the corner, and is
// not here.
TEST(IconEditor, TheMouseIsHereOnceItMoves) {
    GameContext game;
    game.joypad.pointer = {.onScreen = true};
    sys::openIconEditor(game, {});
    mouse(game, {}, {.onScreen = true});
    EXPECT_EQ(game.iconEditor.mouseHere, kirpich::kFingerIsThePointer);
    mouse(game, {}, over(1, 1));
    EXPECT_TRUE(game.iconEditor.mouseHere);
    mouse(game, {}, {.onScreen = true});
    EXPECT_TRUE(game.iconEditor.mouseHere) << "moved to the corner, it still is";
    mouse(game, {}, {});
    EXPECT_EQ(game.iconEditor.mouseHere, kirpich::kFingerIsThePointer) << "gone";

    game.joypad.pointer = over(8, 8);
    sys::openIconEditor(game, {});
    EXPECT_TRUE(game.iconEditor.mouseHere) << "already in the window";
}

// The sidebar's column is its items' from edge to edge, and what the mouse is on is what is marked and what a
// click takes: the palette over its number too.
TEST(IconEditor, TheSidebarsItemsFillItsColumn) {
    for (int y = 12; y < 144; ++y) {
        const SidebarItem item = y < 36    ? SidebarItem::PENCIL
                                 : y < 60  ? SidebarItem::DROPPER
                                 : y < 84  ? SidebarItem::FILL
                                 : y < 120 ? SidebarItem::PALETTE
                                           : SidebarItem::GRID;
        for (const int x : {128, 140, 159}) {
            GameContext game = opened({});
            mouse(game, {}, {.cursor = {x, y}, .onScreen = true});
            EXPECT_EQ(game.iconEditor.focus, IconEditorFocus::SIDEBAR) << x << "," << y;
            EXPECT_EQ(game.iconEditor.item, item) << x << "," << y;

            PointerState right{.cursor = {x, y}, .onScreen = true, .rightClicked = true};
            mouse(game, {}, right);
            EXPECT_EQ(game.iconEditor.shade, item == SidebarItem::PALETTE ? 0 : 1) << x << "," << y;
        }
    }
}

// Over the palette the right button steps it back, where the left steps it on, and leaves the shade alone; over
// any other item it is the shade's.
TEST(IconEditor, ARightClickOnThePaletteStepsItBack) {
    Player player;
    player.settings.shadeRamp = 4;
    const auto  w             = player.wiring();
    GameContext game          = opened(w);
    const auto  clickAt       = [&](int y, bool right) {
        mouse(game, w, {.cursor = {140, y}, .onScreen = true, .clicked = !right, .rightClicked = right});
    };
    clickAt(92, true);
    EXPECT_EQ(game.iconEditor.preview, (PaletteChoice{.value = 3}));
    clickAt(92, true);
    EXPECT_EQ(game.iconEditor.preview, (PaletteChoice{.value = 2}));
    clickAt(92, false);
    EXPECT_EQ(game.iconEditor.preview, (PaletteChoice{.value = 3}));
    EXPECT_EQ(game.iconEditor.shade, 0);
    ASSERT_EQ(player.shown.size(), 4u);
    EXPECT_EQ(player.shown.back().dark, kirpich::render::kShadeRamps[3].dark);

    clickAt(20, true);  // the pencil
    EXPECT_EQ(game.iconEditor.shade, 1);
    EXPECT_EQ(game.iconEditor.preview, (PaletteChoice{.value = 3}));

    game.iconEditor.preview = PaletteChoice{};
    clickAt(92, true);
    EXPECT_EQ(game.iconEditor.preview, PaletteChoice{}) << "the first palette is an end stop";
    game.iconEditor.paletteHeld = true;
    clickAt(92, true);
    EXPECT_EQ(game.iconEditor.shade, 1) << "and a held one takes neither";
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
        GameContext game       = opened({});
        game.iconEditor.cursor = {7, 7};
        mouse(game, {}, {.cursor = {c.x, c.y}, .onScreen = true});
        EXPECT_EQ(game.iconEditor.cursor, c.cell.value_or(CanvasCell{7, 7})) << c.x << "," << c.y;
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
    EXPECT_EQ(game.iconEditor.focus, IconEditorFocus::CANVAS);
    clickAt(151, 103);  // the palette's bottom right, which a click steps
    EXPECT_EQ(game.iconEditor.preview, (PaletteChoice{.value = 1}));
    EXPECT_EQ(game.iconEditor.tool, IconTool::FILL);
    clickAt(136, 124);  // the grid's top left
    EXPECT_TRUE(game.iconEditor.grid);
    EXPECT_EQ(game.iconEditor.item, SidebarItem::GRID);

    const IconEditorState before = game.iconEditor;
    for (const auto& [x, y] : {std::pair{60, 6}, {20, 6}, {127, 11}}) {
        clickAt(x, y);
        EXPECT_EQ(game.iconEditor.tool, before.tool) << x << "," << y;
        EXPECT_EQ(game.iconEditor.preview, before.preview) << x << "," << y;
        EXPECT_EQ(game.iconEditor.grid, before.grid) << x << "," << y;
        EXPECT_EQ(game.iconEditor.canvas, before.canvas) << x << "," << y;
    }
}

TEST(IconEditor, TheMouseOffThePictureDoesNothing) {
    GameContext game = opened({});
    mouse(game, {}, {.cursor = {60, 60}, .onScreen = false, .held = true, .clicked = true});
    EXPECT_EQ(game.iconEditor.cursor, CanvasCell{});
    EXPECT_FALSE(sys::iconUnsaved(game.iconEditor));
}

// ── The Start menu ──────────────────────────────────────────────────────────────────────────────

TEST(IconEditor, EscapeOpensTheMenuAndClosesIt) {
    for (const IconEditorFocus focus : {IconEditorFocus::CANVAS, IconEditorFocus::SIDEBAR}) {
        GameContext game      = opened({});
        game.iconEditor.focus = focus;
        frame(game, {}, {Action::LeaveField});
        EXPECT_TRUE(game.iconEditor.menuOpen);
        frame(game, {}, {Action::LeaveField});
        EXPECT_FALSE(game.iconEditor.menuOpen);
        EXPECT_EQ(game.flow.gameState, GameState::ICON_EDITOR);
    }
}

TEST(IconEditor, StartOpensTheMenuFromEitherSideAndBClosesIt) {
    for (const IconEditorFocus focus : {IconEditorFocus::CANVAS, IconEditorFocus::SIDEBAR}) {
        GameContext game      = opened({});
        game.iconEditor.focus = focus;
        frame(game, {}, {Action::Start});
        EXPECT_TRUE(game.iconEditor.menuOpen);
        EXPECT_EQ(game.iconEditor.menuRow, IconMenuRow::UNDO);
        EXPECT_EQ(game.audioCues.square, SquareSfxId::CHANGE_SCREEN);
        frame(game, {}, {Action::MenuDown});
        frame(game, {}, {Action::Back});
        EXPECT_FALSE(game.iconEditor.menuOpen);
        EXPECT_EQ(game.iconEditor.focus, focus);
        EXPECT_EQ(game.flow.gameState, GameState::ICON_EDITOR);
        EXPECT_EQ(game.iconEditor.shade, 0);
        frame(game, {}, {Action::Start});
        EXPECT_EQ(game.iconEditor.menuRow, IconMenuRow::REDO) << "it opens on the row it was left on";
    }
}

TEST(IconEditor, TheMenuWalksItsRowsAndStops) {
    GameContext game = atMenu({}, IconMenuRow::UNDO);
    frame(game, {}, {Action::MenuUp});
    EXPECT_EQ(game.iconEditor.menuRow, IconMenuRow::UNDO);
    EXPECT_EQ(game.audioCues.square, SquareSfxId::NONE);
    for (const IconMenuRow row : {IconMenuRow::REDO, IconMenuRow::CLEAR, IconMenuRow::SAVE, IconMenuRow::REVERT,
                                  IconMenuRow::EXIT, IconMenuRow::CONTROLS, IconMenuRow::CONTROLS}) {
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

// `clear` asks first; "no" and B leave the canvas, and "yes" makes every pixel transparent as one step and returns
// to the canvas.
TEST(IconEditor, ClearAsksAndYesMakesEveryPixelTransparent) {
    Player      player;
    const auto  w    = player.wiring();
    GameContext game = atMenu(w, IconMenuRow::CLEAR);
    const ProfileIcon drawn = game.iconEditor.canvas;
    ASSERT_NE(drawn, blankProfileIcon());
    ASSERT_TRUE(sys::iconMenuRowCanAct(IconMenuRow::CLEAR, game.iconEditor));

    for (const Action no : {Action::Confirm, Action::Back}) {
        frame(game, w, {Action::Confirm});
        EXPECT_EQ(game.iconEditor.question, IconEditorQuestion::CLEAR);
        EXPECT_FALSE(game.iconEditor.answerYes) << "it opens on no";
        frame(game, w, {no});
        EXPECT_EQ(game.iconEditor.question, IconEditorQuestion::NONE);
        EXPECT_EQ(game.iconEditor.canvas, drawn);
        EXPECT_TRUE(game.iconEditor.menuOpen);
    }
    const std::size_t steps = game.iconEditor.history.size();
    frame(game, w, {Action::Confirm});
    frame(game, w, {Action::MenuRight});
    frame(game, w, {Action::Confirm});
    EXPECT_EQ(game.iconEditor.question, IconEditorQuestion::NONE);
    EXPECT_EQ(game.iconEditor.canvas, blankProfileIcon());
    EXPECT_FALSE(game.iconEditor.menuOpen) << "back on the canvas";
    EXPECT_EQ(game.audioCues.square, SquareSfxId::CHANGE_SCREEN);
    EXPECT_TRUE(game.screens.cursorVisible);
    EXPECT_EQ(game.iconEditor.menuRow, IconMenuRow::CLEAR) << "the menu reopens where it was left";
    EXPECT_EQ(game.iconEditor.history.size(), steps + 1) << "one step";
    EXPECT_TRUE(player.saved.empty()) << "nothing is saved";
    EXPECT_FALSE(sys::iconMenuRowCanAct(IconMenuRow::CLEAR, game.iconEditor));

    frame(game, w, {Action::Start});
    ASSERT_TRUE(game.iconEditor.menuOpen);
    game.iconEditor.menuRow = IconMenuRow::UNDO;
    frame(game, w, {Action::Confirm});
    EXPECT_EQ(game.iconEditor.canvas, drawn) << "undone";
}

// With every pixel already transparent `clear` is an end stop: no question and no cue.
TEST(IconEditor, ClearOnATransparentCanvasDoesNothing) {
    GameContext game = atMenu({}, IconMenuRow::CLEAR, false);
    ASSERT_EQ(game.iconEditor.canvas, blankProfileIcon());
    frame(game, {}, {Action::Confirm});
    EXPECT_EQ(game.iconEditor.question, IconEditorQuestion::NONE);
    EXPECT_EQ(game.audioCues.square, SquareSfxId::NONE);
    EXPECT_FALSE(sys::iconMenuRowCanAct(IconMenuRow::CLEAR, game.iconEditor));
    game.iconEditor.canvas[17] = 3;
    EXPECT_TRUE(sys::iconMenuRowCanAct(IconMenuRow::CLEAR, game.iconEditor)) << "one pixel is enough";
}

// The mouse takes `clear` and answers its question as it does the others'.
TEST(IconEditor, TheMouseClearsTheCanvas) {
    Player      player;
    const auto  w       = player.wiring();
    GameContext game    = atMenu(w, IconMenuRow::UNDO);
    const auto  clickAt = [&](int x, int y, bool right = false) {
        mouse(game, w, {.cursor = {x, y}, .onScreen = true, .clicked = !right, .rightClicked = right});
    };
    const ProfileIcon drawn = game.iconEditor.canvas;
    clickAt(60, 68);
    EXPECT_EQ(game.iconEditor.question, IconEditorQuestion::CLEAR);
    clickAt(60, 90, true);
    EXPECT_EQ(game.iconEditor.question, IconEditorQuestion::NONE) << "the right button is no";
    EXPECT_EQ(game.iconEditor.canvas, drawn);
    clickAt(60, 68);
    clickAt(120, 90);
    EXPECT_EQ(game.iconEditor.canvas, blankProfileIcon()) << "yes";
    EXPECT_FALSE(game.iconEditor.menuOpen) << "back on the canvas";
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
    frame(game, w, {Action::MenuDown});  // from `save`, where it was left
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

// A step is a whole stroke, whatever its length, and undoing or redoing one returns to the canvas.
TEST(IconEditor, UndoAndRedoTakeAStrokeAtATime) {
    GameContext       game  = opened({});
    const ProfileIcon blank = game.iconEditor.canvas;
    mouse(game, {}, over(2, 2, true, true));
    mouse(game, {}, over(6, 2, true));
    mouse(game, {}, over(6, 5, true));
    mouse(game, {}, over(6, 5));
    const ProfileIcon one = game.iconEditor.canvas;
    mouse(game, {}, over(10, 10, true, true));
    mouse(game, {}, over(10, 10));
    const ProfileIcon two = game.iconEditor.canvas;
    ASSERT_EQ(changedPixels(one, blank), 8);

    const auto take = [&game](IconMenuRow row) {
        frame(game, {}, {Action::Start});
        game.iconEditor.menuRow = row;
        frame(game, {}, {Action::Confirm});
    };
    take(IconMenuRow::UNDO);
    EXPECT_EQ(game.iconEditor.canvas, one);
    EXPECT_FALSE(game.iconEditor.menuOpen) << "back where the change can be seen";
    EXPECT_EQ(game.audioCues.square, SquareSfxId::CHANGE_SCREEN);
    take(IconMenuRow::UNDO);
    EXPECT_EQ(game.iconEditor.canvas, blank);
    EXPECT_FALSE(sys::iconMenuRowCanAct(IconMenuRow::UNDO, game.iconEditor));
    take(IconMenuRow::UNDO);
    EXPECT_EQ(game.iconEditor.canvas, blank);
    EXPECT_TRUE(game.iconEditor.menuOpen) << "an end stop leaves the menu up";
    EXPECT_EQ(game.audioCues.square, SquareSfxId::NONE);
    frame(game, {}, {Action::Back});

    take(IconMenuRow::REDO);
    EXPECT_EQ(game.iconEditor.canvas, one);
    take(IconMenuRow::REDO);
    EXPECT_EQ(game.iconEditor.canvas, two);
    EXPECT_FALSE(sys::iconMenuRowCanAct(IconMenuRow::REDO, game.iconEditor));
}

// The shoulders take a step from either side with no menu, and an undo ends a stroke still held.
TEST(IconEditor, TheShouldersUndoAndRedo) {
    for (const IconEditorFocus focus : {IconEditorFocus::CANVAS, IconEditorFocus::SIDEBAR}) {
        GameContext game = opened({});
        frame(game, {}, {Action::Confirm});
        const ProfileIcon drawn = game.iconEditor.canvas;
        frame(game, {});
        game.iconEditor.focus = focus;
        frame(game, {}, {Action::Undo});
        EXPECT_EQ(game.iconEditor.canvas, blankProfileIcon());
        EXPECT_FALSE(game.iconEditor.menuOpen);
        EXPECT_EQ(game.audioCues.square, SquareSfxId::TINK);
        frame(game, {}, {Action::Undo});
        EXPECT_EQ(game.audioCues.square, SquareSfxId::NONE) << "nothing further back";
        frame(game, {}, {Action::Redo});
        EXPECT_EQ(game.iconEditor.canvas, drawn);
        EXPECT_EQ(game.audioCues.square, SquareSfxId::TINK);
    }
    GameContext game = opened({});
    frame(game, {}, {Action::Confirm});
    frame(game, {}, {Action::Undo}, {Action::Confirm});
    frame(game, {}, {Action::MenuRight}, {Action::Confirm});
    EXPECT_EQ(game.iconEditor.canvas, blankProfileIcon());
}

TEST(IconEditor, DrawingAfterAnUndoLeavesNothingToRedo) {
    GameContext game = atMenu({}, IconMenuRow::UNDO);
    frame(game, {}, {Action::Confirm});
    ASSERT_TRUE(sys::iconMenuRowCanAct(IconMenuRow::REDO, game.iconEditor));
    frame(game, {}, {Action::MenuRight});
    frame(game, {}, {Action::Confirm});
    EXPECT_FALSE(sys::iconMenuRowCanAct(IconMenuRow::REDO, game.iconEditor));
    EXPECT_EQ(game.iconEditor.history.size(), 1u);
}

TEST(IconEditor, AStrokeThatChangesNothingIsNoStep) {
    GameContext game      = opened({});
    game.iconEditor.shade = kirpich::kTransparentPixel;  // transparent, on a blank canvas
    frame(game, {}, {Action::Confirm});
    frame(game, {}, {Action::MenuRight}, {Action::Confirm});
    EXPECT_TRUE(game.iconEditor.history.empty());
    game.iconEditor.undone = {blankProfileIcon()};
    frame(game, {}, {});
    frame(game, {}, {Action::Confirm});
    EXPECT_EQ(game.iconEditor.undone.size(), 1u) << "and costs nothing that can be redone";
}

// The oldest step is dropped for the newest once there are 256.
TEST(IconEditor, TheHistoryIs256StepsDeep) {
    GameContext              game = opened({});
    std::vector<ProfileIcon> drawn;
    for (int i = 0; i < 300; ++i) {
        drawn.push_back(game.iconEditor.canvas);
        game.iconEditor.cursor = {static_cast<std::uint8_t>(i % 16), static_cast<std::uint8_t>(i / 16 % 16)};
        game.iconEditor.shade  = static_cast<std::uint8_t>(i / 256);
        frame(game, {}, {Action::Confirm});
        frame(game, {});
    }
    ASSERT_EQ(game.iconEditor.history.size(), 256u);
    for (int i = 0; i < 256; ++i) {
        frame(game, {}, {Action::Start});
        frame(game, {}, {Action::Confirm});
        ASSERT_EQ(game.iconEditor.canvas, drawn[static_cast<std::size_t>(299 - i)]) << i;
    }
    EXPECT_FALSE(sys::iconMenuRowCanAct(IconMenuRow::UNDO, game.iconEditor));
    EXPECT_EQ(game.iconEditor.undone.size(), 256u);
}

TEST(IconEditor, AStepBeforeASaveCanBeUndoneAndSoCanARevert) {
    Player      player;
    const auto  w    = player.wiring();
    GameContext game = atMenu(w, IconMenuRow::SAVE);
    frame(game, w, {Action::Confirm});
    const ProfileIcon drawn = game.iconEditor.canvas;
    game.iconEditor.menuRow = IconMenuRow::UNDO;
    frame(game, w, {Action::Confirm});
    EXPECT_EQ(game.iconEditor.canvas, face());
    EXPECT_TRUE(sys::iconUnsaved(game.iconEditor)) << "what is saved is the drawing";
    EXPECT_EQ(player.saved.size(), 1u);

    frame(game, w, {Action::Start});
    game.iconEditor.menuRow = IconMenuRow::REVERT;
    frame(game, w, {Action::Confirm});
    frame(game, w, {Action::MenuRight});
    frame(game, w, {Action::Confirm});
    ASSERT_EQ(game.iconEditor.canvas, drawn);
    game.iconEditor.menuRow = IconMenuRow::UNDO;
    frame(game, w, {Action::Confirm});
    EXPECT_EQ(game.iconEditor.canvas, face());
}

TEST(IconEditor, ExitLeavesAtOnceWithNothingUnsaved) {
    Player      player;
    const auto  w    = player.wiring();
    GameContext game = atMenu(w, IconMenuRow::EXIT, false);
    frame(game, w, {Action::Confirm});
    EXPECT_EQ(game.flow.gameState, GameState::EDIT_PROFILE);
    EXPECT_EQ(game.profileScreen.editRow, EditProfileRow::ICON_EDITOR);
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
    EXPECT_EQ(game.profileScreen.editRow, EditProfileRow::ICON_EDITOR);
    EXPECT_TRUE(player.saved.empty());
    EXPECT_EQ(player.profile, PlayerProfile{.iconHelpSeen = true}) << "the drawing is discarded";
}

// ── The controls page ───────────────────────────────────────────────────────────────────────────

// The editor opens on the page until it has been closed once, and that time only A closes it.
TEST(IconEditor, TheControlsPageOpensTheFirstTime) {
    Player player;
    player.profile   = {};
    const auto  w    = player.wiring();
    GameContext game = opened(w);
    EXPECT_EQ(game.iconEditor.help, kirpich::IconHelp::FIRST_TIME);
    for (const Action press : {Action::Back, Action::Start, Action::LeaveField, Action::Select, Action::Undo,
                               Action::MenuRight}) {
        PointerState right = over(4, 4);
        right.rightClicked = true;
        frame(game, w, {press}, {}, right);
        EXPECT_EQ(game.iconEditor.help, kirpich::IconHelp::FIRST_TIME) << static_cast<int>(press);
    }
    frame(game, w, {}, {Action::Confirm});
    EXPECT_EQ(game.iconEditor.help, kirpich::IconHelp::FIRST_TIME) << "the A that opened it, still down";
    EXPECT_EQ(game.iconEditor.canvas, face());
    EXPECT_TRUE(player.saved.empty());

    frame(game, w, {Action::Confirm});
    EXPECT_EQ(game.iconEditor.help, kirpich::IconHelp::NONE);
    EXPECT_FALSE(game.iconEditor.menuOpen);
    EXPECT_EQ(game.iconEditor.canvas, face()) << "the press that closes it draws nothing";
    EXPECT_EQ(game.audioCues.square, SquareSfxId::CHANGE_SCREEN);
    ASSERT_EQ(player.saved.size(), 1u);
    EXPECT_EQ(player.saved[0], PlayerProfile{.iconHelpSeen = true}) << "kept, and the icon still not drawn";

    EXPECT_EQ(opened(w).iconEditor.help, kirpich::IconHelp::NONE) << "once is enough";
}

// The mouse's left button is A on the page and its right is B.
TEST(IconEditor, TheMouseClosesTheControlsPage) {
    Player player;
    player.profile   = {};
    const auto  w    = player.wiring();
    GameContext game = opened(w);
    mouse(game, w, over(4, 4, true, true));
    EXPECT_EQ(game.iconEditor.help, kirpich::IconHelp::NONE);
    EXPECT_TRUE(player.profile.iconHelpSeen);
    EXPECT_EQ(game.iconEditor.canvas, face());

    for (const bool right : {false, true}) {
        game = atMenu(w, IconMenuRow::CONTROLS, false);
        frame(game, w, {Action::Confirm});
        mouse(game, w, {.cursor = {80, 70}, .onScreen = true, .clicked = !right, .rightClicked = right});
        EXPECT_EQ(game.iconEditor.help, kirpich::IconHelp::NONE);
        EXPECT_TRUE(game.iconEditor.menuOpen) << "back to the menu, and the click takes no row of it";
    }
}

// Moving onto a row puts the cursor on it, a click takes it, and a still mouse leaves the cursor to the pad.
TEST(IconEditor, TheMenuFollowsTheMouse) {
    GameContext game = atMenu({}, IconMenuRow::UNDO, false);
    struct Row {
        int         y;
        IconMenuRow row;
    };
    for (const Row& at : {Row{42, IconMenuRow::UNDO}, Row{53, IconMenuRow::REDO}, Row{74, IconMenuRow::CLEAR},
                          Row{88, IconMenuRow::SAVE}, Row{109, IconMenuRow::REVERT}, Row{110, IconMenuRow::EXIT},
                          Row{137, IconMenuRow::CONTROLS}}) {
        for (const int x : {0, 159}) {
            mouse(game, {}, {.cursor = {x, at.y}, .onScreen = true});
            EXPECT_EQ(game.iconEditor.menuRow, at.row) << x << "," << at.y;
            EXPECT_EQ(game.audioCues.square, SquareSfxId::NONE);
        }
    }
    frame(game, {}, {Action::MenuUp}, {}, {.cursor = {159, 137}, .onScreen = true});
    EXPECT_EQ(game.iconEditor.menuRow, IconMenuRow::EXIT);
    mouse(game, {}, {.cursor = {159, 137}, .onScreen = true});
    EXPECT_EQ(game.iconEditor.menuRow, IconMenuRow::EXIT) << "a still mouse";
    mouse(game, {}, {.cursor = {80, 80}, .onScreen = true, .held = true, .clicked = true});
    EXPECT_TRUE(game.iconEditor.menuOpen) << "a heading is no row";
    EXPECT_EQ(game.iconEditor.menuRow, IconMenuRow::EXIT);
}

TEST(IconEditor, AClickTakesAMenuRow) {
    Player      player;
    const auto  w       = player.wiring();
    GameContext game    = atMenu(w, IconMenuRow::UNDO);
    const auto  clickAt = [&](int x, int y, bool right = false) {
        mouse(game, w, {.cursor = {x, y}, .onScreen = true, .clicked = !right, .rightClicked = right});
    };
    clickAt(60, 92);
    EXPECT_EQ(player.saved.size(), 1u) << "save";
    clickAt(60, 45);
    EXPECT_FALSE(game.iconEditor.menuOpen) << "undo";
    EXPECT_EQ(game.iconEditor.canvas, face());

    for (const bool right : {false, true}) {
        frame(game, w, {Action::Start});
        right ? clickAt(60, 92, true) : clickAt(6, 6);
        EXPECT_FALSE(game.iconEditor.menuOpen) << (right ? "the right button" : "the back arrow");
    }
    EXPECT_EQ(player.saved.size(), 1u);

    frame(game, w, {Action::Start});
    clickAt(60, 114);
    EXPECT_EQ(game.iconEditor.question, IconEditorQuestion::EXIT);
    clickAt(120, 90);
    EXPECT_EQ(game.flow.gameState, GameState::EDIT_PROFILE) << "yes";
}

TEST(IconEditor, TheMenuShowsTheControlsAndAnyWayOutReturnsToIt) {
    for (const Action way : {Action::Confirm, Action::Back, Action::Start, Action::LeaveField}) {
        Player      player;
        const auto  w    = player.wiring();
        GameContext game = atMenu(w, IconMenuRow::CONTROLS, false);
        frame(game, w, {Action::Confirm});
        EXPECT_EQ(game.iconEditor.help, kirpich::IconHelp::FROM_MENU);
        EXPECT_EQ(game.audioCues.square, SquareSfxId::CHANGE_SCREEN);
        frame(game, w, {way});
        EXPECT_EQ(game.iconEditor.help, kirpich::IconHelp::NONE);
        EXPECT_TRUE(game.iconEditor.menuOpen);
        EXPECT_EQ(game.iconEditor.menuRow, IconMenuRow::CONTROLS);
        EXPECT_TRUE(player.saved.empty());
    }
}

// ── The menu's second page ──────────────────────────────────────────────────────────────────────

TEST(IconEditor, RightTurnsToTheLibraryPageAndLeftBack) {
    GameContext game = atMenu({}, IconMenuRow::CLEAR);
    game.screens.cursorVisible = false;
    frame(game, {}, {Action::MenuRight});
    EXPECT_EQ(game.iconEditor.menuPage, IconMenuPage::SECOND);
    EXPECT_EQ(game.iconEditor.libraryRow, IconMenuRow::SAVE_TO_LIBRARY);
    EXPECT_EQ(game.audioCues.square, SquareSfxId::CHANGE_SCREEN);
    EXPECT_TRUE(game.screens.cursorVisible);
    frame(game, {}, {Action::MenuRight});
    EXPECT_EQ(game.iconEditor.menuPage, IconMenuPage::SECOND) << "an end stop";
    EXPECT_EQ(game.audioCues.square, SquareSfxId::NONE);

    frame(game, {}, {Action::MenuLeft});
    EXPECT_EQ(game.iconEditor.menuPage, IconMenuPage::FIRST);
    EXPECT_EQ(game.iconEditor.menuRow, IconMenuRow::CLEAR) << "the row the first page was left on";
    EXPECT_EQ(game.audioCues.square, SquareSfxId::CHANGE_SCREEN);
    frame(game, {}, {Action::MenuLeft});
    EXPECT_EQ(game.iconEditor.menuPage, IconMenuPage::FIRST) << "an end stop";
    EXPECT_EQ(game.audioCues.square, SquareSfxId::NONE);
    EXPECT_TRUE(game.iconEditor.menuOpen);
}

TEST(IconEditor, TheMenuReopensOnThePageItWasLeftOn) {
    GameContext game = atMenu({}, IconMenuRow::EXIT);
    frame(game, {}, {Action::MenuRight});
    frame(game, {}, {Action::Back});
    ASSERT_FALSE(game.iconEditor.menuOpen);
    frame(game, {}, {Action::Start});
    EXPECT_EQ(game.iconEditor.menuPage, IconMenuPage::SECOND);
    frame(game, {}, {Action::MenuLeft});
    EXPECT_EQ(game.iconEditor.menuRow, IconMenuRow::EXIT);
}

// Up and Down walk the library page's three rows and stop at either end.
TEST(IconEditor, TheLibraryPageWalksItsThreeRows) {
    GameContext game = atMenu({}, IconMenuRow::UNDO);
    frame(game, {}, {Action::MenuRight});
    frame(game, {}, {Action::MenuUp});
    EXPECT_EQ(game.iconEditor.libraryRow, IconMenuRow::SAVE_TO_LIBRARY) << "an end stop";
    EXPECT_EQ(game.audioCues.square, SquareSfxId::NONE);
    for (const IconMenuRow row : {IconMenuRow::IMPORT, IconMenuRow::EXPORT}) {
        frame(game, {}, {Action::MenuDown});
        EXPECT_EQ(game.iconEditor.libraryRow, row);
        EXPECT_EQ(game.audioCues.square, SquareSfxId::TINK);
    }
    frame(game, {}, {Action::MenuDown});
    EXPECT_EQ(game.iconEditor.libraryRow, IconMenuRow::EXPORT) << "an end stop";
    EXPECT_EQ(game.audioCues.square, SquareSfxId::NONE);
    frame(game, {}, {Action::MenuUp});
    EXPECT_EQ(game.iconEditor.libraryRow, IconMenuRow::IMPORT);
    EXPECT_EQ(game.iconEditor.menuRow, IconMenuRow::UNDO) << "the first page's cursor is its own";
}

TEST(IconEditor, SaveToLibraryKeepsTheCanvasAndStays) {
    Player      player;
    const auto  w    = player.wiring();
    GameContext game = atMenu(w, IconMenuRow::UNDO);
    const IconEditorState before = game.iconEditor;
    frame(game, w, {Action::MenuRight});
    frame(game, w, {Action::Confirm});
    EXPECT_EQ(player.kept.icons, std::vector<ProfileIcon>{before.canvas});
    ASSERT_EQ(player.keptSaved.size(), 1u);
    EXPECT_EQ(player.keptSaved[0], player.kept);
    EXPECT_EQ(game.audioCues.square, SquareSfxId::TINK);
    EXPECT_TRUE(game.iconEditor.menuOpen);
    EXPECT_EQ(game.iconEditor.canvas, before.canvas);
    EXPECT_EQ(game.iconEditor.history, before.history) << "no step";
    EXPECT_TRUE(sys::iconUnsaved(game.iconEditor)) << "the profile's icon is another thing";
    EXPECT_TRUE(player.saved.empty());

    EXPECT_FALSE(sys::iconMenuRowCanAct(IconMenuRow::SAVE_TO_LIBRARY, game.iconEditor, &player.kept))
        << "the library holds it now";
    frame(game, w, {Action::Confirm});
    EXPECT_EQ(player.kept.icons.size(), 1u);
    EXPECT_EQ(player.keptSaved.size(), 1u);
    EXPECT_EQ(game.audioCues.square, SquareSfxId::NONE);
}

TEST(IconEditor, SaveToLibraryIsDimmedWhenTheLibraryCannotTakeTheCanvas) {
    const IconEditorState ui{.canvas = face()};
    CustomIcons           kept;
    EXPECT_TRUE(sys::iconMenuRowCanAct(IconMenuRow::SAVE_TO_LIBRARY, ui, &kept));
    EXPECT_FALSE(sys::iconMenuRowCanAct(IconMenuRow::SAVE_TO_LIBRARY, ui, nullptr)) << "nothing wired";
    EXPECT_FALSE(sys::iconMenuRowCanAct(IconMenuRow::SAVE_TO_LIBRARY, IconEditorState{}, &kept))
        << "a blank canvas";
    for (std::size_t i = 0; i < 40; ++i) {
        ProfileIcon other = blankProfileIcon();
        other[i]          = 0;
        kept.icons.push_back(other);
    }
    EXPECT_TRUE(sys::iconMenuRowCanAct(IconMenuRow::SAVE_TO_LIBRARY, ui, &kept)) << "there is no limit";

    Player      player;
    auto        w    = player.wiring();
    w.customIcons    = nullptr;
    GameContext game = atMenu(w, IconMenuRow::UNDO);
    frame(game, w, {Action::MenuRight});
    frame(game, w, {Action::Confirm});
    EXPECT_TRUE(player.keptSaved.empty());
    EXPECT_EQ(game.audioCues.square, SquareSfxId::NONE);
}

// A cleared canvas is every pixel transparent: nothing to keep, by the pad or the mouse.
TEST(IconEditor, ACanvasClearedIsNotKept) {
    Player      player;
    const auto  w    = player.wiring();
    GameContext game = atMenu(w, IconMenuRow::CLEAR);
    frame(game, w, {Action::Confirm});
    frame(game, w, {Action::MenuRight});
    frame(game, w, {Action::Confirm});
    ASSERT_EQ(game.iconEditor.canvas, blankProfileIcon());
    frame(game, w, {Action::Start});
    frame(game, w, {Action::MenuRight});
    frame(game, w, {Action::Confirm});
    mouse(game, w, {.cursor = {60, 43}, .onScreen = true, .clicked = true});
    EXPECT_TRUE(player.kept.icons.empty());
    EXPECT_TRUE(player.keptSaved.empty());
    EXPECT_FALSE(sys::iconMenuRowCanAct(IconMenuRow::SAVE_TO_LIBRARY, game.iconEditor, &player.kept));
}

// `import icon` and `export icon` always act, whatever the canvas and whatever the library holds.
TEST(IconEditor, TheFileRowsAlwaysAct) {
    CustomIcons kept;
    for (std::size_t i = 0; i < 40; ++i) {
        ProfileIcon other = blankProfileIcon();
        other[i]          = 0;
        kept.icons.push_back(other);
    }
    for (const ProfileIcon& canvas : {face(), blankProfileIcon()}) {
        const IconEditorState ui{.canvas = canvas};
        for (const IconMenuRow row : {IconMenuRow::IMPORT, IconMenuRow::EXPORT}) {
            EXPECT_TRUE(sys::iconMenuRowCanAct(row, ui, &kept));
            EXPECT_TRUE(sys::iconMenuRowCanAct(row, ui, nullptr)) << "nothing wired";
            EXPECT_TRUE(sys::iconMenuRowCanAct(row, ui, &kept));
        }
    }

    for (const IconMenuRow row : {IconMenuRow::SAVE_TO_LIBRARY, IconMenuRow::IMPORT, IconMenuRow::EXPORT}) {
        EXPECT_EQ(kirpich::pageOf(row), IconMenuPage::SECOND);
    }
    for (std::size_t i = 0; i <= static_cast<std::size_t>(IconMenuRow::CONTROLS); ++i) {
        EXPECT_EQ(kirpich::pageOf(static_cast<IconMenuRow>(i)), IconMenuPage::FIRST) << i;
    }
}

TEST(IconEditor, AClickOnAPageArrowTurnsThePage) {
    GameContext game    = atMenu({}, IconMenuRow::REDO, false);
    const auto  clickAt = [&](int x, int y) {
        mouse(game, {}, {.cursor = {x, y}, .onScreen = true, .clicked = true});
    };
    clickAt(24, 20);
    EXPECT_EQ(game.iconEditor.menuPage, IconMenuPage::FIRST) << "no left arrow on the first page";
    clickAt(138, 14);
    EXPECT_EQ(game.iconEditor.menuPage, IconMenuPage::SECOND) << "the right arrow, at its reach";
    EXPECT_EQ(game.audioCues.square, SquareSfxId::CHANGE_SCREEN);
    clickAt(144, 20);
    EXPECT_EQ(game.iconEditor.menuPage, IconMenuPage::SECOND) << "no right arrow on the second page";
    clickAt(29, 25);
    EXPECT_EQ(game.iconEditor.menuPage, IconMenuPage::FIRST) << "the left arrow, at its reach";
    EXPECT_EQ(game.iconEditor.menuRow, IconMenuRow::REDO);
    EXPECT_TRUE(game.iconEditor.menuOpen);
}

TEST(IconEditor, TheLibraryPageClosesAsTheFirstDoes) {
    for (const bool right : {false, true}) {
        GameContext game = atMenu({}, IconMenuRow::UNDO);
        frame(game, {}, {Action::MenuRight});
        mouse(game, {}, {.cursor = right ? retropp::Vec2i{80, 80} : retropp::Vec2i{6, 6}, .onScreen = true,
                         .clicked = !right, .rightClicked = right});
        EXPECT_FALSE(game.iconEditor.menuOpen) << (right ? "the right button" : "the back arrow");
    }
    GameContext game = atMenu({}, IconMenuRow::UNDO);
    frame(game, {}, {Action::MenuRight});
    mouse(game, {}, {.cursor = {19, 15}, .onScreen = true, .clicked = true});
    EXPECT_FALSE(game.iconEditor.menuOpen) << "the back arrow keeps its corner over the left arrow's reach";
}

// The mouse moving onto a file row puts the cursor there, and a click takes it.
TEST(IconEditor, TheMouseTakesTheFileRows) {
    struct Row {
        int          y;
        IconMenuRow  row;
        IconFileKind kind;
    };
    for (const Row& r : {Row{54, IconMenuRow::IMPORT, IconFileKind::IMPORT},
                         Row{65, IconMenuRow::EXPORT, IconFileKind::EXPORT}}) {
        Player      player;
        const auto  w    = player.wiring();
        GameContext game = atMenu(w, IconMenuRow::UNDO);
        frame(game, w, {Action::MenuRight});
        mouse(game, w, {.cursor = {60, r.y}, .onScreen = true});
        EXPECT_EQ(game.iconEditor.libraryRow, r.row) << r.y;
        EXPECT_TRUE(player.requests.empty()) << "moving takes nothing";
        mouse(game, w, {.cursor = {60, r.y + 1}, .onScreen = true, .clicked = true});
        ASSERT_EQ(player.requests.size(), 1u) << r.y;
        EXPECT_EQ(player.requests[0].kind, r.kind);
        EXPECT_EQ(game.iconEditor.menuRow, IconMenuRow::UNDO) << "the other page's cursor stays";
    }
    Player      player;
    const auto  w    = player.wiring();
    GameContext game = atMenu(w, IconMenuRow::UNDO);
    frame(game, w, {Action::MenuRight});
    mouse(game, w, {.cursor = {60, 89}, .onScreen = true, .clicked = true});
    EXPECT_EQ(game.iconEditor.libraryRow, IconMenuRow::SAVE_TO_LIBRARY) << "no row below export icon";
    EXPECT_TRUE(player.requests.empty());
}

namespace {

// The menu up on its second page with the cursor on `row`, over a canvas with one pixel drawn.
GameContext atLibraryRow(const IconEditorWiring& w, IconMenuRow row) {
    GameContext game = atMenu(w, IconMenuRow::UNDO);
    frame(game, w, {Action::MenuRight});
    game.iconEditor.libraryRow = row;
    return game;
}

// A drawing told from every other by its first pixel's shade.
ProfileIcon iconWith(std::uint8_t shade) {
    ProfileIcon icon = blankProfileIcon();
    icon[0]          = shade;
    return icon;
}

// A drawing unlike the canvas atLibraryRow leaves.
ProfileIcon stripes() {
    ProfileIcon icon = blankProfileIcon();
    for (std::size_t i = 0; i < icon.size(); ++i) icon[i] = static_cast<std::uint8_t>(i % 5);
    return icon;
}

}  // namespace

// A press on a file row asks the host for its dialog - `export icon` with the canvas - and waits.
TEST(IconEditor, AFileRowAsksForItsDialogAndWaits) {
    Player      player;
    const auto  w    = player.wiring();
    GameContext game = atLibraryRow(w, IconMenuRow::IMPORT);
    frame(game, w, {Action::Confirm});
    ASSERT_EQ(player.requests.size(), 1u);
    EXPECT_EQ(player.requests[0].kind, IconFileKind::IMPORT);
    EXPECT_EQ(game.iconEditor.file, IconFileState::IMPORTING);
    EXPECT_EQ(game.audioCues.square, SquareSfxId::CHANGE_SCREEN);
    EXPECT_EQ(player.polls, 0) << "asked from the next frame";

    GameContext exporting = atLibraryRow(w, IconMenuRow::EXPORT);
    frame(exporting, w, {Action::Start});
    ASSERT_EQ(player.requests.size(), 2u);
    EXPECT_EQ(player.requests[1], (IconFileRequest{.kind = IconFileKind::EXPORT, .icon = exporting.iconEditor.canvas}));
    EXPECT_EQ(exporting.iconEditor.file, IconFileState::EXPORTING);
}

// While the dialog is up nothing is read but its answer, and the menu is the picture.
TEST(IconEditor, WhileADialogIsUpNothingIsRead) {
    Player      player;
    const auto  w    = player.wiring();
    GameContext game = atLibraryRow(w, IconMenuRow::EXPORT);
    frame(game, w, {Action::Confirm});
    const IconEditorState waiting = game.iconEditor;
    for (const Action press : {Action::Confirm, Action::Back, Action::Start, Action::LeaveField, Action::MenuUp,
                               Action::MenuLeft, Action::Undo}) {
        frame(game, w, {press});
        EXPECT_EQ(game.iconEditor, waiting) << static_cast<int>(press);
        EXPECT_EQ(game.audioCues.square, SquareSfxId::NONE);
    }
    mouse(game, w, {.cursor = {60, 43}, .onScreen = true, .clicked = true});
    mouse(game, w, {.cursor = {6, 6}, .onScreen = true, .clicked = true});
    mouse(game, w, {.cursor = {80, 80}, .onScreen = true, .rightClicked = true});
    EXPECT_EQ(game.iconEditor.file, IconFileState::EXPORTING);
    EXPECT_EQ(game.iconEditor.libraryRow, IconMenuRow::EXPORT);
    EXPECT_TRUE(game.iconEditor.menuOpen);
    EXPECT_EQ(player.requests.size(), 1u);
    EXPECT_TRUE(player.keptSaved.empty());
    EXPECT_EQ(player.polls, 10) << "asked once a frame";
}

// A dialog closed without a file leaves the menu as it was.
TEST(IconEditor, ACancelledDialogLeavesTheMenuAsItWas) {
    for (const IconMenuRow row : {IconMenuRow::IMPORT, IconMenuRow::EXPORT}) {
        Player      player;
        const auto  w    = player.wiring();
        GameContext game = atLibraryRow(w, row);
        frame(game, w, {Action::Confirm});
        IconEditorState before = game.iconEditor;
        before.file            = IconFileState::NONE;
        game.screens.cursorVisible = false;
        player.answer = IconFileAnswer{.outcome = IconFileOutcome::CANCELLED};
        frame(game, w);
        EXPECT_EQ(game.iconEditor, before);
        EXPECT_EQ(game.audioCues.square, SquareSfxId::NONE);
        EXPECT_TRUE(game.screens.cursorVisible);
        EXPECT_TRUE(player.keptSaved.empty());
    }
}

// An icon read in raises the question where it goes, on `icon editor`, with nothing changed yet.
TEST(IconEditor, AnImportAsksWhereItGoes) {
    Player      player;
    const auto  w    = player.wiring();
    GameContext game = atLibraryRow(w, IconMenuRow::IMPORT);
    const IconEditorState before = game.iconEditor;
    frame(game, w, {Action::Confirm});
    player.answer = IconFileAnswer{.outcome = IconFileOutcome::DONE, .icon = stripes()};
    frame(game, w);
    EXPECT_EQ(game.iconEditor.file, IconFileState::IMPORT_WHERE);
    EXPECT_EQ(game.iconEditor.imported, stripes());
    EXPECT_FALSE(game.iconEditor.importToLibrary) << "it opens on icon editor";
    EXPECT_EQ(game.audioCues.square, SquareSfxId::CHANGE_SCREEN);
    EXPECT_TRUE(game.iconEditor.menuOpen);
    EXPECT_EQ(game.iconEditor.canvas, before.canvas);
    EXPECT_EQ(game.iconEditor.history, before.history);
    EXPECT_TRUE(player.kept.icons.empty());
    EXPECT_TRUE(player.openedAt.empty());

    frame(game, w, {Action::MenuDown});
    EXPECT_TRUE(game.iconEditor.importToLibrary);
    EXPECT_EQ(game.audioCues.square, SquareSfxId::TINK);
    frame(game, w, {Action::MenuDown});
    EXPECT_TRUE(game.iconEditor.importToLibrary);
    EXPECT_EQ(game.audioCues.square, SquareSfxId::NONE) << "already there";
    frame(game, w, {Action::MenuUp});
    EXPECT_FALSE(game.iconEditor.importToLibrary);
    EXPECT_EQ(game.iconEditor.file, IconFileState::IMPORT_WHERE);
}

namespace {

// The question up over `icon`, read in by `import icon`.
GameContext askedWhere(Player& player, const IconEditorWiring& w, const ProfileIcon& icon) {
    GameContext game = atLibraryRow(w, IconMenuRow::IMPORT);
    frame(game, w, {Action::Confirm});
    player.answer = IconFileAnswer{.outcome = IconFileOutcome::DONE, .icon = icon};
    frame(game, w);
    return game;
}

}  // namespace

// `icon editor`: the icon is the canvas, as a step undo takes back, kept nowhere, the menu down to show it.
TEST(IconEditor, ToTheEditorAnImportIsTheCanvasAsAStep) {
    for (const Action take : {Action::Confirm, Action::Start}) {
        Player      player;
        const auto  w    = player.wiring();
        GameContext game = askedWhere(player, w, stripes());
        game.iconEditor.saved   = game.iconEditor.canvas;  // nothing to ask about
        const ProfileIcon drawn = game.iconEditor.canvas;
        frame(game, w, {take});
        EXPECT_EQ(game.iconEditor.file, IconFileState::NONE);
        EXPECT_EQ(game.iconEditor.canvas, stripes());
        EXPECT_EQ(game.iconEditor.imported, blankProfileIcon());
        EXPECT_FALSE(game.iconEditor.menuOpen);
        EXPECT_EQ(game.audioCues.square, SquareSfxId::CHANGE_SCREEN);
        EXPECT_TRUE(player.kept.icons.empty()) << "kept nowhere";
        EXPECT_TRUE(player.keptSaved.empty());
        EXPECT_TRUE(player.openedAt.empty());
        EXPECT_TRUE(player.saved.empty()) << "the profile's icon waits for save";

        frame(game, w, {Action::Undo});
        EXPECT_EQ(game.iconEditor.canvas, drawn) << "undo takes the import back";
    }

    Player      player;
    const auto  w    = player.wiring();
    GameContext same = atLibraryRow(w, IconMenuRow::IMPORT);
    same.iconEditor.saved        = same.iconEditor.canvas;
    const IconEditorState before = same.iconEditor;
    frame(same, w, {Action::Confirm});
    player.answer = IconFileAnswer{.outcome = IconFileOutcome::DONE, .icon = before.canvas};
    frame(same, w);
    frame(same, w, {Action::Confirm});
    EXPECT_EQ(same.iconEditor.history, before.history) << "the same picture is no step";
    EXPECT_FALSE(same.iconEditor.menuOpen);
}

// `icon library` over a saved canvas: the icon is kept, saved, and the library's custom grid opens on it, nothing
// asked; the canvas is left alone.
TEST(IconEditor, ToTheLibraryAnImportIsKeptAndTheLibraryOpens) {
    Player      player;
    const auto  w    = player.wiring();
    GameContext game = askedWhere(player, w, stripes());
    game.iconEditor.saved   = game.iconEditor.canvas;
    const ProfileIcon drawn = game.iconEditor.canvas;
    frame(game, w, {Action::MenuDown});
    frame(game, w, {Action::Confirm});
    EXPECT_EQ(player.kept.icons, std::vector<ProfileIcon>{stripes()});
    ASSERT_EQ(player.keptSaved.size(), 1u);
    EXPECT_EQ(player.keptSaved[0], player.kept);
    EXPECT_EQ(player.openedAt, std::vector<ProfileIcon>{stripes()});
    EXPECT_EQ(game.iconEditor.file, IconFileState::NONE);
    EXPECT_EQ(game.iconEditor.canvas, drawn);

    Player held;
    held.kept.icons.push_back(stripes());
    const auto  hw    = held.wiring();
    GameContext again = askedWhere(held, hw, stripes());
    again.iconEditor.saved = again.iconEditor.canvas;
    frame(again, hw, {Action::MenuDown});
    frame(again, hw, {Action::Start});
    EXPECT_EQ(held.kept.icons.size(), 1u) << "held already: not kept twice";
    EXPECT_TRUE(held.keptSaved.empty());
    EXPECT_EQ(held.openedAt, std::vector<ProfileIcon>{stripes()}) << "the library opens on it all the same";

    Player     alone;
    auto       aw     = alone.wiring();
    aw.openCustomIconsAt = nullptr;
    GameContext stays = askedWhere(alone, aw, stripes());
    stays.iconEditor.saved = stays.iconEditor.canvas;
    frame(stays, aw, {Action::MenuDown});
    frame(stays, aw, {Action::Confirm});
    EXPECT_EQ(alone.kept.icons, std::vector<ProfileIcon>{stripes()});
    EXPECT_TRUE(stays.iconEditor.menuOpen) << "no library to open: the menu";
    EXPECT_EQ(stays.iconEditor.file, IconFileState::NONE);
    EXPECT_EQ(stays.audioCues.square, SquareSfxId::CHANGE_SCREEN);
}

// Either answer over a canvas not saved asks first, the editor's own unsaved question titled with the row: "no" and
// B return to where the import goes, still on the answer chosen, and "yes" takes the import there.
TEST(IconEditor, AnImportAsksFirstWhileTheCanvasIsNotSaved) {
    for (const bool toLibrary : {false, true}) {
        Player      player;
        const auto  w    = player.wiring();
        GameContext game = askedWhere(player, w, stripes());
        ASSERT_TRUE(sys::iconUnsaved(game.iconEditor));
        const ProfileIcon drawn = game.iconEditor.canvas;
        if (toLibrary) frame(game, w, {Action::MenuDown});

        for (const Action no : {Action::Confirm, Action::Back}) {
            frame(game, w, {Action::Confirm});
            EXPECT_EQ(game.iconEditor.question, IconEditorQuestion::IMPORT) << toLibrary;
            EXPECT_FALSE(game.iconEditor.answerYes) << "it opens on no";
            EXPECT_EQ(game.audioCues.square, SquareSfxId::CHANGE_SCREEN);
            EXPECT_EQ(game.iconEditor.file, IconFileState::IMPORT_WHERE) << "the import is held";
            EXPECT_EQ(game.iconEditor.canvas, drawn) << "nothing replaced yet";
            EXPECT_TRUE(player.kept.icons.empty());
            EXPECT_TRUE(player.openedAt.empty());
            frame(game, w, {no});
            EXPECT_EQ(game.iconEditor.question, IconEditorQuestion::NONE);
            EXPECT_EQ(game.iconEditor.file, IconFileState::IMPORT_WHERE) << "back to where the import goes";
            EXPECT_EQ(game.iconEditor.importToLibrary, toLibrary) << "still on the answer chosen";
            EXPECT_EQ(game.iconEditor.imported, stripes());
            EXPECT_EQ(game.iconEditor.canvas, drawn);
        }

        frame(game, w, {Action::Confirm});
        frame(game, w, {Action::MenuRight});
        frame(game, w, {Action::Confirm});
        EXPECT_EQ(game.iconEditor.question, IconEditorQuestion::NONE);
        EXPECT_EQ(game.iconEditor.file, IconFileState::NONE);
        if (toLibrary) {
            EXPECT_EQ(player.kept.icons, std::vector<ProfileIcon>{stripes()});
            EXPECT_EQ(player.openedAt, std::vector<ProfileIcon>{stripes()});
            EXPECT_EQ(game.iconEditor.canvas, drawn);
        } else {
            EXPECT_EQ(game.iconEditor.canvas, stripes());
            EXPECT_FALSE(game.iconEditor.menuOpen);
            EXPECT_TRUE(player.kept.icons.empty());
            EXPECT_TRUE(player.openedAt.empty());
            frame(game, w, {Action::Undo});
            EXPECT_EQ(game.iconEditor.canvas, drawn) << "undo takes it back";
        }
    }

    // Back on the question where the import goes, after a "no", B there still imports nothing.
    Player      other;
    const auto  ow    = other.wiring();
    GameContext again = askedWhere(other, ow, stripes());
    const ProfileIcon drawn = again.iconEditor.canvas;
    frame(again, ow, {Action::Confirm});
    frame(again, ow, {Action::Back});
    frame(again, ow, {Action::Back});
    EXPECT_EQ(again.iconEditor.file, IconFileState::NONE);
    EXPECT_TRUE(again.iconEditor.menuOpen);
    EXPECT_EQ(again.iconEditor.canvas, drawn);
    EXPECT_TRUE(other.kept.icons.empty());
    EXPECT_TRUE(other.openedAt.empty());
}

// B or the right button: back to the menu, its cursor on `import icon`, nothing imported.
TEST(IconEditor, GoingBackFromTheQuestionImportsNothing) {
    for (int way = 0; way < 2; ++way) {
        Player      player;
        const auto  w    = player.wiring();
        GameContext game = askedWhere(player, w, stripes());
        const ProfileIcon drawn = game.iconEditor.canvas;
        frame(game, w, {Action::MenuDown});
        if (way == 0) {
            frame(game, w, {Action::Back});
        } else {
            mouse(game, w, {.cursor = {80, 20}, .onScreen = true, .rightClicked = true});
        }
        EXPECT_EQ(game.iconEditor.file, IconFileState::NONE) << way;
        EXPECT_TRUE(game.iconEditor.menuOpen) << way;
        EXPECT_EQ(game.iconEditor.libraryRow, IconMenuRow::IMPORT) << way;
        EXPECT_EQ(game.iconEditor.canvas, drawn) << way;
        EXPECT_EQ(game.audioCues.square, SquareSfxId::CHANGE_SCREEN) << way;
        EXPECT_TRUE(player.kept.icons.empty()) << way;
        EXPECT_TRUE(player.openedAt.empty()) << way;
    }
}

// The mouse moves the question's cursor onto an answer, and a click gives it.
TEST(IconEditor, TheQuestionTakesTheMouse) {
    Player      player;
    const auto  w    = player.wiring();
    GameContext game = askedWhere(player, w, stripes());
    game.iconEditor.saved = game.iconEditor.canvas;
    mouse(game, w, {.cursor = {60, 106}, .onScreen = true});
    EXPECT_TRUE(game.iconEditor.importToLibrary);
    EXPECT_EQ(game.audioCues.square, SquareSfxId::NONE) << "the mouse cues nothing";
    mouse(game, w, {.cursor = {150, 90}, .onScreen = true});
    EXPECT_FALSE(game.iconEditor.importToLibrary) << "the answer's whole width";
    mouse(game, w, {.cursor = {150, 90}, .onScreen = true, .clicked = true});
    EXPECT_EQ(game.iconEditor.canvas, stripes()) << "a click on icon editor";

    GameContext toLibrary = askedWhere(player, w, iconWith(2));
    toLibrary.iconEditor.saved = toLibrary.iconEditor.canvas;
    mouse(toLibrary, w, {.cursor = {20, 115}, .onScreen = true, .clicked = true});
    ASSERT_EQ(player.openedAt.size(), 1u) << "a click on icon library";
    EXPECT_EQ(player.openedAt.back(), iconWith(2));

    EXPECT_EQ(sys::stackedAnswerAt(0, 80), false);
    EXPECT_EQ(sys::stackedAnswerAt(159, 99), false);
    EXPECT_EQ(sys::stackedAnswerAt(0, 100), true);
    EXPECT_EQ(sys::stackedAnswerAt(159, 119), true);
    EXPECT_FALSE(sys::stackedAnswerAt(80, 79).has_value());
    EXPECT_FALSE(sys::stackedAnswerAt(80, 120).has_value());
    EXPECT_FALSE(sys::stackedAnswerAt(160, 90).has_value());
}

// A file that holds no icon shows the notice, and every way out returns to the menu on `import icon`.
TEST(IconEditor, AFailedImportShowsTheNoticeUntilAnyPress) {
    const std::array<PointerState, 2> clicks{
        PointerState{.cursor = {80, 80}, .onScreen = true, .clicked = true},
        PointerState{.cursor = {80, 80}, .onScreen = true, .rightClicked = true},
    };
    for (int way = 0; way < 6; ++way) {
        Player      player;
        const auto  w    = player.wiring();
        GameContext game = atLibraryRow(w, IconMenuRow::IMPORT);
        frame(game, w, {Action::Confirm});
        player.answer = IconFileAnswer{.outcome = IconFileOutcome::FAILED};
        frame(game, w);
        ASSERT_EQ(game.iconEditor.file, IconFileState::IMPORT_FAILED);
        EXPECT_EQ(game.audioCues.square, SquareSfxId::CHANGE_SCREEN);
        EXPECT_TRUE(game.iconEditor.menuOpen);

        frame(game, w);
        frame(game, w, {Action::MenuDown});
        EXPECT_EQ(game.iconEditor.file, IconFileState::IMPORT_FAILED) << "it waits for a press";

        game.iconEditor.libraryRow = IconMenuRow::EXPORT;
        switch (way) {
            case 0: frame(game, w, {Action::Confirm}); break;
            case 1: frame(game, w, {Action::Back}); break;
            case 2: frame(game, w, {Action::Start}); break;
            case 3: frame(game, w, {Action::LeaveField}); break;
            default: mouse(game, w, clicks[static_cast<std::size_t>(way - 4)]); break;
        }
        EXPECT_EQ(game.iconEditor.file, IconFileState::NONE) << way;
        EXPECT_TRUE(game.iconEditor.menuOpen) << way;
        EXPECT_EQ(game.iconEditor.menuPage, IconMenuPage::SECOND) << way;
        EXPECT_EQ(game.iconEditor.libraryRow, IconMenuRow::IMPORT) << way;
        EXPECT_EQ(game.audioCues.square, SquareSfxId::CHANGE_SCREEN) << way;
        EXPECT_EQ(player.requests.size(), 1u) << "the press only closes the notice";
        EXPECT_TRUE(player.keptSaved.empty());
    }
}

// An export written is announced with the menu up; one that failed shows nothing.
TEST(IconEditor, AnExportIsAnnouncedAndAFailedOneShowsNothing) {
    for (const IconFileOutcome outcome : {IconFileOutcome::DONE, IconFileOutcome::FAILED}) {
        Player      player;
        const auto  w    = player.wiring();
        GameContext game = atLibraryRow(w, IconMenuRow::EXPORT);
        const ProfileIcon canvas = game.iconEditor.canvas;
        frame(game, w, {Action::Confirm});
        player.answer = IconFileAnswer{.outcome = outcome};
        frame(game, w);
        EXPECT_EQ(game.iconEditor.file, IconFileState::NONE);
        EXPECT_TRUE(game.iconEditor.menuOpen);
        EXPECT_EQ(game.iconEditor.canvas, canvas);
        EXPECT_EQ(game.audioCues.square,
                  outcome == IconFileOutcome::DONE ? SquareSfxId::TINK : SquareSfxId::NONE);
    }
}

// With no host to open a dialog, neither row does anything.
TEST(IconEditor, WithNoDialogTheFileRowsDoNothing) {
    Player player;
    auto   w = player.wiring();
    w.openFile = nullptr;
    for (const IconMenuRow row : {IconMenuRow::IMPORT, IconMenuRow::EXPORT}) {
        GameContext           game   = atLibraryRow(w, row);
        const IconEditorState before = game.iconEditor;
        frame(game, w, {Action::Confirm});
        EXPECT_EQ(game.iconEditor, before);
        EXPECT_EQ(game.audioCues.square, SquareSfxId::NONE);
    }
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
    atlas.transparentChecker = static_cast<retropp::PaletteId>(9100);
    atlas.previewShades = kirpich::render::kShadeRamps[8];
    atlas.palettes[kRamp].fontSprite    = static_cast<retropp::PaletteId>(4003);
    atlas.palettes[kRamp].fontSpriteDim = static_cast<retropp::PaletteId>(7003);
    return atlas;
}

const kirpich::render::TileAtlas kAtlas = makeAtlas();

kirpich::render::Layers screenOf(const IconEditorState& ui, bool blinkOn = true,
                                 const kirpich::CustomIcons* custom = nullptr) {
    return kirpich::render::IconEditorScreen(ui, blinkOn, kAtlas, kRamp, custom,
                                              retropp::ControllerType::PlayStation);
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
        const bool transparent = ui.canvas[i] == kirpich::kTransparentPixel;
        EXPECT_EQ(tiles.cells[i].palette, transparent ? kAtlas.transparentChecker : kAtlas.preview)
            << i << ": a transparent pixel is the checkerboard, grey and white in every palette";
    }
    EXPECT_EQ(tiles.cells[at(0, 0)].palette, kAtlas.preview);
    EXPECT_EQ(tiles.cells[at(1, 0)].palette, kAtlas.transparentChecker) << "a blank pixel";
    EXPECT_LT(canvas.z, layers[2].z);
}

// The outer ring is the shade the cursor carries and the inner one the palette's far end; carrying transparent,
// the outer ring is the checkerboard's grey.
TEST(IconEditor, TheCursorCarriesItsShade) {
    const ShadeRamp&                    ramp = kAtlas.previewShades;
    const std::array<retropp::Rgba8, 5> outer{ramp.darkest, ramp.dark, ramp.light, ramp.lightest,
                                              kirpich::render::kCheckerGrey};
    const std::array<retropp::Rgba8, 5> inner{ramp.lightest, ramp.lightest, ramp.darkest, ramp.darkest,
                                              ramp.darkest};
    for (std::uint8_t shade = 0; shade < 5; ++shade) {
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
    for (const IconTool tool : {IconTool::PENCIL, IconTool::DROPPER, IconTool::FILL}) {
        const bool grid = tool == IconTool::DROPPER;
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

// The title's underline, an icon wide, in the gap between the bucket and the palette.
TEST(IconEditor, ALineSetsTheToolsApartFromTheOptions) {
    const auto content = spritesOf(screenOf({})[2]);
    for (const int x : {136, 144}) {
        EXPECT_TRUE(std::any_of(content.begin(), content.end(), [x](const retropp::Sprite& s) {
            return s.tile == kirpich::render::kUnderlineCell && s.atlas == kAtlas.glyphExtras && s.x == x &&
                   s.y == 83;
        })) << x;
    }
    EXPECT_EQ(std::count_if(content.begin(), content.end(),
                            [](const retropp::Sprite& s) {
                                return s.atlas == kAtlas.glyphExtras &&
                                       s.tile == kirpich::render::kUnderlineCell;
                            }),
              2);
}

// The grid is a layer of its own between the canvas and everything over it: one tile a pixel of the icon, inked in
// the end of the canvas's palette far from that pixel's shade.
TEST(IconEditor, TheGridRulesEveryPixelInAContrastingShade) {
    IconEditorState ui;
    for (std::size_t i = 0; i < 5; ++i) ui.canvas[i] = static_cast<std::uint8_t>(i);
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
    // Transparent, shown in the two light shades, is ruled in the darkest as they are.
    const std::array<int, 5> ink{first + 3, first + 3, first, first, first};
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

// The pencil's tip, what the dropper holds and the bucket's paint are the shade a press would lay down, in the canvas's palette, whichever
// tool is in use.
TEST(IconEditor, ThePencilsTipAndThePaintAreTheShadeInHand) {
    const ShadeRamp&                    ramp = kAtlas.previewShades;
    const std::array<retropp::Rgba8, 4> shades{ramp.darkest, ramp.dark, ramp.light, ramp.lightest};
    for (const IconTool tool : {IconTool::PENCIL, IconTool::DROPPER, IconTool::FILL}) {
        for (std::uint8_t shade = 0; shade < 4; ++shade) {
            const auto regions = screenOf({.shade = shade, .tool = tool}, false)[2].regions;
            for (int i = 0; i < 10; ++i) {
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

// Carrying transparent, the same parts are the canvas's grey and white, a pixel each and alternating, so the
// tools show what a press would lay down.
TEST(IconEditor, TheToolsShowTransparentAsTheCanvasDoes) {
    const auto regions = screenOf({.shade = kirpich::kTransparentPixel}, false)[2].regions;
    std::size_t paint = 0;
    std::size_t grey  = 0;
    for (const retropp::Region& r : regions) {
        if (!std::string_view{r.key.value}.starts_with("icon-paint-")) continue;
        ++paint;
        const retropp::Rgba8 fill = r.effects[0].fill;
        EXPECT_TRUE(fill == kirpich::render::kCheckerGrey || fill == kirpich::render::kCheckerWhite) << r.key.value;
        if (fill == kirpich::render::kCheckerGrey) ++grey;
    }
    EXPECT_EQ(paint, 36u) << "every pixel of the ten parts";
    EXPECT_GT(grey, 0u);
    EXPECT_LT(grey, paint) << "both colors";

    // The pencil's tip starts at its first pixel, (139, 27): an even sum of its place in the icon, (3, 11), so grey.
    const auto* tip = regionNamed(regions, "icon-paint-0-3-11");
    ASSERT_NE(tip, nullptr);
    EXPECT_EQ(tip->shape.points[0].x, 139);
    EXPECT_EQ(tip->shape.points[0].y, 27);
    EXPECT_EQ(tip->effects[0].fill, kirpich::render::kCheckerGrey);
    const auto* next = regionNamed(regions, "icon-paint-0-4-11");
    ASSERT_NE(next, nullptr);
    EXPECT_EQ(next->effects[0].fill, kirpich::render::kCheckerWhite);
}

// Every icon's four sprites name the four quarters of its own art.
TEST(IconEditor, EachToolIconIsItsOwnPicture) {
    const auto sheet = kirpich::render::glyphExtraSheet();
    const std::array arts{&kirpich::render::kPencilArt, &kirpich::render::kDropperArt,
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
    const auto      star = Glyphs("*", 124, 4, 8, kAtlas, kRamp);
    EXPECT_TRUE(drawn(spritesOf(screenOf(ui)[2]), Glyphs("icon editor", 36, 4, 8, kAtlas, kRamp)));
    EXPECT_FALSE(drawn(spritesOf(screenOf(ui)[2]), star));
    ui.canvas[0] = 0;
    EXPECT_TRUE(drawn(spritesOf(screenOf(ui)[2]), star));
}

TEST(IconEditor, TheMenuDimsWhatHasNothingToDo) {
    IconEditorState ui{.menuOpen = true, .menuRow = IconMenuRow::REVERT};
    auto            layers = screenOf(ui);
    ASSERT_EQ(layers.size(), 2u) << "the menu takes the screen";
    auto content = spritesOf(layers[1]);
    EXPECT_TRUE(drawn(content, Glyphs("icon editor", 36, 16, 8, kAtlas, kRamp)));
    EXPECT_TRUE(drawn(content, Glyphs("edit", 24, 32, 8, kAtlas, kRamp)));
    EXPECT_TRUE(drawn(content, DimGlyphs("undo", 40, 43, 8, kAtlas, kRamp)));
    EXPECT_TRUE(drawn(content, DimGlyphs("redo", 40, 54, 8, kAtlas, kRamp)));
    EXPECT_TRUE(drawn(content, DimGlyphs("clear", 40, 65, 8, kAtlas, kRamp))) << "every pixel transparent";
    EXPECT_TRUE(drawn(content, Glyphs("file", 24, 78, 8, kAtlas, kRamp)));
    EXPECT_TRUE(drawn(content, DimGlyphs("save", 40, 89, 8, kAtlas, kRamp)));
    EXPECT_TRUE(drawn(content, DimGlyphs("revert", 40, 100, 8, kAtlas, kRamp)));
    EXPECT_TRUE(drawn(content, Glyphs("exit", 40, 111, 8, kAtlas, kRamp)));
    EXPECT_TRUE(drawn(content, Glyphs("help", 24, 124, 8, kAtlas, kRamp)));
    EXPECT_TRUE(drawn(content, Glyphs("controls", 40, 135, 8, kAtlas, kRamp)));
    EXPECT_TRUE(drawn(content, Glyphs("-", 24, 100, 8, kAtlas, kRamp))) << "the cursor";
    EXPECT_FALSE(drawn(spritesOf(screenOf(ui, false)[1]), Glyphs("-", 24, 100, 8, kAtlas, kRamp)));

    ui.canvas[0] = 0;
    ui.history   = {blankProfileIcon()};
    ui.undone    = {blankProfileIcon()};
    content      = spritesOf(screenOf(ui)[1]);
    EXPECT_TRUE(drawn(content, Glyphs("undo", 40, 43, 8, kAtlas, kRamp)));
    EXPECT_TRUE(drawn(content, Glyphs("redo", 40, 54, 8, kAtlas, kRamp)));
    EXPECT_TRUE(drawn(content, Glyphs("clear", 40, 65, 8, kAtlas, kRamp)));
    EXPECT_TRUE(drawn(content, Glyphs("save", 40, 89, 8, kAtlas, kRamp)));
    EXPECT_TRUE(drawn(content, Glyphs("revert", 40, 100, 8, kAtlas, kRamp)));
    EXPECT_TRUE(drawn(content, Glyphs("*", 124, 16, 8, kAtlas, kRamp)));
}

TEST(IconEditor, TheFirstPagePointsToTheSecond) {
    const auto content = spritesOf(screenOf({.menuOpen = true})[1]);
    const auto right   = std::find_if(content.begin(), content.end(),
                                      [](const retropp::Sprite& s) { return s.key.value == "icon-menu-right"; });
    ASSERT_NE(right, content.end());
    EXPECT_EQ(right->x, 140);
    EXPECT_EQ(right->y, 16);
    EXPECT_FALSE(right->flipX);
    EXPECT_TRUE(std::none_of(content.begin(), content.end(),
                             [](const retropp::Sprite& s) { return s.key.value == "icon-menu-left"; }));
}

TEST(IconEditor, TheSecondPageIsTheLibrarysRows) {
    IconEditorState ui{.canvas = face(), .menuOpen = true, .menuPage = IconMenuPage::SECOND};
    CustomIcons     kept;
    auto            content = spritesOf(screenOf(ui, true, &kept)[1]);
    EXPECT_TRUE(drawn(content, Glyphs("icon editor", 36, 16, 8, kAtlas, kRamp)));
    EXPECT_TRUE(drawn(content, Glyphs("library", 24, 32, 8, kAtlas, kRamp)));
    EXPECT_TRUE(drawn(content, Glyphs("save to library", 40, 43, 8, kAtlas, kRamp)));
    EXPECT_TRUE(drawn(content, Glyphs("import icon", 40, 54, 8, kAtlas, kRamp)));
    EXPECT_TRUE(drawn(content, Glyphs("export icon", 40, 65, 8, kAtlas, kRamp)));
    EXPECT_TRUE(drawn(content, Glyphs("-", 24, 43, 8, kAtlas, kRamp))) << "the cursor";
    EXPECT_FALSE(drawn(content, Glyphs("edit", 24, 32, 8, kAtlas, kRamp))) << "the first page is not drawn";
    const auto left = std::find_if(content.begin(), content.end(),
                                   [](const retropp::Sprite& s) { return s.key.value == "icon-menu-left"; });
    ASSERT_NE(left, content.end());
    EXPECT_EQ(left->x, 20);
    EXPECT_EQ(left->y, 16);
    EXPECT_TRUE(left->flipX);
    EXPECT_TRUE(std::none_of(content.begin(), content.end(),
                             [](const retropp::Sprite& s) { return s.key.value == "icon-menu-right"; }));

    kept.icons.push_back(face());
    content = spritesOf(screenOf(ui, true, &kept)[1]);
    EXPECT_TRUE(drawn(content, DimGlyphs("save to library", 40, 43, 8, kAtlas, kRamp)))
        << "the canvas is kept already";
    EXPECT_TRUE(drawn(spritesOf(screenOf(ui)[1]), DimGlyphs("save to library", 40, 43, 8, kAtlas, kRamp)))
        << "nothing wired";
    EXPECT_TRUE(drawn(spritesOf(screenOf(ui)[1]), Glyphs("import icon", 40, 54, 8, kAtlas, kRamp)))
        << "the editor takes an import with nothing wired";
    EXPECT_TRUE(drawn(spritesOf(screenOf(ui)[1]), Glyphs("export icon", 40, 65, 8, kAtlas, kRamp)))
        << "export needs no library";
    CustomIcons many;
    for (std::size_t i = 0; i < 40; ++i) {
        ProfileIcon other = blankProfileIcon();
        other[i]          = 0;
        many.icons.push_back(other);
    }
    content = spritesOf(screenOf(ui, true, &many)[1]);
    EXPECT_TRUE(drawn(content, Glyphs("import icon", 40, 54, 8, kAtlas, kRamp))) << "there is no limit";
    EXPECT_TRUE(drawn(content, Glyphs("export icon", 40, 65, 8, kAtlas, kRamp)));
    CustomIcons none;
    ui.canvas = blankProfileIcon();
    EXPECT_TRUE(drawn(spritesOf(screenOf(ui, true, &none)[1]), DimGlyphs("save to library", 40, 43, 8, kAtlas, kRamp)))
        << "a blank canvas";
}

// While a file row's dialog is up over the window, the menu stays drawn as it stands.
TEST(IconEditor, WhileADialogIsUpTheMenuIsDrawn) {
    for (const IconFileState file : {IconFileState::IMPORTING, IconFileState::EXPORTING}) {
        IconEditorState ui{.menuOpen = true, .menuPage = IconMenuPage::SECOND, .libraryRow = IconMenuRow::EXPORT};
        ui.file           = file;
        const auto layers = screenOf(ui);
        ASSERT_EQ(layers.size(), 2u);
        EXPECT_EQ(std::string_view{layers[1].key.value}, "icon-editor-menu");
        EXPECT_TRUE(drawn(spritesOf(layers[1]), Glyphs("-", 24, 65, 8, kAtlas, kRamp))) << "the cursor stays";
    }
}

// The notice that a file could not be read: the warning icon at the left, COULD NOT READ over THAT ICON beside it.
TEST(IconEditor, TheImportNoticeIsTheWarningAndTwoLines) {
    IconEditorState ui{.menuOpen = true, .menuPage = IconMenuPage::SECOND, .libraryRow = IconMenuRow::IMPORT};
    ui.file           = IconFileState::IMPORT_FAILED;
    const auto layers = screenOf(ui);
    ASSERT_EQ(layers.size(), 2u);
    EXPECT_EQ(std::string_view{layers[0].key.value}, "icon-editor-backdrop");
    EXPECT_EQ(std::string_view{layers[1].key.value}, "icon-editor-notice");
    const auto content = spritesOf(layers[1]);
    for (const std::string_view key : {"link-warn-tl", "link-warn-tr", "link-warn-bl", "link-warn-br"}) {
        EXPECT_TRUE(std::any_of(content.begin(), content.end(),
                                [key](const retropp::Sprite& s) { return s.key.value == key; }))
            << key;
    }
    const auto icon = std::find_if(content.begin(), content.end(),
                                   [](const retropp::Sprite& s) { return s.key.value == "link-warn-tl"; });
    ASSERT_NE(icon, content.end());
    EXPECT_EQ(icon->x, 16);
    EXPECT_EQ(icon->y, 56);
    EXPECT_TRUE(drawn(content, Glyphs("could not read", 40, 56, 8, kAtlas, kRamp)));
    EXPECT_TRUE(drawn(content, Glyphs("that icon", 40, 68, 8, kAtlas, kRamp)));
    EXPECT_FALSE(drawn(content, Glyphs("import icon", 40, 54, 8, kAtlas, kRamp))) << "the menu is not drawn";
    EXPECT_EQ(content.size(), 4u + 12u + 8u) << "the icon's four quarters and the letters; a space draws nothing";
}

// The question an icon read in raises: IMPORT ICON over IMPORT WHERE?, and its two answers stacked at the menu's
// columns, the cursor before the one it is on.
TEST(IconEditor, TheImportQuestionStacksItsAnswers) {
    IconEditorState ui{.menuOpen = true, .menuPage = IconMenuPage::SECOND, .libraryRow = IconMenuRow::IMPORT};
    ui.file            = IconFileState::IMPORT_WHERE;
    ui.importToLibrary = true;
    const auto layers  = screenOf(ui);
    ASSERT_EQ(layers.size(), 2u);
    EXPECT_EQ(std::string_view{layers[0].key.value}, "icon-editor-backdrop");
    EXPECT_EQ(std::string_view{layers[1].key.value}, "icon-editor-question");
    const auto content = spritesOf(layers[1]);
    // The title and the question centered on the shared question's cells, as every question's are.
    EXPECT_TRUE(drawn(content, Glyphs("import icon", 32, 16, 8, kAtlas, kRamp)));
    EXPECT_TRUE(drawn(content, Glyphs("import where?", 24, 40, 8, kAtlas, kRamp)));
    EXPECT_TRUE(drawn(content, Glyphs("icon editor", 40, 88, 8, kAtlas, kRamp)));
    EXPECT_TRUE(drawn(content, Glyphs("icon library", 40, 104, 8, kAtlas, kRamp)));
    EXPECT_TRUE(drawn(content, Glyphs("-", 24, 104, 8, kAtlas, kRamp))) << "the cursor on icon library";
    EXPECT_FALSE(drawn(content, Glyphs("-", 24, 88, 8, kAtlas, kRamp)));
    EXPECT_FALSE(drawn(spritesOf(screenOf(ui, false)[1]), Glyphs("-", 24, 104, 8, kAtlas, kRamp))) << "it blinks";
    ui.importToLibrary = false;
    EXPECT_TRUE(drawn(spritesOf(screenOf(ui)[1]), Glyphs("-", 24, 88, 8, kAtlas, kRamp)));
}

// The question before an import leaves an unsaved canvas is the unsaved one, titled with `import icon`.
TEST(IconEditor, TheImportsUnsavedQuestionIsTitledWithItsRow) {
    IconEditorState ui{.menuOpen = true, .menuPage = IconMenuPage::SECOND, .libraryRow = IconMenuRow::IMPORT,
                       .question = IconEditorQuestion::IMPORT};
    ui.file           = IconFileState::IMPORT_WHERE;
    const auto layers = screenOf(ui);
    ASSERT_EQ(layers.size(), 2u);
    EXPECT_EQ(std::string_view{layers[1].key.value}, "icon-editor-question");
    const auto want     = kirpich::render::YesNoQuestion("expected", "import icon", "your icon is", "not saved", false,
                                                         true, kAtlas, kRamp);
    const auto question = spritesOf(want);
    EXPECT_TRUE(drawn(spritesOf(layers[1]), {question.begin(), question.end()}));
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

// `clear`'s question is the shared one, titled with its row and saying what it does.
TEST(IconEditor, TheClearQuestionSaysWhatItDoes) {
    const auto layers = screenOf({.menuOpen = true, .question = IconEditorQuestion::CLEAR, .answerYes = false});
    ASSERT_EQ(layers.size(), 2u);
    const auto content  = spritesOf(layers[1]);
    const auto expected = spritesOf(kirpich::render::YesNoQuestion("expected", "clear", "erase", "the canvas", false,
                                                                   true, kAtlas, kRamp));
    EXPECT_EQ(content.size(), expected.size());
    EXPECT_TRUE(drawn(content, expected));
}

// The page takes the screen. The shoulders carry the names printed on the pad in hand, and what closes the page
// blinks under the list.
TEST(IconEditor, TheControlsPageListsEveryButton) {
    const auto layers = screenOf({.menuOpen = true, .help = kirpich::IconHelp::FROM_MENU});
    ASSERT_EQ(layers.size(), 2u);
    const auto content = spritesOf(layers[1]);
    struct Row {
        std::string_view name, does;
    };
    const std::array<Row, 10> rows{{{"d-pad", "move"}, {"a", "use tool"}, {"b", "next shade"},
                                    {"select", "toolbar"}, {"", "palette"}, {"start", "menu"},
                                    {"l1", "undo"}, {"r1", "redo"}, {"click", "use tool"},
                                    {"r-click", "next shade"}}};
    EXPECT_TRUE(drawn(content, Glyphs("controls", 48, 4, 8, kAtlas, kRamp)));
    for (std::size_t i = 0; i < rows.size(); ++i) {
        const int y = 19 + 11 * static_cast<int>(i);
        if (!rows[i].name.empty()) {
            EXPECT_TRUE(drawn(content, Glyphs(rows[i].name, 8, y, 8, kAtlas, kRamp))) << rows[i].name;
        }
        EXPECT_TRUE(drawn(content, Glyphs(rows[i].does, 76, y, 8, kAtlas, kRamp))) << rows[i].does;
    }
    EXPECT_TRUE(drawn(content, Glyphs("b back", 56, 133, 8, kAtlas, kRamp)));

    const IconEditorState first{.help = kirpich::IconHelp::FIRST_TIME};
    const auto            press = Glyphs("a continue", 40, 133, 8, kAtlas, kRamp);
    EXPECT_TRUE(drawn(spritesOf(screenOf(first)[1]), press));
    EXPECT_FALSE(drawn(spritesOf(screenOf(first, false)[1]), press));
}

TEST(IconEditor, AHeldPaletteReadsDmg) {
    IconEditorState ui{.preview = PaletteChoice{.value = 1}, .paletteHeld = true};
    auto            content = spritesOf(screenOf(ui)[2]);
    EXPECT_TRUE(drawn(content, Glyphs("dmg", 132, 112, 8, kAtlas, kRamp)));
    EXPECT_TRUE(drawn(content, kirpich::render::ToolIcon(SidebarItem::PALETTE, false, 136, 88, kAtlas, kRamp)));
    ui.paletteHeld = false;
    content        = spritesOf(screenOf(ui)[2]);
    EXPECT_TRUE(drawn(content, Glyphs("2", 140, 112, 8, kAtlas, kRamp)));
    EXPECT_TRUE(drawn(content, kirpich::render::ToolIcon(SidebarItem::PALETTE, true, 136, 88, kAtlas, kRamp)));
}

// The menu's button is the mouse's alone. The arrows are always there, dim with no step that way, and the redo is the
// undo mirrored.
TEST(IconEditor, TheHeadingDrawsItsButtons) {
    const auto button = [](const IconEditorState& ui, std::string_view key) -> std::optional<retropp::Sprite> {
        for (const retropp::Sprite& s : spritesOf(screenOf(ui)[2])) {
            if (s.key.value == key) return s;
        }
        return std::nullopt;
    };
    EXPECT_FALSE(button({}, "icon-button-menu").has_value());
    EXPECT_FALSE(button({.mouseHere = true}, "back-button").has_value());
    const auto menu = button({.mouseHere = true}, "icon-button-menu");
    ASSERT_TRUE(menu.has_value());
    EXPECT_EQ(menu->x, 4);
    EXPECT_EQ(menu->y, 4);
    EXPECT_EQ(menu->tile, kirpich::render::kMenuButtonCell);

    const auto& set = kAtlas.palettes[kRamp];
    for (const bool back : {true, false}) {
        IconEditorState ui;
        (back ? ui.history : ui.undone).push_back(blankProfileIcon());
        const auto undo = button(ui, "icon-button-undo");
        const auto redo = button(ui, "icon-button-redo");
        ASSERT_TRUE(undo && redo);
        EXPECT_EQ(undo->x, 134);
        EXPECT_EQ(redo->x, 146);
        EXPECT_EQ(undo->tile, redo->tile);
        EXPECT_FALSE(undo->flipX);
        EXPECT_TRUE(redo->flipX);
        EXPECT_EQ(undo->palette, back ? set.fontSprite : set.fontSpriteDim);
        EXPECT_EQ(redo->palette, back ? set.fontSpriteDim : set.fontSprite);
    }
}

// The open menu has a back arrow exactly where the menu's button was, while there is a mouse to click it.
TEST(IconEditor, TheMenuHasABackArrowWhereItsButtonWas) {
    const auto keyed = [](const std::vector<retropp::Sprite>& content, std::string_view key) {
        return std::find_if(content.begin(), content.end(),
                            [key](const retropp::Sprite& s) { return s.key.value == key; });
    };
    const auto editor = spritesOf(screenOf({.mouseHere = true})[2]);
    const auto menu   = spritesOf(screenOf({.mouseHere = true, .menuOpen = true})[1]);
    const auto opens  = keyed(editor, "icon-button-menu");
    const auto back   = keyed(menu, "back-button");
    ASSERT_NE(opens, editor.end());
    ASSERT_NE(back, menu.end());
    EXPECT_EQ(back->x, opens->x);
    EXPECT_EQ(back->y, opens->y);
    EXPECT_EQ(back->tile, kirpich::render::kBackArrowCell);
    EXPECT_EQ(keyed(menu, "icon-button-menu"), menu.end());

    const auto noMouse = spritesOf(screenOf({.menuOpen = true})[1]);
    EXPECT_EQ(keyed(noMouse, "back-button"), noMouse.end());
}
