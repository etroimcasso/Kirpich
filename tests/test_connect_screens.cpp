// The connect screens - behavioral tests over their logic (src/render/screens/connect/connect.h) and
// their pictures (src/render/screens/connect/screen.h).
//
// Device-free. The logic reaches the network only through its wiring, so every case drives the
// handlers with stand-ins that record what they were asked and answer what the case needs; no socket
// is opened. The pictures are pure functions over the screens' state, so the atlas is a plain value
// with distinguishable handles. The screens are the port's own, so every asserted value comes from
// their stated behavior.

#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <map>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

#include <kirpich/action.h>
#include <kirpich/game_state.h>
#include <kirpich/serial_role.h>

#include "data/sfx.h"
#include "render/components/glyphs.h"
#include "render/components/notice_lines.h"
#include "render/glyph_extras.h"
#include "render/screens/connect/connect.h"
#include "render/screens/connect/screen.h"
#include "render/screens/connect/status_line.h"
#include "render/tile_atlas.h"
#include "retropp/input.h"
#include "state/controls.h"
#include "systems/controls.h"
#include "render/screens/connect/layout.h"
#include "systems/game_context.h"
#include "systems/game_state_dispatcher.h"
#include "systems/input.h"
#include "systems/link_discovery.h"
#include "systems/serial_link.h"
#include "systems/settings_screen.h"  // kScreenBlinkFrames
#include "systems/number_entry.h"
#include "systems/text_field.h"
#include "systems/text_input.h"
#include "two_player_test_support.h"  // standInProfile
#include "state/platform.h"

namespace {

namespace net = retropp::net;
namespace sys = kirpich::systems;
using kirpich::Action;
using kirpich::ConnectDirectRow;
using kirpich::ConnectMenuRow;
using kirpich::ConnectSearchRow;
using kirpich::ConnectStatus;
using kirpich::FoundHost;
using kirpich::GameRulesRow;
using kirpich::GameState;
using kirpich::HostSetupRow;
using kirpich::SerialRole;
using kirpich::SquareSfxId;
using sys::ConnectWiring;
using sys::GameContext;

// The stand-in network: what each seam was asked, and what it answers.
struct Probe {
    std::optional<sys::HostStarted> hostAnswer = sys::HostStarted{.port = 52011};
    bool                            searchAnswer = true;
    std::optional<FoundHost>        heardAnswer{};
    net::Status                     dialAnswer = net::Status::Ok;

    int         hosted = 0, stoppedHosting = 0, announced = 0, searches = 0, searchesStopped = 0,
        cancels = 0, approved = 0, declined = 0, confirmed = 0;
    std::string hostPassword;
    int         hostPort = -1;  // the port the last host call asked for; -1 before one
    int         roomsHosted = 0;
    int         roomMax     = -1;  // the most players the last room was asked to seat
    std::optional<kirpich::RoomKind> roomKind{};  // the mode the last room was asked to run
    int         roomGames   = -1;  // and its games

    struct Dial {
        std::string   host;
        std::uint16_t port = 0;
        std::string   password;
    };
    std::vector<Dial> dials;

    ConnectWiring wiring() {
        return ConnectWiring{
            .host =
                [this](std::string_view password, std::uint16_t port) {
                    ++hosted;
                    hostPassword = std::string{password};
                    hostPort     = port;
                    return hostAnswer;
                },
            .hostRoom =
                [this](std::string_view password, std::uint16_t port, int maxPlayers, kirpich::RoomKind kind,
                       int games) {
                    ++roomsHosted;
                    hostPassword = std::string{password};
                    hostPort     = port;
                    roomMax      = maxPlayers;
                    roomKind     = kind;
                    roomGames    = games;
                    return hostAnswer;
                },
            .stopHosting   = [this] { ++stoppedHosting; },
            .approveJoiner = [this] { ++approved; },
            .declineJoiner = [this] { ++declined; },
            .announce      = [this] { ++announced; },
            .startSearch =
                [this] {
                    ++searches;
                    return searchAnswer;
                },
            .stopSearch = [this] { ++searchesStopped; },
            .hear       = [this] { return heardAnswer; },
            .dial =
                [this](std::string_view host, std::uint16_t port, std::string_view password) {
                    dials.push_back({std::string{host}, port, std::string{password}});
                    return dialAnswer;
                },
            .confirmJoin = [this] { ++confirmed; },
            .cancelDial  = [this] { ++cancels; },
            .ownAddress  = [] { return std::optional<std::string>{"192.168.1.42"}; },
            .backoffSeed = 7,
        };
    }
};

retropp::ActionSet actionSet(std::initializer_list<Action> as) {
    retropp::ActionSet s;
    for (const Action a : as) s.set(retropp::actionId(a), true);
    return s;
}

void run(GameContext& game, const ConnectWiring& w) {
    switch (game.flow.gameState) {
        case GameState::CONNECT_MENU:   sys::connectMenu(game, w); return;
        case GameState::CONNECT_DIRECT: sys::connectDirect(game, w); return;
        case GameState::CONNECT_SEARCH: sys::connectSearch(game, w); return;
        case GameState::HOST_SETUP:     sys::hostSetup(game, w); return;
        case GameState::HOST_ROOM_SETUP: sys::hostSetup(game, w); return;
        case GameState::HOST_WAITING:   sys::hostWaiting(game, w); return;
        case GameState::GAME_RULES:   sys::gameRules(game, w); return;
        case GameState::HOST_APPROVAL:  sys::hostApproval(game, w); return;
        case GameState::JOIN_WAITING:   sys::joinWaiting(game, w); return;
        case GameState::JOIN_CONFIRM:   sys::joinConfirm(game, w); return;
        default: FAIL() << "not a connect screen: " << static_cast<int>(game.flow.gameState);
    }
}

// One frame with `as` newly pressed (and held), and `typed` typed.
void frame(GameContext& game, const ConnectWiring& w, std::initializer_list<Action> as = {},
           std::string_view typed = {}, sys::PointerState mouse = {}) {
    game.joypad.pointer = mouse;
    game.joypad.pressed = actionSet(as);
    game.joypad.held    = actionSet(as);
    game.joypad.typed   = {};
    for (const char c : typed) game.joypad.typed.push_back(c);
    game.audioCues = sys::AudioCues{};
    run(game, w);
}

// One frame with `a` held from an earlier frame.
void hold(GameContext& game, const ConnectWiring& w, Action a) {
    game.joypad.pressed = {};
    game.joypad.held    = actionSet({a});
    game.joypad.typed   = {};
    game.audioCues      = sys::AudioCues{};
    run(game, w);
}

GameContext atMenu() {
    GameContext game;
    game.multiplayer.isMultiplayer = true;
    sys::openConnectMenu(game);
    return game;
}

GameContext atDirect(const ConnectWiring& w) {
    GameContext game = atMenu();
    frame(game, w, {Action::Confirm});
    return game;
}

// A on the cursor's row: on a field, it enters it.
void enterField(GameContext& game, const ConnectWiring& w) {
    frame(game, w, {Action::Confirm});
    EXPECT_TRUE(sys::connectFieldFocused(game)) << "A enters the field on the cursor's row";
}

// The direct screen with its address entered.
GameContext atAddress(const ConnectWiring& w) {
    GameContext game = atDirect(w);
    enterField(game, w);
    return game;
}

GameContext atSearch(const ConnectWiring& w) {
    GameContext game = atMenu();
    game.connect.menuRow = ConnectMenuRow::SEARCH;
    frame(game, w, {Action::Confirm});
    return game;
}

GameContext atHostSetup(const ConnectWiring& w) {
    GameContext game = atMenu();
    game.connect.menuRow = ConnectMenuRow::HOST_GAME;
    frame(game, w, {Action::Confirm});
    return game;
}

GameContext atGameRules(const ConnectWiring& w) {
    GameContext game     = atHostSetup(w);
    game.connect.hostRow = HostSetupRow::RULES;
    frame(game, w, {Action::Confirm});
    return game;
}

FoundHost found(std::string_view host, std::uint16_t port, bool keyed) {
    FoundHost f{.port = port, .keyed = keyed};
    std::copy(host.begin(), host.end(), f.host.begin());
    return f;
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
        set.fontSpriteDim      = id(7);
        set.fontSpriteSelected = id(9);
        set.sprite0            = id(5);
        set.spriteDim          = id(8);
    }
    return atlas;
}

const kirpich::render::TileAtlas kAtlas = makeAtlas();

std::span<const retropp::Sprite> contentOf(const kirpich::render::Layers& layers) {
    return std::get<retropp::SpriteContent>(layers[1].content).sprites;
}

std::optional<retropp::Sprite> named(std::span<const retropp::Sprite> sprites, std::string_view key) {
    for (const retropp::Sprite& s : sprites) {
        if (s.key.value == key) return s;
    }
    return std::nullopt;
}

// Whether the content holds every sprite of `expected`, by name, with its tile, place and palette.
void expectDrawn(std::span<const retropp::Sprite> content, const kirpich::render::Sprites& expected,
                 std::string_view what) {
    ASSERT_FALSE(expected.empty()) << what;
    for (const retropp::Sprite& want : expected) {
        const auto got = named(content, want.key.value);
        ASSERT_TRUE(got.has_value()) << what << " is missing " << want.key.value;
        EXPECT_EQ(got->tile, want.tile) << what << ": " << want.key.value;
        EXPECT_EQ(got->palette, want.palette) << what << ": " << want.key.value;
        EXPECT_EQ(got->x, want.x) << what << ": " << want.key.value;
        EXPECT_EQ(got->y, want.y) << what << ": " << want.key.value;
        EXPECT_EQ(got->rotation, want.rotation) << what << ": " << want.key.value;
    }
}

}  // namespace

// ── The menu ────────────────────────────────────────────────────────────────────────────────────

// Opening resets whatever the last visit left, shows the cursor and arms the blink.
TEST(ConnectScreens, OpeningTheMenuResetsTheScreens) {
    GameContext game;
    game.connect.menuRow = ConnectMenuRow::HOST_GAME;
    game.connect.status  = ConnectStatus::DROPPED;
    game.connect.hostKeyed = true;
    sys::openConnectMenu(game);
    EXPECT_EQ(game.flow.gameState, GameState::CONNECT_MENU);
    EXPECT_EQ(game.connect, kirpich::ConnectState{.mouseHere = kirpich::kFingerIsThePointer});
    EXPECT_TRUE(game.screens.cursorVisible);
    EXPECT_EQ(game.flow.timer1, sys::kScreenBlinkFrames);
}

// The mouse puts the cursor on the rows the pad can stand on and opens them, and goes back by the arrow or the right
// button.
TEST(ConnectScreens, TheMenuTakesTheMouse) {
    Probe      probe;
    const auto w    = probe.wiring();
    const auto over = [](int y) {
        return sys::PointerState{.cursor = {80, y}, .onScreen = true, .moved = true};
    };
    const auto click = [](int x, int y, bool right = false) {
        return sys::PointerState{
            .cursor = {x, y}, .onScreen = true, .clicked = !right, .rightClicked = right};
    };
    struct Line {
        int            y;
        ConnectMenuRow row;
        GameState      opens;
    };
    const std::array lines{Line{16, ConnectMenuRow::DIRECT, GameState::CONNECT_DIRECT},
                           Line{37, ConnectMenuRow::SEARCH, GameState::CONNECT_SEARCH},
                           Line{70, ConnectMenuRow::HOST_GAME, GameState::HOST_SETUP},
                           Line{82, ConnectMenuRow::HOST_ROOM, GameState::HOST_ROOM_SETUP},
                           Line{120, ConnectMenuRow::PROFILE, GameState::PROFILE}};
    for (const Line& at : lines) {
        GameContext game           = atMenu();
        game.connect.menuRow       = ConnectMenuRow::HOST_GAME;
        game.screens.cursorVisible = false;
        frame(game, w, {}, {}, over(at.y));
        EXPECT_EQ(game.connect.menuRow, at.row) << at.y;
        EXPECT_TRUE(game.screens.cursorVisible);
        EXPECT_EQ(game.audioCues.square, SquareSfxId::NONE);
        frame(game, w, {}, {}, click(150, at.y));
        EXPECT_EQ(game.flow.gameState, at.opens) << at.y;
        EXPECT_EQ(game.audioCues.square, SquareSfxId::CHANGE_SCREEN);
    }

    // A heading, a dimmed row, and the space past the last group.
    for (const int y : {8, 42, 60, 92, 110, 133, 143}) {
        GameContext game = atMenu();
        frame(game, w, {}, {}, over(y));
        frame(game, w, {}, {}, click(80, y));
        EXPECT_EQ(game.connect.menuRow, ConnectMenuRow::DIRECT) << y;
        EXPECT_EQ(game.flow.gameState, GameState::CONNECT_MENU) << y;
    }

    for (const sys::PointerState& back : {click(8, 8), click(80, 60, true)}) {
        GameContext game = atMenu();
        frame(game, w, {}, {}, back);
        EXPECT_EQ(game.flow.gameState, GameState::INIT_TITLE_SCREEN);
        EXPECT_EQ(game.audioCues.square, SquareSfxId::CHANGE_SCREEN);
    }
}

TEST(ConnectScreens, TheMenusBackArrowIsTheMouses) {
    const auto arrow = [](const GameContext& game) {
        return named(contentOf(kirpich::render::ConnectScreen(game.connect, game.flow.gameState, {}, {},
                                                              std::nullopt, {}, true, kAtlas, kRamp)),
                     "back-button")
            .has_value();
    };
    GameContext game = atMenu();
    EXPECT_EQ(arrow(game), kirpich::kFingerIsThePointer);
    const sys::PointerState here{.cursor = {80, 60}, .onScreen = true, .moved = true};
    frame(game, {}, {}, {}, here);
    EXPECT_TRUE(arrow(game));
    frame(game, {});
    EXPECT_EQ(arrow(game), kirpich::kFingerIsThePointer) << "gone from the window";

    game.joypad.pointer = here;
    sys::openConnectMenu(game);
    EXPECT_TRUE(arrow(game)) << "already in the window";
    frame(game, {}, {Action::Confirm}, {}, here);
    ASSERT_EQ(game.flow.gameState, GameState::CONNECT_DIRECT);
    EXPECT_TRUE(arrow(game)) << "and on the screen it opens";
}

// The cursor walks direct, search, game, room and profile, with the menu move on each move and nothing at the
// ends; the unfinished rows - both `tournament`s and `settings` - are never the cursor's.
TEST(ConnectScreens, TheMenuWalkSkipsTheUnfinishedRows) {
    Probe       probe;
    const auto  w    = probe.wiring();
    GameContext game = atMenu();

    frame(game, w, {Action::MenuDown});
    EXPECT_EQ(game.connect.menuRow, ConnectMenuRow::SEARCH);
    EXPECT_EQ(game.audioCues.square, SquareSfxId::TINK);
    frame(game, w, {Action::MenuDown});
    EXPECT_EQ(game.connect.menuRow, ConnectMenuRow::HOST_GAME) << "over connect's tournament";
    EXPECT_EQ(game.audioCues.square, SquareSfxId::TINK);
    frame(game, w, {Action::MenuDown});
    EXPECT_EQ(game.connect.menuRow, ConnectMenuRow::HOST_ROOM);
    EXPECT_EQ(game.audioCues.square, SquareSfxId::TINK);
    frame(game, w, {Action::MenuDown});
    EXPECT_EQ(game.connect.menuRow, ConnectMenuRow::PROFILE) << "over host's tournament";
    EXPECT_EQ(game.audioCues.square, SquareSfxId::TINK);
    frame(game, w, {Action::MenuDown});
    EXPECT_EQ(game.connect.menuRow, ConnectMenuRow::PROFILE) << "settings is never the cursor's";
    EXPECT_EQ(game.audioCues.square, SquareSfxId::NONE);

    for (int i = 0; i < 4; ++i) {
        frame(game, w, {Action::MenuUp});
    }
    EXPECT_EQ(game.connect.menuRow, ConnectMenuRow::DIRECT);
    frame(game, w, {Action::MenuUp});
    EXPECT_EQ(game.connect.menuRow, ConnectMenuRow::DIRECT);
    EXPECT_EQ(game.audioCues.square, SquareSfxId::NONE);
}

// Opening the menu gives up what an earlier match left of the link, once.
TEST(ConnectScreens, OpeningTheMenuGivesUpTheOldLink) {
    Probe       probe;
    const auto  w    = probe.wiring();
    GameContext game = atMenu();
    frame(game, w);
    EXPECT_EQ(probe.stoppedHosting, 1);
    EXPECT_EQ(probe.cancels, 1);
    frame(game, w, {Action::MenuDown});
    EXPECT_EQ(probe.stoppedHosting, 1);
    EXPECT_EQ(probe.cancels, 1);
}

// Each row opens its screen with the screen-change cue: direct with both fields empty at their
// limits, search listening, and the host's setup open.
TEST(ConnectScreens, EachMenuRowOpensItsScreen) {
    Probe      probe;
    const auto w = probe.wiring();

    GameContext direct = atMenu();
    frame(direct, w, {Action::Confirm});
    EXPECT_EQ(direct.flow.gameState, GameState::CONNECT_DIRECT);
    EXPECT_EQ(direct.audioCues.square, SquareSfxId::CHANGE_SCREEN);
    EXPECT_EQ(direct.connect.address.limit, kirpich::kAddressLimit);
    EXPECT_EQ(direct.connect.password.limit, kirpich::kPasswordLimit);
    EXPECT_EQ(direct.connect.directRow, ConnectDirectRow::ADDRESS);
    EXPECT_TRUE(sys::textFieldValue(direct.connect.address).empty());

    GameContext search = atMenu();
    search.connect.menuRow = ConnectMenuRow::SEARCH;
    frame(search, w, {Action::Start});
    EXPECT_EQ(search.flow.gameState, GameState::CONNECT_SEARCH);
    EXPECT_EQ(search.connect.status, ConnectStatus::SEARCHING);
    EXPECT_EQ(probe.searches, 1);

    GameContext host = atMenu();
    host.connect.menuRow = ConnectMenuRow::HOST_GAME;
    frame(host, w, {Action::Confirm});
    EXPECT_EQ(host.flow.gameState, GameState::HOST_SETUP);
    EXPECT_FALSE(host.connect.hostKeyed);
    EXPECT_EQ(host.connect.hostRow, HostSetupRow::MODE);
}

// B returns to the title screen, the player-count cursor still on two players.
TEST(ConnectScreens, BackFromTheMenuReturnsToTheTitle) {
    Probe       probe;
    const auto  w    = probe.wiring();
    GameContext game = atMenu();
    frame(game, w, {Action::Back});
    EXPECT_EQ(game.flow.gameState, GameState::INIT_TITLE_SCREEN);
    EXPECT_TRUE(game.multiplayer.isMultiplayer);
}

// ── A field row ─────────────────────────────────────────────────────────────────────────────────

// A and Right move the pick forward, B and Left back, each stopping at the field's ends.
TEST(ConnectScreens, AFieldsPickMovesAndStops) {
    Probe       probe;
    const auto  w    = probe.wiring();
    GameContext game = atDirect(w);
    sys::typeIntoTextField(game.connect.address, "abc");
    game.connect.address.place = 0;
    enterField(game, w);

    frame(game, w, {Action::MenuLeft});
    EXPECT_EQ(game.connect.address.place, 0) << "Left at the first place is an end stop";
    frame(game, w, {Action::Confirm});
    frame(game, w, {Action::MenuRight});
    EXPECT_EQ(game.connect.address.place, 2);
    frame(game, w, {Action::MenuLeft});
    EXPECT_EQ(game.connect.address.place, 1);
    frame(game, w, {Action::Back});
    EXPECT_EQ(game.connect.address.place, 0);
    EXPECT_EQ(game.flow.gameState, GameState::CONNECT_DIRECT) << "B past the first place moves back";
    EXPECT_EQ(sys::textFieldValue(game.connect.address), "abc");
    for (int i = 0; i < 60; ++i) frame(game, w, {Action::Confirm});
    EXPECT_EQ(game.connect.address.place, kirpich::kAddressLimit - 1);
}

// The host's password, by the three ways out - Backspace past the last character, B in the empty field,
// Escape over text - each leaving the field with the menu move, the cursor still on the password and the
// text kept. Driven through the dispatcher, so the Backspace arrives as the keyboard's typed text does.
TEST(ConnectScreens, LeavingTheHostsPasswordKeepsItsRow) {
    Probe                    probe;
    sys::GameStateDispatcher dispatcher;
    sys::installConnectScreens(dispatcher, probe.wiring());
    const auto w    = probe.wiring();
    const auto none = retropp::ActionSet{};

    const auto onPassword = [&] {
        dispatcher.reset();
        GameContext game = atHostSetup(w);
        dispatcher.tick(game, actionSet({Action::MenuRight}));
        dispatcher.tick(game, none);
        dispatcher.tick(game, actionSet({Action::NextField}));
        dispatcher.tick(game, none);
        EXPECT_FALSE(sys::connectFieldFocused(game)) << "the cursor on the row has not entered it";
        dispatcher.tick(game, actionSet({Action::Confirm}));
        dispatcher.tick(game, none);
        EXPECT_TRUE(sys::connectFieldFocused(game));
        return game;
    };

    GameContext backspace = onPassword();
    dispatcher.tick(backspace, none, "ab");
    dispatcher.tick(backspace, none, "\b");
    dispatcher.tick(backspace, none, "\b");
    EXPECT_TRUE(sys::textFieldValue(backspace.connect.password).empty());
    EXPECT_TRUE(sys::connectFieldFocused(backspace)) << "clearing the last one stays in the field";
    dispatcher.tick(backspace, none, "\b");
    EXPECT_FALSE(sys::connectFieldFocused(backspace));
    EXPECT_EQ(backspace.connect.hostRow, HostSetupRow::PASSWORD);
    EXPECT_EQ(backspace.flow.gameState, GameState::HOST_SETUP);
    EXPECT_EQ(backspace.audioCues.square, SquareSfxId::TINK);

    GameContext b = onPassword();
    dispatcher.tick(b, actionSet({Action::Back}));
    EXPECT_FALSE(sys::connectFieldFocused(b));
    EXPECT_EQ(b.connect.hostRow, HostSetupRow::PASSWORD);
    EXPECT_EQ(b.flow.gameState, GameState::HOST_SETUP);
    dispatcher.tick(b, none);
    dispatcher.tick(b, actionSet({Action::Back}));
    EXPECT_EQ(b.flow.gameState, GameState::CONNECT_MENU) << "B on a row not entered leaves the screen";

    GameContext escape = onPassword();
    dispatcher.tick(escape, none, "secret");
    dispatcher.tick(escape, actionSet({Action::LeaveField}));
    EXPECT_FALSE(sys::connectFieldFocused(escape));
    EXPECT_EQ(escape.connect.hostRow, HostSetupRow::PASSWORD);
    EXPECT_EQ(escape.flow.gameState, GameState::HOST_SETUP);
    EXPECT_EQ(sys::textFieldValue(escape.connect.password), "secret");
}

// Backspace is Select's key, and on a row whose field has not been entered it does nothing: having left a
// field, pressing it again neither enters it nor clears anything. Every row of the setup screen, the fields'
// included.
TEST(ConnectScreens, BackspaceOffAnEnteredFieldDoesNothing) {
    Probe       probe;
    const auto  w       = probe.wiring();
    const auto  onKey   = sys::actionsOnKey(kirpich::kDefaultControls, SDL_SCANCODE_BACKSPACE);
    GameContext host    = atHostSetup(w);
    host.connect.hostKeyed = true;
    sys::typeIntoTextField(host.connect.password, "pw");
    host.connect.port.value = 80;
    for (const HostSetupRow row : {HostSetupRow::MODE, HostSetupRow::PASSWORD, HostSetupRow::PORT,
                                   HostSetupRow::RULES}) {
        host.connect.hostRow = row;
        host.joypad.pressed  = onKey;
        host.joypad.held     = onKey;
        run(host, w);
        EXPECT_EQ(host.connect.hostRow, row);
        EXPECT_FALSE(sys::connectFieldFocused(host));
        EXPECT_EQ(host.flow.gameState, GameState::HOST_SETUP);
    }
    EXPECT_EQ(sys::textFieldValue(host.connect.password), "pw");
    EXPECT_EQ(host.connect.port.value, 80u);
    GameContext direct       = atDirect(w);
    direct.connect.directRow = ConnectDirectRow::CONNECT;
    direct.joypad.pressed    = onKey;
    direct.joypad.held       = onKey;
    run(direct, w);
    EXPECT_EQ(direct.connect.directRow, ConnectDirectRow::CONNECT);
}

// Leaving a direct field keeps the cursor on its row, with the rest of what was typed on that frame dropped;
// B on the row, not entered, goes back to the menu.
TEST(ConnectScreens, LeavingADirectFieldKeepsItsRow) {
    Probe       probe;
    const auto  w    = probe.wiring();
    GameContext game = atAddress(w);
    frame(game, w, {}, "10.0.0.2:4000");
    frame(game, w, {Action::NextField});
    EXPECT_EQ(game.connect.directRow, ConnectDirectRow::PASSWORD);
    EXPECT_FALSE(sys::connectFieldFocused(game)) << "NextField moves to the row, not into its field";
    enterField(game, w);
    frame(game, w, {}, "\b\b\b");
    EXPECT_EQ(game.connect.directRow, ConnectDirectRow::PASSWORD);
    EXPECT_FALSE(sys::connectFieldFocused(game));
    EXPECT_EQ(sys::textFieldValue(game.connect.address), "10.0.0.2:4000");

    frame(game, w, {Action::MenuUp});
    enterField(game, w);
    frame(game, w, {Action::LeaveField});
    EXPECT_EQ(game.connect.directRow, ConnectDirectRow::ADDRESS);
    EXPECT_EQ(game.flow.gameState, GameState::CONNECT_DIRECT) << "Escape leaves the field, not the screen";
    EXPECT_EQ(sys::textFieldValue(game.connect.address), "10.0.0.2:4000");

    probe.cancels = 0;  // the menu gave the old link up as it opened
    frame(game, w, {Action::Back});
    EXPECT_EQ(game.flow.gameState, GameState::CONNECT_MENU);
    EXPECT_EQ(game.connect.menuRow, ConnectMenuRow::DIRECT);
    EXPECT_EQ(probe.cancels, 1);
}

// Backspace held in an entered field clears it, leaves it, and stops there: entered again at once, the field
// drops the held key's repeats until it is let go. Let go and pressed again, it clears.
TEST(ConnectScreens, AHeldBackspaceStopsAtTheFieldsEdge) {
    Probe       probe;
    const auto  w    = probe.wiring();
    GameContext game = atAddress(w);
    frame(game, w, {}, "10.0.0.2:4000");
    frame(game, w, {Action::NextField});
    enterField(game, w);
    frame(game, w, {}, "pw");
    for (int i = 0; i < 300; ++i) {
        frame(game, w, {}, i % 5 == 0 ? "\b" : "");
        if (!sys::connectFieldFocused(game)) {
            frame(game, w, {Action::Confirm});  // straight back in
        }
    }
    EXPECT_TRUE(sys::textFieldValue(game.connect.password).empty());
    EXPECT_EQ(game.flow.gameState, GameState::CONNECT_DIRECT);
    EXPECT_EQ(game.connect.directRow, ConnectDirectRow::PASSWORD);
    EXPECT_EQ(sys::textFieldValue(game.connect.address), "10.0.0.2:4000");

    if (sys::connectFieldFocused(game)) frame(game, w, {Action::LeaveField});
    frame(game, w, {Action::MenuUp});
    ASSERT_EQ(game.connect.directRow, ConnectDirectRow::ADDRESS);
    enterField(game, w);
    for (int i = 0; i < sys::kHeldBackspaceTicks; ++i) frame(game, w);
    game.connect.address.place = 0;
    frame(game, w, {}, "\b");
    EXPECT_EQ(sys::textFieldValue(game.connect.address), " 0.0.0.2:4000");
    EXPECT_EQ(game.flow.gameState, GameState::CONNECT_DIRECT);
}

// The search screen's password, left by Escape or a Backspace in the empty field, keeps the screen and the
// row; B then goes back to the menu.
TEST(ConnectScreens, LeavingSearchsPasswordKeepsTheScreen) {
    for (const bool escape : {true, false}) {
        Probe probe;
        probe.heardAnswer = found("10.0.0.9", 4000, true);
        const auto  w     = probe.wiring();
        GameContext game  = atSearch(w);
        frame(game, w);
        ASSERT_FALSE(sys::connectFieldFocused(game)) << "a found host's password is not entered on its own";
        enterField(game, w);
        if (escape) {
            frame(game, w, {Action::LeaveField});
        } else {
            frame(game, w, {}, "\b");
        }
        EXPECT_EQ(game.flow.gameState, GameState::CONNECT_SEARCH);
        EXPECT_EQ(game.connect.searchRow, ConnectSearchRow::PASSWORD);
        EXPECT_FALSE(sys::connectFieldFocused(game));
        EXPECT_EQ(probe.searchesStopped, 0);
        frame(game, w, {Action::Back});
        EXPECT_EQ(game.flow.gameState, GameState::CONNECT_MENU);
        EXPECT_EQ(probe.searchesStopped, 1);
    }
}

// Up and Down turn the picked place's wheel once the field is entered: a press turns it at once, a hold again
// after 23 frames. Before it is entered they walk the rows.
TEST(ConnectScreens, TheWheelTurnsOnTheKeyRepeat) {
    Probe       probe;
    const auto  w    = probe.wiring();
    GameContext game = atDirect(w);
    frame(game, w, {Action::MenuDown});
    EXPECT_EQ(game.connect.directRow, ConnectDirectRow::PASSWORD) << "Down walks past a field not entered";
    EXPECT_EQ(game.connect.password.text[0], ' ');
    frame(game, w, {Action::MenuUp});
    EXPECT_EQ(game.connect.directRow, ConnectDirectRow::ADDRESS);
    EXPECT_EQ(game.connect.address.text[0], ' ');
    enterField(game, w);

    frame(game, w, {Action::MenuUp});
    EXPECT_EQ(game.connect.address.text[0], 'a');
    EXPECT_EQ(game.audioCues.square, SquareSfxId::TINK);
    for (int i = 0; i < sys::kKeyRepeatInitialDelay - 1; ++i) hold(game, w, Action::MenuUp);
    EXPECT_EQ(game.connect.address.text[0], 'a');
    hold(game, w, Action::MenuUp);
    EXPECT_EQ(game.connect.address.text[0], 'b');
    EXPECT_EQ(game.connect.directRow, ConnectDirectRow::ADDRESS) << "Up in a field never walks";

    frame(game, w, {Action::MenuDown});
    EXPECT_EQ(game.connect.address.text[0], 'a');
}

// What the keyboard types lands in the field that has been entered, and nowhere before one is.
TEST(ConnectScreens, TypedTextLandsInTheEnteredField) {
    Probe       probe;
    const auto  w    = probe.wiring();
    GameContext game = atDirect(w);

    frame(game, w, {}, "10.0.0.2:4000");
    EXPECT_TRUE(sys::textFieldValue(game.connect.address).empty()) << "not entered: nothing lands";
    enterField(game, w);
    frame(game, w, {}, "10.0.0.2:4000");
    EXPECT_EQ(sys::textFieldValue(game.connect.address), "10.0.0.2:4000");
    frame(game, w, {Action::NextField});
    enterField(game, w);
    frame(game, w, {}, "Pw");
    EXPECT_EQ(sys::textFieldValue(game.connect.password), "pw");
    EXPECT_EQ(sys::textFieldValue(game.connect.address), "10.0.0.2:4000");
}

// NextField moves to the next row and wraps, from inside a field as from a row, and leaves the field; Up and
// Down walk the rows while nothing is entered.
TEST(ConnectScreens, NextFieldWalksTheRowsAndWraps) {
    Probe       probe;
    const auto  w    = probe.wiring();
    GameContext game = atAddress(w);

    frame(game, w, {Action::NextField});
    EXPECT_EQ(game.connect.directRow, ConnectDirectRow::PASSWORD);
    EXPECT_FALSE(sys::connectFieldFocused(game));
    EXPECT_EQ(game.audioCues.square, SquareSfxId::TINK);
    frame(game, w, {Action::NextField});
    EXPECT_EQ(game.connect.directRow, ConnectDirectRow::CONNECT);
    frame(game, w, {Action::NextField});
    EXPECT_EQ(game.connect.directRow, ConnectDirectRow::ADDRESS);

    game.connect.directRow = ConnectDirectRow::CONNECT;
    frame(game, w, {Action::MenuUp});
    EXPECT_EQ(game.connect.directRow, ConnectDirectRow::PASSWORD);
    enterField(game, w);
    frame(game, w, {}, "x");
    EXPECT_EQ(sys::textFieldValue(game.connect.password), "x");
}

// The host asks for text input exactly while a field is entered: never while the cursor only stands on a
// field's row, and never on a row with no field.
TEST(ConnectScreens, TextFieldFocusedFollowsTheEnteredField) {
    Probe       probe;
    const auto  w    = probe.wiring();
    GameContext game = atDirect(w);
    for (const ConnectDirectRow row : {ConnectDirectRow::ADDRESS, ConnectDirectRow::PASSWORD}) {
        game.connect.directRow    = row;
        game.connect.fieldEntered = false;
        EXPECT_FALSE(sys::connectFieldFocused(game));
        game.connect.fieldEntered = true;
        EXPECT_TRUE(sys::connectFieldFocused(game));
    }
    game.connect.directRow = ConnectDirectRow::CONNECT;
    EXPECT_FALSE(sys::connectFieldFocused(game));

    GameContext search          = atSearch(w);
    search.connect.fieldEntered = true;
    EXPECT_FALSE(sys::connectFieldFocused(search)) << "no rows until a keyed host is found";
    search.connect.found = found("10.0.0.9", 4000, true);
    EXPECT_TRUE(sys::connectFieldFocused(search));
    search.connect.found = found("10.0.0.9", 4000, false);
    EXPECT_FALSE(sys::connectFieldFocused(search));

    GameContext host          = atHostSetup(w);
    host.connect.fieldEntered = true;
    host.connect.hostRow      = HostSetupRow::PASSWORD;
    EXPECT_FALSE(sys::connectFieldFocused(host)) << "locked while open";
    host.connect.hostKeyed = true;
    EXPECT_TRUE(sys::connectFieldFocused(host));
    for (const HostSetupRow row : {HostSetupRow::MODE, HostSetupRow::RULES}) {
        host.connect.hostRow = row;
        EXPECT_FALSE(sys::connectFieldFocused(host));
    }
    for (const bool keyed : {false, true}) {
        host.connect.hostKeyed = keyed;
        host.connect.hostRow   = HostSetupRow::PORT;
        EXPECT_TRUE(sys::connectFieldFocused(host)) << "the port whatever the mode: " << keyed;
    }

    EXPECT_FALSE(sys::connectFieldFocused(atGameRules(w)));
    EXPECT_FALSE(sys::connectFieldFocused(atMenu()));
}

// A on a field's row enters it with TINK and leaves the cursor where it is; A on any other row does that
// row's work. Leaving the screen and coming back finds nothing entered.
TEST(ConnectScreens, AEntersTheFieldOnItsRow) {
    Probe       probe;
    const auto  w    = probe.wiring();
    GameContext game = atDirect(w);
    EXPECT_FALSE(sys::connectFieldFocused(game)) << "the direct screen opens on its address, not in it";
    frame(game, w, {Action::Confirm});
    EXPECT_TRUE(sys::connectFieldFocused(game));
    EXPECT_EQ(game.connect.directRow, ConnectDirectRow::ADDRESS);
    EXPECT_EQ(game.audioCues.square, SquareSfxId::TINK);
    EXPECT_TRUE(probe.dials.empty());

    GameContext host = atHostSetup(w);
    host.connect.hostRow = HostSetupRow::PASSWORD;
    frame(host, w, {Action::Confirm});
    EXPECT_FALSE(sys::connectFieldFocused(host)) << "the password is dimmed while the mode is open";
    host.connect.hostRow = HostSetupRow::PORT;
    frame(host, w, {Action::Confirm});
    EXPECT_TRUE(sys::connectFieldFocused(host));
    frame(host, w, {Action::LeaveField});
    host.connect.hostRow = HostSetupRow::RULES;
    frame(host, w, {Action::Confirm});
    ASSERT_EQ(host.flow.gameState, GameState::GAME_RULES);
    frame(host, w, {Action::Back});
    ASSERT_EQ(host.flow.gameState, GameState::HOST_SETUP);
    EXPECT_FALSE(host.connect.fieldEntered);
}

// ── Direct ──────────────────────────────────────────────────────────────────────────────────────

// An address with no host or no port is a bad address, and nothing is dialed.
TEST(ConnectScreens, ABadAddressIsNotDialed) {
    Probe       probe;
    const auto  w    = probe.wiring();
    GameContext game = atDirect(w);

    frame(game, w, {Action::Start});
    EXPECT_EQ(game.connect.status, ConnectStatus::BAD_ADDRESS);
    frame(game, w, {}, "10.0.0.2");
    frame(game, w, {Action::Start});
    EXPECT_EQ(game.connect.status, ConnectStatus::BAD_ADDRESS);
    EXPECT_TRUE(probe.dials.empty());
}

// Start dials the address's host and port with the password, from any row; Confirm on `connect` does
// the same. A host that answers takes the joiner to its waiting screen, which names the host.
TEST(ConnectScreens, StartDialsTheAddress) {
    Probe       probe;
    const auto  w    = probe.wiring();
    GameContext game = atAddress(w);
    frame(game, w, {}, "10.0.0.2:4000");
    frame(game, w, {Action::NextField});
    enterField(game, w);
    frame(game, w, {}, "pw");
    frame(game, w, {Action::Start});

    ASSERT_EQ(probe.dials.size(), 1u);
    EXPECT_EQ(probe.dials[0].host, "10.0.0.2");
    EXPECT_EQ(probe.dials[0].port, 4000);
    EXPECT_EQ(probe.dials[0].password, "pw");
    EXPECT_EQ(game.connect.status, ConnectStatus::DIALING);
    EXPECT_EQ(game.flow.gameState, GameState::JOIN_WAITING);
    EXPECT_EQ(kirpich::addressText(game.connect.joinedHost), "10.0.0.2");
    EXPECT_EQ(game.connect.joinedPort, 4000);
    EXPECT_EQ(game.connect.joinedFrom, GameState::CONNECT_DIRECT);

    frame(game, w, {Action::Start});
    EXPECT_EQ(probe.dials.size(), 1u) << "nothing is dialed over a dial that is out";

    GameContext viaRow = atAddress(w);
    frame(viaRow, w, {}, "host.lan:7");
    viaRow.connect.directRow = ConnectDirectRow::CONNECT;
    frame(viaRow, w, {Action::Confirm});
    ASSERT_EQ(probe.dials.size(), 2u);
    EXPECT_EQ(probe.dials[1].host, "host.lan");
}

// A dial the network refuses reads as no answer, and the next press dials again.
TEST(ConnectScreens, ARefusedDialReadsNoAnswer) {
    Probe probe;
    probe.dialAnswer = net::Status::Refused;
    const auto  w    = probe.wiring();
    GameContext game = atAddress(w);
    frame(game, w, {}, "10.0.0.2:4000");
    frame(game, w, {Action::Start});
    EXPECT_EQ(game.connect.status, ConnectStatus::NO_ANSWER);
    EXPECT_EQ(game.flow.gameState, GameState::CONNECT_DIRECT);
    frame(game, w, {Action::Start});
    EXPECT_EQ(probe.dials.size(), 2u);
}

// A refusal the transport set returns to the screen the dial was made from with its word kept, and the
// fields stay the player's to change.
TEST(ConnectScreens, ARefusalIsShownAndTheFieldsStayOpen) {
    Probe       probe;
    const auto  w    = probe.wiring();
    GameContext game = atAddress(w);
    frame(game, w, {}, "10.0.0.2:4000");
    frame(game, w, {Action::Start});
    game.connect.status = ConnectStatus::REFUSED_PASSWORD;  // as the transport writes it
    frame(game, w);
    EXPECT_EQ(game.flow.gameState, GameState::CONNECT_DIRECT);
    EXPECT_EQ(game.connect.status, ConnectStatus::REFUSED_PASSWORD);
    frame(game, w, {Action::NextField});
    enterField(game, w);
    frame(game, w, {}, "right");
    EXPECT_EQ(game.connect.status, ConnectStatus::REFUSED_PASSWORD);
    EXPECT_EQ(sys::textFieldValue(game.connect.password), "right");
    frame(game, w, {Action::Start});
    EXPECT_EQ(probe.dials.size(), 2u);
    EXPECT_EQ(probe.dials[1].password, "right");
}

// B from the connect row gives up the dial and returns to the menu on `direct`.
TEST(ConnectScreens, BackFromDirectGivesUpTheDial) {
    Probe       probe;
    const auto  w    = probe.wiring();
    GameContext game = atDirect(w);
    game.connect.directRow = ConnectDirectRow::CONNECT;
    probe.cancels = 0;  // the menu gave the old link up as it opened
    frame(game, w, {Action::Back});
    EXPECT_EQ(probe.cancels, 1);
    EXPECT_EQ(game.flow.gameState, GameState::CONNECT_MENU);
    EXPECT_EQ(game.connect.menuRow, ConnectMenuRow::DIRECT);
    EXPECT_EQ(game.audioCues.square, SquareSfxId::CHANGE_SCREEN);
}

// ── Search ──────────────────────────────────────────────────────────────────────────────────────

TEST(ConnectScreens, ASearchThatCannotListenSaysSo) {
    Probe probe;
    probe.searchAnswer = false;
    const auto  w      = probe.wiring();
    GameContext game   = atSearch(w);
    EXPECT_EQ(game.connect.status, ConnectStatus::CANNOT_SEARCH);
    probe.heardAnswer = found("10.0.0.9", 4000, false);
    frame(game, w);
    EXPECT_TRUE(probe.dials.empty());
}

// An open host is dialed the moment it is heard, with no password, and the count its backoff runs on is
// kept through the waiting screen.
TEST(ConnectScreens, AnOpenHostIsDialedAtOnce) {
    Probe       probe;
    const auto  w    = probe.wiring();
    GameContext game = atSearch(w);
    frame(game, w);
    EXPECT_TRUE(probe.dials.empty());

    probe.heardAnswer = found("10.0.0.9", 4000, false);
    frame(game, w);
    ASSERT_EQ(probe.dials.size(), 1u);
    EXPECT_EQ(probe.dials[0].host, "10.0.0.9");
    EXPECT_EQ(probe.dials[0].port, 4000);
    EXPECT_EQ(probe.dials[0].password, "");
    EXPECT_EQ(game.connect.status, ConnectStatus::DIALING);
    EXPECT_EQ(game.flow.gameState, GameState::JOIN_WAITING);
    EXPECT_EQ(kirpich::addressText(game.connect.joinedHost), "10.0.0.9");
    EXPECT_EQ(game.connect.joinedPort, 4000);
    EXPECT_EQ(game.connect.joinedFrom, GameState::CONNECT_SEARCH);
    EXPECT_EQ(game.connect.attempt, 1);
    EXPECT_EQ(game.connect.tick, 2u);

    // The host is busy: back on the search screen, and not dialed again before the wait has passed.
    game.connect.status = ConnectStatus::REFUSED_BUSY;  // as the transport writes it
    frame(game, w);
    EXPECT_EQ(game.flow.gameState, GameState::CONNECT_SEARCH);
    EXPECT_EQ(game.connect.status, ConnectStatus::REFUSED_BUSY);
    while (game.connect.tick + 1 < game.connect.notBeforeTick) frame(game, w);
    EXPECT_EQ(probe.dials.size(), 1u);
    frame(game, w);
    EXPECT_EQ(probe.dials.size(), 2u);
}

// A dial that fails is not made again until the wait after it has passed, and the wait grows.
TEST(ConnectScreens, FailedDialsAreSpaced) {
    Probe probe;
    probe.dialAnswer  = net::Status::Refused;
    probe.heardAnswer = found("10.0.0.9", 4000, false);
    const auto  w     = probe.wiring();
    GameContext game  = atSearch(w);

    frame(game, w);
    ASSERT_EQ(probe.dials.size(), 1u);
    EXPECT_EQ(game.connect.status, ConnectStatus::NO_ANSWER);
    const std::uint32_t wait = sys::dialBackoffTicks(0, 7);
    EXPECT_GT(wait, 0u);
    EXPECT_EQ(game.connect.notBeforeTick, game.connect.tick + wait);

    while (game.connect.tick + 1 < game.connect.notBeforeTick) frame(game, w);
    EXPECT_EQ(probe.dials.size(), 1u) << "no dial before the wait has passed";
    frame(game, w);
    EXPECT_EQ(probe.dials.size(), 2u);
    EXPECT_GT(sys::dialBackoffTicks(1, 7), wait);
}

// A host that wants a password shows the password rows and waits for the player, who dials it with
// the password typed.
TEST(ConnectScreens, AKeyedHostWaitsForThePassword) {
    Probe probe;
    probe.heardAnswer = found("10.0.0.9", 4000, true);
    const auto  w     = probe.wiring();
    GameContext game  = atSearch(w);

    frame(game, w);
    EXPECT_EQ(game.connect.status, ConnectStatus::FOUND);
    EXPECT_EQ(game.connect.searchRow, ConnectSearchRow::PASSWORD);
    EXPECT_TRUE(probe.dials.empty());

    enterField(game, w);
    frame(game, w, {}, "secret");
    frame(game, w, {Action::Start});
    ASSERT_EQ(probe.dials.size(), 1u);
    EXPECT_EQ(probe.dials[0].password, "secret");
    EXPECT_EQ(game.connect.status, ConnectStatus::DIALING);
}

// B gives up the search and any dial and returns to the menu on `search`.
TEST(ConnectScreens, BackFromSearchStopsIt) {
    Probe       probe;
    const auto  w    = probe.wiring();
    GameContext game = atSearch(w);
    probe.cancels = 0;  // the menu gave the old link up as it opened
    frame(game, w, {Action::Back});
    EXPECT_EQ(probe.searchesStopped, 1);
    EXPECT_EQ(probe.cancels, 1);
    EXPECT_EQ(game.flow.gameState, GameState::CONNECT_MENU);
    EXPECT_EQ(game.connect.menuRow, ConnectMenuRow::SEARCH);
}

// ── The joiner's two screens ────────────────────────────────────────────────────────────────────

// On the waiting screen, having dialed 10.0.0.2:4000 from the direct screen.
GameContext atJoinWaiting(const ConnectWiring& w) {
    GameContext game = atAddress(w);
    frame(game, w, {}, "10.0.0.2:4000");
    frame(game, w, {Action::Start});
    return game;
}

// On the waiting screen, having dialed an open host from the search screen.
GameContext atJoinWaitingFromSearch(Probe& probe, const ConnectWiring& w) {
    probe.heardAnswer = found("10.0.0.9", 4000, false);
    GameContext game  = atSearch(w);
    frame(game, w);
    return game;
}

// On the confirm screen: the host has accepted the copy that was waiting.
void accept(GameContext& game, const ConnectWiring& w) {
    game.link.linked = true;  // as the transport writes it when the WELCOME arrives
    frame(game, w);
}

// Every way a dial ends without the host accepting returns to the direct screen with its word.
TEST(ConnectScreens, ADialThatEndsReturnsWithItsReason) {
    for (const ConnectStatus status :
         {ConnectStatus::NO_ANSWER, ConnectStatus::REFUSED_PASSWORD, ConnectStatus::REFUSED_VERSION,
          ConnectStatus::REFUSED_BUSY, ConnectStatus::DECLINED}) {
        Probe       probe;
        const auto  w    = probe.wiring();
        GameContext game = atJoinWaiting(w);
        frame(game, w);
        EXPECT_EQ(game.flow.gameState, GameState::JOIN_WAITING) << "it waits for the host's answer";
        game.connect.status = status;
        frame(game, w);
        EXPECT_EQ(game.flow.gameState, GameState::CONNECT_DIRECT) << static_cast<int>(status);
        EXPECT_EQ(game.connect.status, status);
    }
}

// The host's yes opens the confirm screen, with the wait between dials back to its shortest.
TEST(ConnectScreens, TheHostsYesOpensTheConfirmScreen) {
    Probe       probe;
    const auto  w    = probe.wiring();
    GameContext game = atJoinWaitingFromSearch(probe, w);
    ASSERT_EQ(game.connect.attempt, 1);
    accept(game, w);
    EXPECT_EQ(game.flow.gameState, GameState::JOIN_CONFIRM);
    EXPECT_EQ(game.connect.status, ConnectStatus::LINKED);
    EXPECT_EQ(game.connect.attempt, 0);
    EXPECT_EQ(game.audioCues.square, SquareSfxId::CHANGE_SCREEN);
    EXPECT_EQ(probe.confirmed, 0) << "the player has not answered";
}

// B on the waiting screen hangs up and returns to the direct screen, which has nothing to say.
TEST(ConnectScreens, BackFromTheJoinersWaitGivesUpTheDial) {
    Probe       probe;
    const auto  w    = probe.wiring();
    GameContext game = atJoinWaiting(w);
    probe.cancels    = 0;
    frame(game, w, {Action::Confirm});
    frame(game, w, {Action::Start});
    EXPECT_EQ(game.flow.gameState, GameState::JOIN_WAITING) << "B is the only press";
    frame(game, w, {Action::Back});
    EXPECT_EQ(probe.cancels, 1);
    EXPECT_EQ(game.flow.gameState, GameState::CONNECT_DIRECT);
    EXPECT_EQ(game.connect.status, ConnectStatus::IDLE);
    EXPECT_EQ(game.audioCues.square, SquareSfxId::CHANGE_SCREEN);
}

// A accepts once. The host's handshake then elects this copy the slave, and it goes to the music screen,
// giving up the search it came from.
TEST(ConnectScreens, TheJoinerAcceptsAndGoesOnWithTheHostsHandshake) {
    Probe       probe;
    const auto  w    = probe.wiring();
    GameContext game = atJoinWaitingFromSearch(probe, w);
    accept(game, w);
    game.multiplayer.role              = SerialRole::SLAVE;  // as an earlier match left them
    game.multiplayer.transferCompleted = 1;
    frame(game, w, {Action::Start});
    EXPECT_EQ(game.flow.gameState, GameState::JOIN_CONFIRM);
    EXPECT_EQ(probe.confirmed, 0) << "Start answers nothing";

    frame(game, w, {Action::Confirm});
    EXPECT_EQ(probe.confirmed, 1);
    frame(game, w, {Action::Confirm});
    EXPECT_EQ(probe.confirmed, 1) << "the host is told once";
    EXPECT_EQ(game.flow.gameState, GameState::JOIN_CONFIRM) << "the host has not clocked yet";
    EXPECT_EQ(game.link.staged, static_cast<std::uint8_t>(SerialRole::SLAVE));

    game.multiplayer.role = {};
    sys::onClockArrived(game, static_cast<std::uint8_t>(SerialRole::MASTER), true);
    EXPECT_EQ(game.multiplayer.role, SerialRole::SLAVE);
    frame(game, w);
    EXPECT_EQ(game.flow.gameState, GameState::INIT_2P_MUSIC_SELECTION);
    EXPECT_EQ(probe.searchesStopped, 1);
}

// B on the confirm screen hangs up on the host, which has accepted this copy, and returns.
TEST(ConnectScreens, DenyingTheGameHangsUp) {
    Probe       probe;
    const auto  w    = probe.wiring();
    GameContext game = atJoinWaiting(w);
    accept(game, w);
    probe.cancels = 0;
    frame(game, w, {Action::Back});
    EXPECT_EQ(probe.cancels, 1);
    EXPECT_EQ(probe.confirmed, 0);
    EXPECT_EQ(game.flow.gameState, GameState::CONNECT_DIRECT);
    EXPECT_EQ(game.connect.status, ConnectStatus::IDLE);
}

// A host that goes while the joiner reads the rules, or after it has accepted them, reads as dropped.
TEST(ConnectScreens, AHostThatGoesBeforeTheHandshakeReadsAsDropped) {
    for (const bool accepted : {false, true}) {
        Probe       probe;
        const auto  w    = probe.wiring();
        GameContext game = atJoinWaiting(w);
        accept(game, w);
        if (accepted) frame(game, w, {Action::Confirm});
        game.link.linked = false;
        frame(game, w);
        EXPECT_EQ(game.flow.gameState, GameState::CONNECT_DIRECT);
        EXPECT_EQ(game.connect.status, ConnectStatus::DROPPED);
    }
}

// A search leaves alone an open host once either side has said no - the host denied this copy, or this
// copy gave up the dial or denied the game - and goes on to another. Opening the search again forgets it.
TEST(ConnectScreens, ASearchPassesOverAHostEitherSideTurnedDown) {
    enum class No { HOST_DENIED, GAVE_UP, DENIED_GAME };
    for (const No no : {No::HOST_DENIED, No::GAVE_UP, No::DENIED_GAME}) {
        Probe       probe;
        const auto  w    = probe.wiring();
        GameContext game = atJoinWaitingFromSearch(probe, w);
        switch (no) {
            case No::HOST_DENIED:
                game.connect.status = ConnectStatus::DECLINED;
                frame(game, w);
                break;
            case No::GAVE_UP:
                frame(game, w, {Action::Back});
                break;
            case No::DENIED_GAME:
                accept(game, w);
                frame(game, w, {Action::Back});
                game.link.linked = false;
                break;
        }
        ASSERT_EQ(game.flow.gameState, GameState::CONNECT_SEARCH);
        EXPECT_EQ(game.connect.status,
                  no == No::HOST_DENIED ? ConnectStatus::DECLINED : ConnectStatus::SEARCHING);

        for (int i = 0; i < 600; ++i) frame(game, w);
        EXPECT_EQ(probe.dials.size(), 1u) << "the same host, announcing on";
        EXPECT_FALSE(game.connect.found.has_value());

        probe.heardAnswer = found("10.0.0.10", 4000, false);
        frame(game, w);
        ASSERT_EQ(probe.dials.size(), 2u) << "another host is dialed";
        frame(game, w, {Action::Back});

        probe.heardAnswer = found("10.0.0.9", 4000, false);
        for (int i = 0; i < 600; ++i) frame(game, w);
        EXPECT_EQ(probe.dials.size(), 2u) << "the first is still passed over";

        frame(game, w, {Action::Back});
        game.connect.menuRow = ConnectMenuRow::SEARCH;
        frame(game, w, {Action::Confirm});
        frame(game, w);
        EXPECT_EQ(probe.dials.size(), 3u) << "a search opened again dials it";
    }
}

// A host that wants a password stays on the search screen after a no, its rows ready for another press.
TEST(ConnectScreens, AKeyedHostStaysAfterANo) {
    Probe probe;
    probe.heardAnswer = found("10.0.0.9", 4000, true);
    const auto  w     = probe.wiring();
    GameContext game  = atSearch(w);
    frame(game, w);
    enterField(game, w);
    frame(game, w, {}, "secret");
    frame(game, w, {Action::Start});
    game.connect.status = ConnectStatus::DECLINED;
    frame(game, w);
    EXPECT_EQ(game.connect.status, ConnectStatus::DECLINED);
    frame(game, w, {Action::Start});
    ASSERT_EQ(probe.dials.size(), 2u);
    EXPECT_EQ(probe.dials[1].password, "secret");
    frame(game, w, {Action::Back});
    EXPECT_EQ(game.flow.gameState, GameState::CONNECT_SEARCH);
    EXPECT_EQ(game.connect.status, ConnectStatus::FOUND);
}

// ── The host ────────────────────────────────────────────────────────────────────────────────────

// Right takes the mode to password and Left back to open, each with the menu move; a press on the
// mode already held is an end stop.
TEST(ConnectScreens, TheModeStepsBetweenOpenAndPassword) {
    Probe       probe;
    const auto  w    = probe.wiring();
    GameContext game = atHostSetup(w);
    frame(game, w, {Action::MenuRight});
    EXPECT_TRUE(game.connect.hostKeyed);
    EXPECT_EQ(game.audioCues.square, SquareSfxId::TINK);
    frame(game, w, {Action::MenuRight});
    EXPECT_TRUE(game.connect.hostKeyed);
    EXPECT_EQ(game.audioCues.square, SquareSfxId::NONE);
    frame(game, w, {Action::MenuLeft});
    EXPECT_FALSE(game.connect.hostKeyed);
}

// While open, the password row takes no typing and its Up and Down walk the rows.
TEST(ConnectScreens, TheHostsPasswordIsLockedWhileOpen) {
    Probe       probe;
    const auto  w    = probe.wiring();
    GameContext game = atHostSetup(w);
    frame(game, w, {Action::MenuDown});
    EXPECT_EQ(game.connect.hostRow, HostSetupRow::PASSWORD);
    frame(game, w, {}, "abc");
    EXPECT_TRUE(sys::textFieldValue(game.connect.password).empty());
    frame(game, w, {Action::MenuDown});
    EXPECT_EQ(game.connect.hostRow, HostSetupRow::PORT);
}

// The setup screen's rows in order: the mode, the password, the port, and set game rules last. Down walks them
// all, past the port's field, with an end stop at set game rules, and leaves the port as it was; NextField walks
// them with a wrap.
TEST(ConnectScreens, TheHostsRowsEndAtSetGameRules) {
    Probe       probe;
    const auto  w    = probe.wiring();
    GameContext game = atHostSetup(w);
    for (const HostSetupRow row : {HostSetupRow::PASSWORD, HostSetupRow::PORT, HostSetupRow::RULES,
                                   HostSetupRow::RULES}) {
        frame(game, w, {Action::MenuDown});
        EXPECT_EQ(game.connect.hostRow, row);
    }
    EXPECT_EQ(game.connect.port.value, 0u) << "Down walks past the port, stepping nothing";
    for (const HostSetupRow row : {HostSetupRow::MODE, HostSetupRow::PASSWORD, HostSetupRow::PORT,
                                   HostSetupRow::RULES}) {
        frame(game, w, {Action::NextField});
        EXPECT_EQ(game.connect.hostRow, row);
    }
}

// A on set game rules opens the Game Rules page, and so does Start from any row; neither starts hosting. The
// page opens on the ghost row with nothing said.
TEST(ConnectScreens, SetGameRulesOpensTheGameRulesPage) {
    for (const HostSetupRow from : {HostSetupRow::RULES, HostSetupRow::MODE, HostSetupRow::PORT}) {
        for (const Action act : {Action::Confirm, Action::Start}) {
            if (act == Action::Confirm && from != HostSetupRow::RULES) continue;
            Probe       probe;
            const auto  w        = probe.wiring();
            GameContext game     = atHostSetup(w);
            game.connect.hostRow = from;
            game.connect.status  = ConnectStatus::CANNOT_HOST;
            frame(game, w, {act});
            EXPECT_EQ(game.flow.gameState, GameState::GAME_RULES);
            EXPECT_EQ(game.connect.rulesRow, GameRulesRow::GHOST);
            EXPECT_EQ(game.connect.status, ConnectStatus::IDLE);
            EXPECT_EQ(game.audioCues.square, SquareSfxId::CHANGE_SCREEN);
            EXPECT_EQ(probe.hosted, 0);
        }
    }
}

// Right turns the ghost rule on and Left turns it off, each with the menu move; a press on the value
// already held is an end stop.
TEST(ConnectScreens, TheGhostRuleStepsBetweenOffAndOn) {
    Probe       probe;
    const auto  w    = probe.wiring();
    GameContext game = atGameRules(w);
    EXPECT_EQ(game.connect.rulesRow, GameRulesRow::GHOST);
    EXPECT_FALSE(game.connect.rules.ghost);

    frame(game, w, {Action::MenuLeft});
    EXPECT_EQ(game.audioCues.square, SquareSfxId::NONE);
    frame(game, w, {Action::MenuRight});
    EXPECT_TRUE(game.connect.rules.ghost);
    EXPECT_EQ(game.audioCues.square, SquareSfxId::TINK);
    frame(game, w, {Action::MenuRight});
    EXPECT_TRUE(game.connect.rules.ghost);
    EXPECT_EQ(game.audioCues.square, SquareSfxId::NONE);
    frame(game, w, {Action::MenuLeft});
    EXPECT_FALSE(game.connect.rules.ghost);
    EXPECT_EQ(game.audioCues.square, SquareSfxId::TINK);
}

// On the ghost row every press but Left, Right, Down, Tab, Start and B leaves the page as it was: Up is an end
// stop, and nothing there is entered or started.
TEST(ConnectScreens, GameRulesIgnoresTheOtherPresses) {
    Probe       probe;
    const auto  w    = probe.wiring();
    GameContext game = atGameRules(w);
    for (const Action act : {Action::MenuUp, Action::Confirm, Action::LeaveField}) {
        frame(game, w, {act});
        EXPECT_EQ(game.flow.gameState, GameState::GAME_RULES);
        EXPECT_EQ(game.connect.rulesRow, GameRulesRow::GHOST);
        EXPECT_FALSE(game.connect.rules.ghost);
        EXPECT_EQ(game.audioCues.square, SquareSfxId::NONE);
    }
    EXPECT_EQ(probe.hosted, 0);
}

// B returns to the setup screen on the row that opened the page, with the rule, the mode and the password as
// they were set.
TEST(ConnectScreens, BackFromGameRulesKeepsTheSetup) {
    Probe       probe;
    const auto  w          = probe.wiring();
    GameContext game       = atHostSetup(w);
    game.connect.hostKeyed = true;
    sys::typeIntoTextField(game.connect.password, "secret");
    game.connect.hostRow = HostSetupRow::RULES;
    frame(game, w, {Action::Confirm});
    frame(game, w, {Action::MenuRight});
    frame(game, w, {Action::Back});
    EXPECT_EQ(game.flow.gameState, GameState::HOST_SETUP);
    EXPECT_EQ(game.connect.hostRow, HostSetupRow::RULES);
    EXPECT_EQ(game.audioCues.square, SquareSfxId::CHANGE_SCREEN);
    EXPECT_TRUE(game.connect.rules.ghost);
    EXPECT_TRUE(game.connect.hostKeyed);
    EXPECT_EQ(sys::textFieldValue(game.connect.password), "secret");
}

// The rules are not kept between games: opening the setup screen from the menu returns them to off.
TEST(ConnectScreens, OpeningHostGameTurnsEveryRuleOff) {
    Probe       probe;
    const auto  w            = probe.wiring();
    GameContext game         = atMenu();
    game.connect.menuRow     = ConnectMenuRow::HOST_GAME;
    game.connect.rules.ghost = true;
    frame(game, w, {Action::Confirm});
    EXPECT_EQ(game.flow.gameState, GameState::HOST_SETUP);
    EXPECT_EQ(game.connect.rules, kirpich::GameRules{});
}

// Starting to host makes the page's rules the game's, on or off, over an earlier game's; a port that cannot be
// taken leaves them. The waiting screen keeps them for the announce.
TEST(ConnectScreens, StartHostingMakesTheRulesTheGames) {
    Probe      probe;
    const auto w = probe.wiring();
    for (const bool ghost : {true, false}) {
        GameContext game               = atGameRules(w);
        game.connect.rules.ghost       = ghost;
        game.flow.twoPlayerRules.ghost = !ghost;
        frame(game, w, {Action::Start});
        ASSERT_EQ(game.flow.gameState, GameState::HOST_WAITING);
        EXPECT_EQ(game.flow.twoPlayerRules.ghost, ghost);
        EXPECT_EQ(game.connect.rules.ghost, ghost);
    }
    probe.hostAnswer         = std::nullopt;
    GameContext none         = atGameRules(w);
    none.connect.rules.ghost = true;
    frame(none, w, {Action::Start});
    EXPECT_FALSE(none.flow.twoPlayerRules.ghost);
}

// Start hosting on the Game Rules page listens with the password, on the system's pick while the port is blank,
// and opens the waiting screen; a port that cannot be taken keeps the page and says so. Start from any row of the
// page hosts too.
TEST(ConnectScreens, StartHostingOpensTheWaitingScreen) {
    Probe       probe;
    const auto  w    = probe.wiring();
    GameContext game = atHostSetup(w);
    frame(game, w, {Action::MenuRight});
    frame(game, w, {Action::NextField});
    enterField(game, w);
    frame(game, w, {}, "secret");
    frame(game, w, {Action::Start});
    ASSERT_EQ(game.flow.gameState, GameState::GAME_RULES) << "Start from the password goes on to the rules";
    EXPECT_EQ(probe.hosted, 0);
    game.connect.rulesRow = GameRulesRow::START;
    frame(game, w, {Action::Confirm});
    EXPECT_EQ(probe.hosted, 1);
    EXPECT_EQ(probe.hostPassword, "secret");
    EXPECT_EQ(probe.hostPort, 0) << "a blank port asks for the system's pick";
    EXPECT_EQ(game.flow.gameState, GameState::HOST_WAITING);
    EXPECT_EQ(game.connect.hostPort, 52011);
    EXPECT_EQ(game.connect.status, ConnectStatus::WAITING);

    GameContext ghost = atGameRules(w);
    frame(ghost, w, {Action::Start});
    EXPECT_EQ(ghost.flow.gameState, GameState::HOST_WAITING) << "Start hosts from the ghost row";

    Probe refused;
    refused.hostAnswer    = std::nullopt;
    const auto  w2        = refused.wiring();
    GameContext none      = atGameRules(w2);
    none.connect.rulesRow = GameRulesRow::START;
    frame(none, w2, {Action::Confirm});
    EXPECT_EQ(none.flow.gameState, GameState::GAME_RULES);
    EXPECT_EQ(none.connect.status, ConnectStatus::CANNOT_HOST);
}

// The setup screen with the port entered: walked there by NextField, and entered by A.
GameContext atHostPort(const ConnectWiring& w) {
    GameContext game = atHostSetup(w);
    frame(game, w, {Action::NextField});
    frame(game, w, {Action::NextField});
    EXPECT_EQ(game.connect.hostRow, HostSetupRow::PORT);
    enterField(game, w);
    return game;
}

// The port is a number entry, 0 to 65535 in five places, opened at 0 on its first place: it takes the keyboard's
// digits, each replacing the picked place's and moving the pick on, and drops a letter.
TEST(ConnectScreens, TheHostsPortTakesDigits) {
    Probe       probe;
    const auto  w    = probe.wiring();
    GameContext game = atHostPort(w);
    EXPECT_EQ(game.connect.port.places, kirpich::kPortLimit);
    EXPECT_EQ(game.connect.port.high, 65535u);
    frame(game, w, {}, "4a7");
    EXPECT_EQ(game.connect.port.value, 47000u);
    EXPECT_EQ(game.connect.port.place, 2);
    EXPECT_EQ(game.audioCues.square, SquareSfxId::TINK);
    frame(game, w, {Action::MenuUp});
    EXPECT_EQ(game.connect.port.value, 47100u) << "Up steps the picked place";
}

// A typed port is the one the host asks to listen on, Start from inside the entry going on to the Game Rules page
// and Start there hosting, and the waiting screen shows the port taken.
TEST(ConnectScreens, ATypedPortIsListenedOn) {
    Probe       probe;
    const auto  w    = probe.wiring();
    GameContext game = atHostPort(w);
    frame(game, w, {}, "47000");
    frame(game, w, {Action::Start});
    ASSERT_EQ(game.flow.gameState, GameState::GAME_RULES);
    frame(game, w, {Action::Start});
    EXPECT_EQ(probe.hosted, 1);
    EXPECT_EQ(probe.hostPort, 47000);
    EXPECT_EQ(game.flow.gameState, GameState::HOST_WAITING);
    EXPECT_EQ(game.connect.hostPort, 52011) << "what the listen took, not what was typed";
}

// The port as it opens, 00000, asks for the system's pick.
TEST(ConnectScreens, AZeroPortIsTheSystemsPick) {
    Probe       probe;
    const auto  w    = probe.wiring();
    GameContext game = atGameRules(w);
    frame(game, w, {Action::Start});
    EXPECT_EQ(probe.hosted, 1);
    EXPECT_EQ(probe.hostPort, 0);
    EXPECT_EQ(game.flow.gameState, GameState::HOST_WAITING);
}

// No value the entry holds is past the highest port: a typed number past it is held to 65535, which is listened on.
TEST(ConnectScreens, ThePortIsHeldToTheHighest) {
    Probe       probe;
    const auto  w    = probe.wiring();
    GameContext game = atHostPort(w);
    frame(game, w, {}, "7");
    EXPECT_EQ(game.connect.port.value, 65535u) << "70000 is held to the highest";
    frame(game, w, {Action::MenuUp});
    EXPECT_EQ(game.connect.port.value, 65535u) << "an end stop at the top";
    EXPECT_EQ(game.audioCues.square, SquareSfxId::NONE);
    frame(game, w, {Action::Start});
    frame(game, w, {Action::Start});
    EXPECT_EQ(probe.hostPort, 65535);
}

// The port is not kept between games: opening the setup screen from the menu returns it to 0.
TEST(ConnectScreens, OpeningHostGameReturnsThePortToZero) {
    Probe       probe;
    const auto  w    = probe.wiring();
    GameContext game = atHostPort(w);
    frame(game, w, {}, "47000");
    frame(game, w, {Action::Confirm});
    ASSERT_EQ(game.connect.port.value, 47000u);
    frame(game, w, {Action::Back});
    ASSERT_EQ(game.flow.gameState, GameState::CONNECT_MENU);
    frame(game, w, {Action::Confirm});
    ASSERT_EQ(game.flow.gameState, GameState::HOST_SETUP);
    sys::NumberEntry opened;
    sys::openNumberEntry(opened, 0, 0, 65535, kirpich::kPortLimit);
    EXPECT_EQ(game.connect.port, opened);
}

// Leaving the port keeps the cursor on it and the screen up: A keeps what was entered, with TINK; Escape and B put
// back what it held when it was entered, with TINK; the right button does as B does. Entering it again opens it
// where the pick was left.
TEST(ConnectScreens, LeavingThePortKeepsItsRow) {
    Probe      probe;
    const auto w = probe.wiring();

    GameContext kept = atHostPort(w);
    frame(kept, w, {}, "4700");
    frame(kept, w, {Action::Confirm});
    EXPECT_EQ(kept.connect.hostRow, HostSetupRow::PORT);
    EXPECT_FALSE(sys::connectFieldFocused(kept));
    EXPECT_EQ(kept.flow.gameState, GameState::HOST_SETUP);
    EXPECT_EQ(kept.audioCues.square, SquareSfxId::TINK);
    EXPECT_EQ(kept.connect.port.value, 47000u);
    enterField(kept, w);
    EXPECT_EQ(kept.connect.port.place, 0) << "entered again on its first place";

    for (const Action out : {Action::LeaveField, Action::Back}) {
        GameContext game = atHostPort(w);
        frame(game, w, {}, "4700");
        frame(game, w, {out});
        EXPECT_EQ(game.connect.hostRow, HostSetupRow::PORT);
        EXPECT_FALSE(sys::connectFieldFocused(game));
        EXPECT_EQ(game.flow.gameState, GameState::HOST_SETUP);
        EXPECT_EQ(game.audioCues.square, SquareSfxId::TINK);
        EXPECT_EQ(game.connect.port.value, 0u) << "put back";
    }

    GameContext right = atHostPort(w);
    frame(right, w, {}, "4700");
    frame(right, w, {}, {}, sys::PointerState{.cursor = {120, 130}, .onScreen = true, .rightClicked = true});
    EXPECT_EQ(right.flow.gameState, GameState::HOST_SETUP) << "the right button leaves the entry, not the screen";
    EXPECT_FALSE(sys::connectFieldFocused(right));
    EXPECT_EQ(right.connect.port.value, 0u);

    GameContext backspace = atHostPort(w);
    frame(backspace, w, {}, "47\b");
    EXPECT_EQ(backspace.connect.port.value, 47000u) << "Backspace is dropped";
    EXPECT_TRUE(sys::connectFieldFocused(backspace));
}

GameContext atWaiting(const ConnectWiring& w) {
    GameContext game = atGameRules(w);
    frame(game, w, {Action::Start});
    return game;
}

// The waiting host announces on its first frame and every 30 after, and not while a joiner is linked.
TEST(ConnectScreens, TheWaitingHostAnnouncesEveryThirtyTicks) {
    Probe       probe;
    const auto  w    = probe.wiring();
    GameContext game = atWaiting(w);
    for (std::uint32_t i = 0; i < 2 * sys::kAnnounceEveryTicks; ++i) frame(game, w);
    EXPECT_EQ(probe.announced, 2);
    frame(game, w);
    EXPECT_EQ(probe.announced, 3);

    game.link.linked = true;
    for (std::uint32_t i = 0; i < 2 * sys::kAnnounceEveryTicks; ++i) frame(game, w);
    EXPECT_EQ(probe.announced, 3);
}

// A joiner asking to connect opens the approval screen, whatever the host pressed that frame, and no announce
// goes out while it is up.
TEST(ConnectScreens, AKnockOpensTheApprovalScreen) {
    Probe       probe;
    const auto  w    = probe.wiring();
    GameContext game = atWaiting(w);
    probe.stoppedHosting        = 0;
    game.connect.joinerKnocking = true;  // as the transport writes it
    frame(game, w, {Action::Back});
    EXPECT_EQ(game.flow.gameState, GameState::HOST_APPROVAL);
    EXPECT_EQ(probe.stoppedHosting, 0);
    EXPECT_EQ(game.audioCues.square, SquareSfxId::CHANGE_SCREEN);

    for (std::uint32_t i = 0; i < 2 * sys::kAnnounceEveryTicks; ++i) frame(game, w);
    frame(game, w, {Action::Start});
    EXPECT_EQ(game.flow.gameState, GameState::HOST_APPROVAL) << "A and B are the only presses";
    EXPECT_EQ(probe.announced, 0);
    EXPECT_EQ(probe.approved, 0);
    EXPECT_EQ(probe.declined, 0);
}

GameContext atApproval(const ConnectWiring& w) {
    GameContext game            = atWaiting(w);
    game.connect.joinerKnocking = true;
    frame(game, w);
    return game;
}

// A accepts the joiner, and the host waits for its answer; B denies it, and the host waits for another.
TEST(ConnectScreens, TheHostAcceptsOrDeniesTheJoiner) {
    Probe       probe;
    const auto  w    = probe.wiring();
    GameContext game = atApproval(w);
    frame(game, w, {Action::Confirm});
    EXPECT_EQ(probe.approved, 1);
    EXPECT_EQ(probe.declined, 0);
    EXPECT_EQ(game.flow.gameState, GameState::HOST_WAITING);
    EXPECT_EQ(game.connect.status, ConnectStatus::LINKED);
    EXPECT_FALSE(game.connect.joinerKnocking);

    Probe       no;
    const auto  w2     = no.wiring();
    GameContext denied = atApproval(w2);
    frame(denied, w2, {Action::Back});
    EXPECT_EQ(no.approved, 0);
    EXPECT_EQ(no.declined, 1);
    EXPECT_EQ(denied.flow.gameState, GameState::HOST_WAITING);
    EXPECT_EQ(denied.connect.status, ConnectStatus::WAITING);
    frame(denied, w2);
    EXPECT_EQ(no.announced, 1) << "and it announces again";
}

// A joiner that goes while the host decides closes the approval screen.
TEST(ConnectScreens, AJoinerThatGoesClosesTheApprovalScreen) {
    Probe       probe;
    const auto  w               = probe.wiring();
    GameContext game            = atApproval(w);
    game.connect.joinerKnocking = false;
    frame(game, w, {Action::Confirm});
    EXPECT_EQ(probe.approved, 0);
    EXPECT_EQ(game.flow.gameState, GameState::HOST_WAITING);
    EXPECT_EQ(game.connect.status, ConnectStatus::DROPPED);
}

// The host clocks nothing until the joiner it accepted has accepted the game; and the yes of a joiner
// that has gone is not the next one's.
TEST(ConnectScreens, TheHostWaitsForTheJoinersOwnYes) {
    Probe       probe;
    const auto  w    = probe.wiring();
    GameContext game = atApproval(w);
    frame(game, w, {Action::Confirm});
    game.link.linked = true;
    for (int i = 0; i < 30; ++i) frame(game, w);
    EXPECT_TRUE(game.link.outgoing.empty());
    EXPECT_FALSE(game.connect.handshakeClocked);
    EXPECT_EQ(game.connect.status, ConnectStatus::LINKED);

    game.connect.joinerConfirmed = true;  // as the transport writes it when the CONFIRM arrives
    frame(game, w);
    EXPECT_EQ(game.link.outgoing.size(), 1u);

    game.link.linked = false;  // it goes before its answer
    frame(game, w);
    EXPECT_EQ(game.connect.status, ConnectStatus::DROPPED);
    game.link.outgoing          = {};
    game.connect.joinerKnocking = true;
    frame(game, w);
    frame(game, w, {Action::Confirm});
    game.link.linked = true;
    for (int i = 0; i < 30; ++i) frame(game, w);
    EXPECT_TRUE(game.link.outgoing.empty()) << "the next joiner has not answered";
}

// The tick the host holds the joiner's yes it clocks the handshake - once - and goes on as the master.
TEST(ConnectScreens, TheHostClocksTheHandshakeOnceAndGoesOn) {
    Probe       probe;
    const auto  w    = probe.wiring();
    GameContext game = atWaiting(w);
    game.link.linked             = true;
    game.connect.joinerConfirmed = true;
    frame(game, w);
    ASSERT_EQ(game.link.outgoing.size(), 1u);
    EXPECT_EQ(game.link.outgoing[0].kind, kirpich::LinkByteKind::CLOCK);
    EXPECT_EQ(game.link.outgoing[0].byte, static_cast<std::uint8_t>(SerialRole::MASTER));
    EXPECT_EQ(game.link.handshakeWait, sys::kHandshakeWaitTicks);
    EXPECT_EQ(game.connect.status, ConnectStatus::LINKED);

    game.link.outgoing = {};
    for (int i = 0; i < 5; ++i) frame(game, w);
    EXPECT_TRUE(game.link.outgoing.empty()) << "the handshake is clocked once";

    // The joiner's answer: SLAVE, so this copy is the master.
    sys::onShiftArrived(game, static_cast<std::uint8_t>(SerialRole::SLAVE));
    EXPECT_EQ(game.multiplayer.role, SerialRole::MASTER);
    frame(game, w);
    EXPECT_EQ(game.flow.gameState, GameState::INIT_2P_MUSIC_SELECTION);
}

// A joiner that drops before the handshake finishes reads as dropped, and the next one is clocked
// afresh.
TEST(ConnectScreens, AJoinerThatDropsLeavesTheHostWaiting) {
    Probe       probe;
    const auto  w    = probe.wiring();
    GameContext game = atWaiting(w);
    game.link.linked             = true;
    game.connect.joinerConfirmed = true;
    frame(game, w);
    game.link.linked = false;
    frame(game, w);
    EXPECT_EQ(game.connect.status, ConnectStatus::DROPPED);
    EXPECT_FALSE(game.connect.handshakeClocked);
    EXPECT_EQ(game.flow.gameState, GameState::HOST_WAITING);

    game.link.outgoing = {};
    game.link.linked   = true;
    frame(game, w);
    EXPECT_EQ(game.link.outgoing.size(), 1u) << "the next joiner is clocked";
}

// A handshake that runs out with no answer reads as dropped and is clocked afresh.
TEST(ConnectScreens, AnUnansweredHandshakeIsClockedAgain) {
    Probe       probe;
    const auto  w    = probe.wiring();
    GameContext game = atWaiting(w);
    game.link.linked             = true;
    game.connect.joinerConfirmed = true;
    frame(game, w);
    game.multiplayer.transferCompleted = 1;  // the wait ran out with nothing read
    game.link.outgoing                 = {};
    frame(game, w);
    EXPECT_EQ(game.connect.status, ConnectStatus::DROPPED);
    EXPECT_FALSE(game.connect.handshakeClocked);
    EXPECT_EQ(game.flow.gameState, GameState::HOST_WAITING);
    frame(game, w);
    EXPECT_EQ(game.link.outgoing.size(), 1u);
}

// B stops hosting and returns to the Game Rules page that started it, the cursor on start hosting.
TEST(ConnectScreens, BackFromWaitingStopsHosting) {
    Probe       probe;
    const auto  w    = probe.wiring();
    GameContext game = atWaiting(w);
    probe.stoppedHosting = 0;  // the menu gave the old link up as it opened
    frame(game, w, {Action::Back});
    EXPECT_EQ(probe.stoppedHosting, 1);
    EXPECT_EQ(game.flow.gameState, GameState::GAME_RULES);
    EXPECT_EQ(game.connect.rulesRow, GameRulesRow::START);
    EXPECT_EQ(game.connect.status, ConnectStatus::IDLE);
    EXPECT_EQ(game.connect.hostPort, 0);
}

// ── The installer ───────────────────────────────────────────────────────────────────────────────

TEST(ConnectScreens, TheInstallerFillsTheNineSlots) {
    Probe                    probe;
    sys::GameStateDispatcher dispatcher;
    sys::installConnectScreens(dispatcher, probe.wiring());
    for (const GameState state : {GameState::CONNECT_MENU, GameState::CONNECT_DIRECT,
                                  GameState::CONNECT_SEARCH, GameState::HOST_SETUP,
                                  GameState::HOST_WAITING, GameState::GAME_RULES,
                                  GameState::HOST_APPROVAL, GameState::JOIN_WAITING,
                                  GameState::JOIN_CONFIRM}) {
        GameContext game;
        game.flow.gameState         = state;
        game.connect.joinerKnocking = state == GameState::HOST_APPROVAL;
        dispatcher.tick(game, retropp::ActionSet{});
        EXPECT_EQ(game.connect.tick, 1u) << "state " << static_cast<int>(state);
    }
}

// A byte clocked to a copy on any connect screen elects its role and leaves the screen up, as it does on
// the title screen.
TEST(ConnectScreens, AClockOnAnyConnectScreenElectsTheRole) {
    for (const GameState state : {GameState::CONNECT_MENU, GameState::CONNECT_DIRECT,
                                  GameState::CONNECT_SEARCH, GameState::HOST_SETUP,
                                  GameState::HOST_WAITING, GameState::GAME_RULES,
                                  GameState::HOST_APPROVAL, GameState::JOIN_WAITING,
                                  GameState::JOIN_CONFIRM}) {
        GameContext game;
        game.flow.gameState = state;
        sys::onClockArrived(game, static_cast<std::uint8_t>(SerialRole::MASTER), true);
        EXPECT_EQ(game.multiplayer.role, SerialRole::SLAVE) << "state " << static_cast<int>(state);
        EXPECT_EQ(game.flow.gameState, state);
    }
}

// ── The pictures ────────────────────────────────────────────────────────────────────────────────

TEST(ConnectScreens, TheMenuDrawsTheUnfinishedRowsDimmed) {
    kirpich::ConnectState ui;
    const auto layers = kirpich::render::ConnectScreen(ui, GameState::CONNECT_MENU, {}, {}, std::nullopt, {}, true, kAtlas, kRamp);
    ASSERT_EQ(layers.size(), 2u);
    const auto content = contentOf(layers);
    expectDrawn(content, kirpich::render::Glyphs("room", 40, 79, 8, kAtlas, kRamp), "the room row, live");
    for (const int y : {39, 90}) {
        expectDrawn(content, kirpich::render::DimGlyphs("tournament", 40, y, 8, kAtlas, kRamp),
                    "a tournament row");
    }
    expectDrawn(content, kirpich::render::Glyphs("game", 40, 68, 8, kAtlas, kRamp), "the game row");
    expectDrawn(content, kirpich::render::Glyphs("connect", 24, 6, 8, kAtlas, kRamp), "a heading");
    expectDrawn(content, kirpich::render::Glyphs("-", 24, 17, 8, kAtlas, kRamp), "the cursor");
}

// The address field draws a place to a glyph inside the screen's margins: sixteen to a line from
// x 16, each line 16 below the last, with the arrows over and under the picked place.
TEST(ConnectScreens, TheAddressFieldDrawsItsPlacesAndArrows) {
    kirpich::ConnectState ui;
    sys::openTextField(ui.address, kirpich::kAddressLimit);
    sys::typeIntoTextField(ui.address, "abcdefghijklmnopqrstuv");  // 22: the pick on place 22
    ui.fieldEntered    = true;
    const auto content = contentOf(
        kirpich::render::ConnectScreen(ui, GameState::CONNECT_DIRECT, {}, {}, std::nullopt, {}, true, kAtlas, kRamp));

    expectDrawn(content, kirpich::render::SelectedGlyphs("a", 16, 48, 8, kAtlas, kRamp), "place 0");
    expectDrawn(content, kirpich::render::SelectedGlyphs("p", 136, 48, 8, kAtlas, kRamp), "place 15");
    expectDrawn(content, kirpich::render::SelectedGlyphs("q", 16, 64, 8, kAtlas, kRamp), "place 16");
    const auto up = named(content, "connect-field-address-up");
    ASSERT_TRUE(up.has_value());
    EXPECT_EQ(up->x, 64);
    EXPECT_EQ(up->y, 56);
    const auto down = named(content, "connect-field-address-down");
    ASSERT_TRUE(down.has_value());
    EXPECT_EQ(down->y, 72);
    for (const retropp::Sprite& s : content) {
        if (s.y >= 48 && s.y <= 80) {
            EXPECT_GE(s.x, 16) << s.key.value << " runs into the left margin";
            EXPECT_LE(s.x + 8, 144) << s.key.value << " runs into the right margin";
        }
    }

    // Another row on the cursor: the address draws plainly, with no arrows.
    ui.directRow = ConnectDirectRow::CONNECT;
    const auto plain = contentOf(
        kirpich::render::ConnectScreen(ui, GameState::CONNECT_DIRECT, {}, {}, std::nullopt, {}, true, kAtlas, kRamp));
    expectDrawn(plain, kirpich::render::Glyphs("a", 16, 48, 8, kAtlas, kRamp), "place 0, unfocused");
    EXPECT_FALSE(named(plain, "connect-field-address-up").has_value());

    // The cursor on the address's row without entering it: plain too, with no arrows.
    ui.directRow        = ConnectDirectRow::ADDRESS;
    ui.fieldEntered     = false;
    const auto onTheRow = contentOf(
        kirpich::render::ConnectScreen(ui, GameState::CONNECT_DIRECT, {}, {}, std::nullopt, {}, true, kAtlas, kRamp));
    expectDrawn(onTheRow, kirpich::render::Glyphs("a", 16, 48, 8, kAtlas, kRamp), "place 0, not entered");
    EXPECT_FALSE(named(onTheRow, "connect-field-address-up").has_value());
}

// The underscore is the bottom row of its cell inked short of both edges, so two side by side stand
// apart; it is the extras sheet's cell 8, and `_` draws it through the run's ink.
TEST(ConnectScreens, TheUnderscoreGlyph) {
    EXPECT_EQ(kirpich::render::kUnderscoreCell, 8);
    const auto plane = kirpich::render::glyphIndices(kirpich::render::kUnderscoreArt);
    for (std::size_t row = 0; row < 8; ++row) {
        for (std::size_t col = 0; col < 8; ++col) {
            const bool ink = row == 7 && col >= 1 && col <= 6;
            EXPECT_EQ(plane[row * 8 + col], ink ? 0 : 1) << row << "," << col;
        }
    }
    const kirpich::render::Sprites run = kirpich::render::DimGlyphs("a_", 16, 24, 8, kAtlas, kRamp);
    ASSERT_EQ(run.size(), 2u);
    EXPECT_EQ(run[1].atlas, kAtlas.glyphExtras);
    EXPECT_EQ(run[1].tile, kirpich::render::kUnderscoreCell);
    EXPECT_EQ(run[1].palette, kAtlas.palettes[kRamp].fontSpriteDim);
    EXPECT_EQ(run[1].x, 24);
}

// A place nothing is written in shows an underscore in the field's ink: plain on a field the cursor
// is not on, dimmed in a locked one.
TEST(ConnectScreens, AnEmptyPlaceShowsAnUnderscore) {
    kirpich::ConnectState ui;
    sys::openTextField(ui.address, kirpich::kAddressLimit);
    sys::openTextField(ui.password, kirpich::kPasswordLimit);
    sys::typeIntoTextField(ui.address, "ab");
    ui.directRow       = ConnectDirectRow::CONNECT;
    const auto content = contentOf(
        kirpich::render::ConnectScreen(ui, GameState::CONNECT_DIRECT, {}, {}, std::nullopt, {}, true, kAtlas, kRamp));
    expectDrawn(content, kirpich::render::Glyphs("_", 32, 48, 8, kAtlas, kRamp), "place 2");
    expectDrawn(content, kirpich::render::Glyphs("_", 72, 80, 8, kAtlas, kRamp), "place 39");
    expectDrawn(content, kirpich::render::Glyphs("b", 24, 48, 8, kAtlas, kRamp), "place 1, written");

    // The host's password while open: a locked field, its underscores dimmed.
    kirpich::ConnectState host;
    sys::openTextField(host.password, kirpich::kPasswordLimit);
    const auto locked = contentOf(
        kirpich::render::ConnectScreen(host, GameState::HOST_SETUP, {}, {}, std::nullopt, {}, true, kAtlas, kRamp));
    expectDrawn(locked, kirpich::render::DimGlyphs("_", 16, 64, 8, kAtlas, kRamp), "the locked field");
}

// The status line draws the status's words centered at the bottom.
TEST(ConnectScreens, TheStatusLineSaysWhatTheScreenIsDoing) {
    kirpich::ConnectState ui;
    ui.status          = ConnectStatus::REFUSED_PASSWORD;
    const auto content = contentOf(
        kirpich::render::ConnectScreen(ui, GameState::CONNECT_DIRECT, {}, {}, std::nullopt, {}, true, kAtlas, kRamp));
    expectDrawn(content, kirpich::render::Glyphs("wrong password", 24, 136, 8, kAtlas, kRamp),
                "the status");
}

// The waiting screen shows the address another copy dials, the port, and the password while keyed.
TEST(ConnectScreens, TheWaitingScreenShowsWhereToDial) {
    kirpich::ConnectState ui;
    ui.hostPort  = 52011;
    ui.hostKeyed = true;
    ui.status    = ConnectStatus::WAITING;
    sys::openTextField(ui.password, kirpich::kPasswordLimit);
    sys::typeIntoTextField(ui.password, "secret");
    const auto content = contentOf(kirpich::render::ConnectScreen(
        ui, GameState::HOST_WAITING, {}, "192.168.1.42", std::nullopt, {}, true, kAtlas, kRamp));
    expectDrawn(content, kirpich::render::Glyphs("192.168.1.42", 24, 64, 8, kAtlas, kRamp), "the address");
    expectDrawn(content, kirpich::render::Glyphs("port 52011", 24, 80, 8, kAtlas, kRamp), "the port");
    expectDrawn(content, kirpich::render::Glyphs("secret", 24, 104, 8, kAtlas, kRamp), "the password");
    expectDrawn(content, kirpich::render::Glyphs("waiting", 52, 32, 8, kAtlas, kRamp), "the status");
}

// The host's setup draws its four rows, the port under the password and set game rules last on the line start
// hosting had, with the cursor before the row it is on. Nothing else stands on the page: no start hosting, no
// status line.
TEST(ConnectScreens, TheHostSetupDrawsSetGameRulesLast) {
    kirpich::ConnectState ui;
    sys::openNumberEntry(ui.port, 0, 0, 65535, kirpich::kPortLimit);
    ui.status = ConnectStatus::CANNOT_HOST;
    struct At {
        HostSetupRow row;
        int          y;
    };
    for (const At at : {At{HostSetupRow::MODE, 32}, At{HostSetupRow::PASSWORD, 48}, At{HostSetupRow::PORT, 88},
                        At{HostSetupRow::RULES, 120}}) {
        ui.hostRow         = at.row;
        const auto content = contentOf(
            kirpich::render::ConnectScreen(ui, GameState::HOST_SETUP, {}, {}, std::nullopt, {}, true, kAtlas, kRamp));
        expectDrawn(content, kirpich::render::Glyphs("host game", 44, 16, 8, kAtlas, kRamp), "the heading");
        expectDrawn(content, kirpich::render::Glyphs("mode", 24, 32, 8, kAtlas, kRamp), "mode");
        expectDrawn(content, kirpich::render::Glyphs("port", 24, 88, 8, kAtlas, kRamp), "port");
        expectDrawn(content, kirpich::render::Glyphs("set game rules", 24, 120, 8, kAtlas, kRamp),
                    "set game rules");
        expectDrawn(content, kirpich::render::Glyphs("-", 8, at.y, 8, kAtlas, kRamp), "the cursor");
        for (const retropp::Sprite& sprite : content) {
            EXPECT_LT(sprite.y, 136) << sprite.key.value << ": nothing on the status line";
        }
    }
}

// The host's port entry: five digits from x 80 on the port row's line, plain while it is not entered; entered, the
// digits are drawn selected with an arrow over and under the picked digit and either side where the pick can move.
TEST(ConnectScreens, TheHostsPortEntryDrawsItsDigits) {
    kirpich::ConnectState ui;
    sys::openNumberEntry(ui.port, 0, 0, 65535, kirpich::kPortLimit);
    ui.hostRow         = HostSetupRow::MODE;
    const auto zero    = contentOf(
        kirpich::render::ConnectScreen(ui, GameState::HOST_SETUP, {}, {}, std::nullopt, {}, true, kAtlas, kRamp));
    expectDrawn(zero, kirpich::render::Glyphs("00000", 80, 88, 8, kAtlas, kRamp), "five zeros");
    EXPECT_FALSE(named(zero, "connect-port-up").has_value()) << "no arrows off the entry";

    ui.port.value        = 47;
    ui.hostRow           = HostSetupRow::PORT;
    const auto notInside = contentOf(
        kirpich::render::ConnectScreen(ui, GameState::HOST_SETUP, {}, {}, std::nullopt, {}, true, kAtlas, kRamp));
    expectDrawn(notInside, kirpich::render::Glyphs("00047", 80, 88, 8, kAtlas, kRamp), "the cursor on the row only");
    EXPECT_FALSE(named(notInside, "connect-port-up").has_value());

    ui.fieldEntered    = true;
    ui.port.place      = 3;
    const auto focused = contentOf(
        kirpich::render::ConnectScreen(ui, GameState::HOST_SETUP, {}, {}, std::nullopt, {}, true, kAtlas, kRamp));
    expectDrawn(focused, kirpich::render::SelectedGlyphs("00047", 80, 88, 8, kAtlas, kRamp), "the port's digits");
    const auto up = named(focused, "connect-port-up");
    ASSERT_TRUE(up.has_value());
    EXPECT_EQ(up->x, 104) << "over the picked place, the fourth";
    EXPECT_EQ(up->y, 80);
    const auto down = named(focused, "connect-port-down");
    ASSERT_TRUE(down.has_value());
    EXPECT_EQ(down->y, 96);
    EXPECT_EQ(named(focused, "connect-port-left")->x, 72);
    EXPECT_EQ(named(focused, "connect-port-right")->x, 120);
    for (const retropp::Sprite& s : focused) {
        if (s.y == 88) EXPECT_LE(s.x + 8, 144) << s.key.value << " runs into the right margin";
    }
}

// The Game Rules page draws its heading and the ghost row, the value where the mode's value is and one arrow, on
// the side the rule can step to, and start hosting on the setup screens' last line.
TEST(ConnectScreens, GameRulesDrawsTheGhostRule) {
    EXPECT_TRUE(kirpich::render::connectScreenShown(GameState::GAME_RULES));
    for (const bool on : {false, true}) {
        kirpich::ConnectState ui;
        ui.rules.ghost     = on;
        const auto layers  = kirpich::render::ConnectScreen(ui, GameState::GAME_RULES, {}, {}, std::nullopt, {}, true,
                                                            kAtlas, kRamp);
        const auto content = contentOf(layers);
        expectDrawn(content, kirpich::render::Glyphs("game rules", 40, 16, 8, kAtlas, kRamp),
                    "the heading");
        expectDrawn(content, kirpich::render::Glyphs("start hosting", 24, 120, 8, kAtlas, kRamp), "start hosting");
        expectDrawn(content, kirpich::render::Glyphs("ghost", 24, 32, 8, kAtlas, kRamp), "the label");
        expectDrawn(content, kirpich::render::Glyphs(on ? "on" : "off", 80, 32, 8, kAtlas, kRamp),
                    "the value");
        expectDrawn(content, kirpich::render::Glyphs("-", 8, 32, 8, kAtlas, kRamp), "the cursor");

        const auto left  = named(content, "ghost-left");
        const auto right = named(content, "ghost-right");
        EXPECT_EQ(left.has_value(), on);
        EXPECT_EQ(right.has_value(), !on);
        if (left) EXPECT_EQ(left->x, 72);
        if (right) EXPECT_EQ(right->x, 144);
    }
}

// The search screen shows a found host's rules under its port, for an open host and a keyed one.
TEST(ConnectScreens, TheSearchScreenShowsTheHostsRules) {
    for (const bool keyed : {false, true}) {
        for (const bool on : {false, true}) {
            kirpich::ConnectState ui;
            sys::openTextField(ui.password, kirpich::kPasswordLimit);
            ui.found              = found("10.0.0.9", 4000, keyed);
            ui.found->rules.ghost = on;
            const auto layers  = kirpich::render::ConnectScreen(ui, GameState::CONNECT_SEARCH, {}, {}, std::nullopt, {}, true,
                                                                kAtlas, kRamp);
            const auto content = contentOf(layers);
            expectDrawn(content, kirpich::render::Glyphs("port 4000", 24, 56, 8, kAtlas, kRamp),
                        "the port");
            expectDrawn(content,
                        kirpich::render::Glyphs(on ? "ghost on" : "ghost off", 24, 64, 8, kAtlas, kRamp),
                        "the rules");
        }
    }
}

// ── The notices ─────────────────────────────────────────────────────────────────────────────────

namespace {

// The content's text, a line to a string, top to bottom, read back from where the glyphs stand: what a
// player reads, with the gap between two words as a space.
std::vector<std::string> readBack(std::span<const retropp::Sprite> content) {
    constexpr std::string_view kCharacters = "abcdefghijklmnopqrstuvwxyz0123456789.-:|()";
    std::map<int, std::map<int, char>> placed;
    for (const retropp::Sprite& s : content) {
        for (const char c : kCharacters) {
            const auto one =
                kirpich::render::Glyphs(std::string_view{&c, 1}, s.x, s.y, 8, kAtlas, kRamp);
            if (one.size() == 1 && one[0].atlas == s.atlas && one[0].tile == s.tile) {
                placed[s.y][s.x] = c;
            }
        }
    }
    std::vector<std::string> lines;
    for (const auto& [y, row] : placed) {
        std::string line;
        int         next = row.begin()->first;
        for (const auto& [x, c] : row) {
            line.append(static_cast<std::size_t>((x - next) / 8), ' ');
            line += c;
            next = x + 8;
        }
        lines.push_back(line);
    }
    return lines;
}

// What a screen says with nobody's profile known: the words alone, with no card under them.
std::vector<std::string> screenText(const kirpich::ConnectState& ui, GameState state,
                                    const kirpich::GameRules& rules = {}) {
    return readBack(contentOf(kirpich::render::ConnectScreen(ui, state, rules, {}, std::nullopt, {}, true, kAtlas, kRamp)));
}

using Text = std::vector<std::string>;
using kirpich::LinkedProfile;
using kirpich::render::Glyphs;

constexpr std::array kNotices{GameState::HOST_APPROVAL, GameState::JOIN_WAITING, GameState::JOIN_CONFIRM};

// The sheet that stands for the other player's uploaded icon.
const kirpich::render::IconSheet kOtherIcon{.id = static_cast<retropp::AtlasId>(88), .uploaded = true};

// A notice with the other player's profile known, or not.
struct Notice {
    std::vector<retropp::Sprite> content;
    std::vector<retropp::Region> regions;
};

Notice notice(const kirpich::ConnectState& ui, GameState state, const std::optional<LinkedProfile>& other) {
    const auto layers =
        kirpich::render::ConnectScreen(ui, state, {}, {}, other, kOtherIcon, true, kAtlas, kRamp);
    const auto content = contentOf(layers);
    return {.content = {content.begin(), content.end()}, .regions = layers.back().regions};
}

// A filled bar, as where it stands and how big it is.
struct Bar {
    std::string key;
    float       x, y, w, h;

    friend bool operator==(const Bar&, const Bar&) = default;
};

std::vector<Bar> barsOf(const std::vector<retropp::Region>& regions) {
    std::vector<Bar> bars;
    for (const retropp::Region& r : regions) {
        const auto& points = r.shape.points;
        const auto [left, right] = std::minmax_element(
            points.begin(), points.end(), [](const auto& a, const auto& b) { return a.x < b.x; });
        const auto [top, bottom] = std::minmax_element(
            points.begin(), points.end(), [](const auto& a, const auto& b) { return a.y < b.y; });
        bars.push_back({r.key.value, left->x, top->y, right->x - left->x, bottom->y - top->y});
    }
    return bars;
}

}  // namespace

// None of the three notices has a field for the keyboard to type into.
TEST(ConnectScreens, NoNoticeTakesTyping) {
    for (const GameState state :
         {GameState::HOST_APPROVAL, GameState::JOIN_WAITING, GameState::JOIN_CONFIRM}) {
        GameContext game;
        game.flow.gameState = state;
        EXPECT_FALSE(sys::connectFieldFocused(game)) << "state " << static_cast<int>(state);
        EXPECT_TRUE(kirpich::render::connectScreenShown(state)) << "state " << static_cast<int>(state);
    }
}

// The approval screen names the joiner by its username, whatever its address; a joiner with none is a
// player, with its address in parentheses when that is known.
TEST(ConnectScreens, TheApprovalScreenNamesTheJoiner) {
    kirpich::ConnectState ui;
    const auto            asks = [&ui](const LinkedProfile& joiner) {
        Text       lines = readBack(notice(ui, GameState::HOST_APPROVAL, joiner).content);
        std::erase_if(lines, [](const std::string& line) {
            return line.starts_with("score") || line.starts_with("won-lost") || line == "player";
        });
        return lines;
    };
    LinkedProfile unnamed;
    EXPECT_EQ(asks(unnamed), (Text{"host game", "a player", "wants to join", "a accept  b deny"}));

    ui.joinerName = kirpich::addressPlaces("192.168.1.77");
    EXPECT_EQ(asks(unnamed),
              (Text{"host game", "a player", "(192.168.1.77)", "wants to join", "a accept  b deny"}));

    const auto named = notice(ui, GameState::HOST_APPROVAL, two_player_test::standInProfile("luigi-64", 7));
    expectDrawn(named.content, Glyphs("luigi-64", 48, 32, 8, kAtlas, kRamp), "the username");
    expectDrawn(named.content, Glyphs("wants to join", 28, 40, 8, kAtlas, kRamp), "the words under it");
    const Text lines = readBack(named.content);
    EXPECT_TRUE(std::none_of(lines.begin(), lines.end(), [](const std::string& line) {
        return line.find("192") != std::string::npos;
    })) << "a named joiner's address is not shown";
}

// Nobody's card is drawn, and no border, until the other player's profile has arrived.
TEST(ConnectScreens, ANoticeHasNoCardWithoutAProfile) {
    const kirpich::ConnectState ui;
    for (const GameState state : kNotices) {
        const Notice shown = notice(ui, state, std::nullopt);
        EXPECT_TRUE(shown.regions.empty()) << "state " << static_cast<int>(state);
        for (const retropp::Sprite& s : shown.content) {
            EXPECT_TRUE(s.y + 8 <= 92 || s.y >= 124) << s.key.value << " in the card's place";
        }
    }
}

// All three notices draw the same card in the lower half: the border at the box's edges in the darkest
// shade, the name beside the picture, under it the score, whose ten digits clear its label, and under that
// the won-lost record, its value ending where the score's does.
TEST(ConnectScreens, EveryNoticeDrawsTheOtherPlayersCard) {
    const kirpich::ConnectState ui;
    LinkedProfile other = two_player_test::standInProfile("eight888", 4'294'967'295);
    other.figures.matchesWon  = 12;
    other.figures.matchesLost = 3;
    for (const GameState state : kNotices) {
        const Notice shown = notice(ui, state, other);
        expectDrawn(shown.content, Glyphs("eight888", 28, 96, 8, kAtlas, kRamp), "the name");
        expectDrawn(shown.content, Glyphs("score", 28, 104, 8, kAtlas, kRamp), "the label");
        expectDrawn(shown.content, Glyphs("4294967295", 72, 104, 8, kAtlas, kRamp), "the score");
        expectDrawn(shown.content, Glyphs("won-lost", 28, 112, 8, kAtlas, kRamp), "the record's label");
        expectDrawn(shown.content, Glyphs("12-3", 120, 112, 8, kAtlas, kRamp), "the record");
        EXPECT_EQ(barsOf(shown.regions),
                  (std::vector<Bar>{{"connect-card-top", 4, 92, 152, 1},
                                    {"connect-card-bottom", 4, 123, 152, 1},
                                    {"connect-card-left", 4, 93, 1, 30},
                                    {"connect-card-right", 155, 93, 1, 30}}))
            << "state " << static_cast<int>(state);
        for (const retropp::Region& bar : shown.regions) {
            ASSERT_EQ(bar.effects.size(), 1u);
            EXPECT_EQ(bar.effects[0].fill, kirpich::render::shadesOf(kAtlas, kRamp)[0]);
        }
    }
}

// The card's picture: the drawn icon from the sheet given; the face of the role the other player takes for
// a named player with none, Luigi's for the joiner and Mario's for the host; and the question mark for a
// player with no username, whatever they drew.
TEST(ConnectScreens, TheCardsPictureIsTheOtherPlayers) {
    const kirpich::ConnectState ui;
    const LinkedProfile         drawn = two_player_test::standInProfile("a", 0);
    LinkedProfile               plain = drawn;
    plain.iconEdited                  = false;
    LinkedProfile unnamed             = drawn;
    unnamed.name.reset();

    for (const GameState state : kNotices) {
        const bool host = state == GameState::HOST_APPROVAL;
        const auto icon = named(notice(ui, state, drawn).content, "connect-card-icon");
        ASSERT_TRUE(icon.has_value()) << "state " << static_cast<int>(state);
        EXPECT_EQ(icon->atlas, kOtherIcon.id);
        EXPECT_EQ(icon->x, 8);
        EXPECT_EQ(icon->y, 96);

        const auto face = named(notice(ui, state, plain).content, "connect-card-face-tl");
        ASSERT_TRUE(face.has_value()) << "state " << static_cast<int>(state);
        EXPECT_EQ(face->tile, (host ? 0xC0 : 0xAE) - 0x30) << (host ? "the joiner is" : "the host is");
        EXPECT_EQ(face->x, 8);

        const auto content = notice(ui, state, unnamed).content;
        EXPECT_TRUE(named(content, "connect-card-unnamed-tl").has_value());
        EXPECT_FALSE(named(content, "connect-card-icon").has_value());
        expectDrawn(content, Glyphs("player", 28, 96, 8, kAtlas, kRamp), "the name that stands for none");
    }
}

// The joiner's waiting screen names the host under the heading of the screen it dialed from, and its dots
// grow from one to three and start again while the words stay put.
TEST(ConnectScreens, TheJoinersWaitShowsTheHostAndItsDots) {
    kirpich::ConnectState ui;
    ui.joinedHost = kirpich::addressPlaces("192.168.1.42");
    ui.joinedPort = 52011;
    const auto at = [&ui](std::uint32_t tick, std::string_view dots) {
        ui.tick = tick;
        EXPECT_EQ(screenText(ui, GameState::JOIN_WAITING),
                  (Text{"direct", "awaiting", "approval from", "host", "192.168.1.42",
                        "port 52011" + std::string{dots}}))
            << "tick " << tick;
        const auto layers =
            kirpich::render::ConnectScreen(ui, GameState::JOIN_WAITING, {}, {}, std::nullopt, {}, true, kAtlas, kRamp);
        expectDrawn(contentOf(layers), kirpich::render::Glyphs("port 52011", 40, 64, 8, kAtlas, kRamp),
                    "the port");
    };
    at(0, ".");
    at(19, ".");
    at(20, "..");
    at(40, "...");
    at(59, "...");
    at(60, ".");

    ui.joinedFrom = GameState::CONNECT_SEARCH;
    EXPECT_EQ(screenText(ui, GameState::JOIN_WAITING).front(), "search");
}

// The confirm screen shows the host and the rules it was welcomed with: the ones that are on, or none.
TEST(ConnectScreens, TheConfirmScreenShowsTheHostAndItsRules) {
    kirpich::ConnectState ui;
    ui.joinedHost = kirpich::addressPlaces("192.168.1.42");
    ui.joinedPort = 52011;
    EXPECT_EQ(screenText(ui, GameState::JOIN_CONFIRM, {.ghost = true}),
              (Text{"direct", "host", "192.168.1.42", "port 52011", "connected", "game rules:", "ghost | wins 4",
                    "a accept  b deny"}));
    EXPECT_EQ(screenText(ui, GameState::JOIN_CONFIRM, {.ghost = false}),
              (Text{"direct", "host", "192.168.1.42", "port 52011", "connected", "game rules:", "wins 4",
                    "a accept  b deny"}));
    EXPECT_EQ(screenText(ui, GameState::JOIN_CONFIRM, {.ghost = true, .wins = 255}),
              (Text{"direct", "host", "192.168.1.42", "port 52011", "connected", "game rules:", "ghost | wins 255",
                    "a accept  b deny"}));
}

// The longest host an address holds is cut to two lines, so every line of the confirm screen stands above
// the card and inside the margins.
TEST(ConnectScreens, TheLongestHostFitsTheConfirmScreen) {
    kirpich::ConnectState ui;
    ui.joinedHost = kirpich::addressPlaces("0000:0000:0000:0000:0000:ffff:192.168.100.200x");
    ui.joinedPort = 65535;
    const auto layers = kirpich::render::ConnectScreen(ui, GameState::JOIN_CONFIRM, {.ghost = true}, {},
                                                       std::nullopt, {}, true, kAtlas, kRamp);
    int        lowest = 0;
    for (const retropp::Sprite& s : contentOf(layers)) {
        EXPECT_GE(s.x, 16) << s.key.value;
        EXPECT_LE(s.x + 8, 144) << s.key.value;
        if (s.y != 132) lowest = std::max(lowest, s.y);
    }
    EXPECT_EQ(lowest, 32 + 6 * 8) << "seven lines";
    EXPECT_LE(lowest + 8, 92);
    EXPECT_EQ(screenText(ui, GameState::JOIN_CONFIRM, {.ghost = true}),
              (Text{"direct", "host", "0000:0000:0000:0", "000:0000:ffff:19", "port 65535", "connected",
                    "game rules:", "ghost | wins 4", "a accept  b deny"}));
}

// A passage wraps on words and starts a line of its own, and a word longer than a line is cut to fit.
TEST(ConnectScreens, ANoticesPassagesWrapAndNeverShareALine) {
    const std::vector<std::string_view> passages{"wants to connect now", "host", "abcdefghijklmnopqrst"};
    const auto lines = readBack(kirpich::render::NoticeLines(passages, 32, 12, 16, 2, kAtlas, kRamp));
    EXPECT_EQ(lines, (Text{"wants to connect", "now", "host", "abcdefghijklmnop", "qrst.."}));
    EXPECT_EQ(kirpich::render::noticeLineCount(passages, 16), 5);
}

// A status that waits on the network has its dots, after words that stay centered; one that does not has
// none.
TEST(ConnectScreens, OnlyAWaitHasDots) {
    using kirpich::render::Glyphs;
    using kirpich::render::StatusLine;
    const auto same = [](const kirpich::render::Sprites& got, const kirpich::render::Sprites& want) {
        EXPECT_EQ(got.size(), want.size());
        expectDrawn(got, want, "the line");
    };
    same(StatusLine(ConnectStatus::SEARCHING, 0, 32, kAtlas, kRamp),
         Glyphs("searching.", 44, 32, 8, kAtlas, kRamp));
    same(StatusLine(ConnectStatus::SEARCHING, 40, 32, kAtlas, kRamp),
         Glyphs("searching...", 44, 32, 8, kAtlas, kRamp));
    same(StatusLine(ConnectStatus::WAITING, 20, 32, kAtlas, kRamp),
         Glyphs("waiting..", 52, 32, 8, kAtlas, kRamp));
    same(StatusLine(ConnectStatus::LINKED, 0, 32, kAtlas, kRamp),
         Glyphs("linked.", 56, 32, 8, kAtlas, kRamp));
    same(StatusLine(ConnectStatus::NO_ANSWER, 40, 32, kAtlas, kRamp),
         Glyphs("no answer", 44, 32, 8, kAtlas, kRamp));
    same(StatusLine(ConnectStatus::DECLINED, 40, 32, kAtlas, kRamp),
         Glyphs("host declined", 28, 32, 8, kAtlas, kRamp));
    EXPECT_TRUE(StatusLine(ConnectStatus::IDLE, 40, 32, kAtlas, kRamp).empty());
}

// The vertical bar is a two-pixel stroke down its cell, the extras sheet's cell 9.
TEST(ConnectScreens, TheBarGlyph) {
    EXPECT_EQ(kirpich::render::kBarCell, 9);
    const auto plane = kirpich::render::glyphIndices(kirpich::render::kBarArt);
    for (std::size_t row = 0; row < 8; ++row) {
        for (std::size_t col = 0; col < 8; ++col) {
            EXPECT_EQ(plane[row * 8 + col], col == 3 || col == 4 ? 0 : 1) << row << "," << col;
        }
    }
    const kirpich::render::Sprites run = kirpich::render::Glyphs("|", 16, 24, 8, kAtlas, kRamp);
    ASSERT_EQ(run.size(), 1u);
    EXPECT_EQ(run[0].atlas, kAtlas.glyphExtras);
    EXPECT_EQ(run[0].tile, kirpich::render::kBarCell);
}

// ── The mouse past the menu ─────────────────────────────────────────────────────────────────────

namespace {

sys::PointerState moveTo(int x, int y) { return {.cursor = {x, y}, .onScreen = true, .moved = true}; }
sys::PointerState clickAt(int x, int y) { return {.cursor = {x, y}, .onScreen = true, .clicked = true}; }
constexpr sys::PointerState kRightClick{.cursor = {80, 70}, .onScreen = true, .rightClicked = true};

}  // namespace

// The right button goes back one step: in an entered field the step is out of the field, the screen and the
// row kept and what is written kept; a second right click then leaves the screen. The back arrow leaves the
// screen from inside a field too. On the direct screen, the search screen and the host's setup.
TEST(ConnectScreens, ARightClickLeavesAnEnteredFieldFirst) {
    for (const bool arrow : {false, true}) {
        const sys::PointerState back = arrow ? clickAt(8, 8) : kRightClick;
        Probe                   probe;
        probe.heardAnswer = found("10.0.0.9", 4000, true);
        const auto w      = probe.wiring();

        GameContext direct = atAddress(w);
        frame(direct, w, {}, "10.0.0.2:4000");
        frame(direct, w, {}, {}, back);
        if (arrow) {
            EXPECT_EQ(direct.flow.gameState, GameState::CONNECT_MENU) << "the arrow leaves the screen";
        } else {
            EXPECT_EQ(direct.flow.gameState, GameState::CONNECT_DIRECT);
            EXPECT_EQ(direct.connect.directRow, ConnectDirectRow::ADDRESS);
            EXPECT_FALSE(sys::connectFieldFocused(direct));
            EXPECT_EQ(sys::textFieldValue(direct.connect.address), "10.0.0.2:4000");
            frame(direct, w, {}, {}, back);
            EXPECT_EQ(direct.flow.gameState, GameState::CONNECT_MENU);
        }

        GameContext search = atSearch(w);
        frame(search, w);
        enterField(search, w);
        frame(search, w, {}, {}, back);
        EXPECT_EQ(search.flow.gameState, arrow ? GameState::CONNECT_MENU : GameState::CONNECT_SEARCH);
        EXPECT_FALSE(sys::connectFieldFocused(search));

        GameContext setup    = atHostSetup(w);
        setup.connect.hostRow = HostSetupRow::PORT;
        enterField(setup, w);
        frame(setup, w, {}, {}, back);
        EXPECT_EQ(setup.flow.gameState, arrow ? GameState::CONNECT_MENU : GameState::HOST_SETUP);
        EXPECT_FALSE(sys::connectFieldFocused(setup));
        if (!arrow) {
            EXPECT_EQ(setup.connect.hostRow, HostSetupRow::PORT);
        }
    }
}

// The arrow and the right button both do what B does to leave: from every screen, wherever the cursor is, with
// nothing entered, a field with something written in it included.
TEST(ConnectScreens, TheMouseGoesBackFromEveryScreen) {
    for (const sys::PointerState& back : {clickAt(8, 8), kRightClick}) {
        Probe      probe;
        const auto w = probe.wiring();

        GameContext direct = atAddress(w);
        frame(direct, w, {}, "10.0.0.2:4000");
        frame(direct, w, {Action::LeaveField});
        const int cancels = probe.cancels;
        frame(direct, w, {}, {}, back);
        EXPECT_EQ(direct.flow.gameState, GameState::CONNECT_MENU);
        EXPECT_EQ(direct.connect.menuRow, ConnectMenuRow::DIRECT);
        EXPECT_EQ(direct.audioCues.square, SquareSfxId::CHANGE_SCREEN);
        EXPECT_EQ(probe.cancels, cancels + 1);
        EXPECT_TRUE(probe.dials.empty());

        GameContext search = atSearch(w);
        frame(search, w, {}, {}, back);
        EXPECT_EQ(search.flow.gameState, GameState::CONNECT_MENU);
        EXPECT_EQ(search.connect.menuRow, ConnectMenuRow::SEARCH);
        EXPECT_EQ(probe.searchesStopped, 1);

        GameContext setup = atHostSetup(w);
        frame(setup, w, {}, {}, back);
        EXPECT_EQ(setup.flow.gameState, GameState::CONNECT_MENU);
        EXPECT_EQ(setup.connect.menuRow, ConnectMenuRow::HOST_GAME);

        GameContext options = atGameRules(w);
        frame(options, w, {}, {}, back);
        EXPECT_EQ(options.flow.gameState, GameState::HOST_SETUP);
        EXPECT_EQ(options.connect.hostRow, HostSetupRow::RULES);

        GameContext waiting = atWaiting(w);
        const int   stopped = probe.stoppedHosting;
        frame(waiting, w, {}, {}, back);
        EXPECT_EQ(waiting.flow.gameState, GameState::GAME_RULES);
        EXPECT_EQ(probe.stoppedHosting, stopped + 1);

        GameContext approval = atApproval(w);
        frame(approval, w, {}, {}, back);
        EXPECT_EQ(approval.flow.gameState, GameState::HOST_WAITING);
        EXPECT_EQ(probe.declined, 1);
        EXPECT_EQ(probe.approved, 0);

        GameContext joining = atJoinWaiting(w);
        frame(joining, w, {}, {}, back);
        EXPECT_EQ(joining.flow.gameState, GameState::CONNECT_DIRECT);

        GameContext confirm = atJoinWaiting(w);
        accept(confirm, w);
        ASSERT_EQ(confirm.flow.gameState, GameState::JOIN_CONFIRM);
        frame(confirm, w, {}, {}, back);
        EXPECT_EQ(confirm.flow.gameState, GameState::CONNECT_DIRECT);
        EXPECT_EQ(probe.confirmed, 0);
    }
}

// A field keeps the cursor until a click: the mouse moving off it changes nothing. A click anywhere on a row goes
// there, and on `connect` it dials.
TEST(ConnectScreens, TheDirectScreensRowsTakeAClick) {
    Probe       probe;
    const auto  w    = probe.wiring();
    GameContext game = atAddress(w);
    frame(game, w, {}, "10.0.0.2:4000", moveTo(80, 112));
    EXPECT_EQ(game.connect.directRow, ConnectDirectRow::ADDRESS);
    EXPECT_EQ(sys::textFieldValue(game.connect.address), "10.0.0.2:4000");

    frame(game, w, {}, "key", clickAt(100, 98));
    EXPECT_EQ(game.connect.directRow, ConnectDirectRow::PASSWORD) << "the label is the row's too";
    EXPECT_EQ(sys::textFieldValue(game.connect.password), "key") << "what is typed with the click lands there";

    game.connect.directRow = ConnectDirectRow::CONNECT;
    frame(game, w, {}, {}, moveTo(80, 40));
    EXPECT_EQ(game.connect.directRow, ConnectDirectRow::ADDRESS) << "off a row that is no field it follows";
    EXPECT_EQ(game.audioCues.square, SquareSfxId::NONE);

    frame(game, w, {}, {}, clickAt(80, 130));
    ASSERT_EQ(probe.dials.size(), 1u);
    EXPECT_EQ(probe.dials[0].host, "10.0.0.2");
    EXPECT_EQ(probe.dials[0].password, "key");
    EXPECT_EQ(game.flow.gameState, GameState::JOIN_WAITING);
}

// A click puts the pick on the place under it, or at the end of what is written, and the picked place's arrows turn it.
TEST(ConnectScreens, AClickPicksAPlaceAndTurnsIt) {
    Probe       probe;
    const auto  w    = probe.wiring();
    GameContext game = atAddress(w);
    frame(game, w, {}, "abcdefghijklmnopqrst");  // twenty, onto the second line
    frame(game, w, {}, {}, clickAt(16 + 2 * 8 + 3, 50));
    EXPECT_EQ(game.connect.address.place, 2);
    frame(game, w, {}, {}, clickAt(16 + 8 + 3, 66));
    EXPECT_EQ(game.connect.address.place, 17) << "the second line";
    frame(game, w, {}, {}, clickAt(16 + 8 + 3, 82));
    EXPECT_EQ(game.connect.address.place, 20) << "past the text, its end";

    game.connect.address.place = 2;
    frame(game, w, {}, {}, clickAt(16 + 2 * 8 + 3, 42));
    EXPECT_EQ(game.connect.address.text[2], 'd') << "the arrow over it";
    EXPECT_EQ(game.audioCues.square, SquareSfxId::TINK);
    frame(game, w, {}, {}, clickAt(16 + 2 * 8 + 3, 58));
    EXPECT_EQ(game.connect.address.text[2], 'c') << "the arrow under it";
    EXPECT_EQ(game.connect.address.place, 2);

    // The password's arrows are not there until the cursor is.
    frame(game, w, {}, {}, clickAt(16 + 3, 106));
    EXPECT_EQ(game.connect.directRow, ConnectDirectRow::PASSWORD);
    EXPECT_EQ(sys::textFieldValue(game.connect.password), "");
}

TEST(ConnectScreens, TheSearchScreensRowsTakeAClick) {
    Probe       probe;
    const auto  w    = probe.wiring();
    GameContext game = atSearch(w);
    frame(game, w, {}, {}, clickAt(80, 130));
    EXPECT_TRUE(probe.dials.empty()) << "no rows until a host that wants a password is found";
    EXPECT_EQ(game.flow.gameState, GameState::CONNECT_SEARCH);

    probe.heardAnswer = found("10.0.0.9", 4000, true);
    frame(game, w);
    frame(game, w, {}, "key", clickAt(60, 112));
    EXPECT_EQ(game.connect.searchRow, ConnectSearchRow::PASSWORD);
    frame(game, w, {}, {}, clickAt(60, 130));
    ASSERT_EQ(probe.dials.size(), 1u);
    EXPECT_EQ(probe.dials[0].password, "key");
}

TEST(ConnectScreens, TheHostsRowsTakeAClick) {
    Probe       probe;
    const auto  w    = probe.wiring();
    GameContext game = atHostSetup(w);
    frame(game, w, {}, {}, clickAt(60, 66));
    EXPECT_EQ(game.connect.hostRow, HostSetupRow::PASSWORD) << "the cursor stands on it, as the pad's does";
    EXPECT_FALSE(sys::connectFieldFocused(game)) << "dimmed while the mode is open";
    frame(game, w, {}, {}, moveTo(80, 122));
    EXPECT_EQ(game.connect.hostRow, HostSetupRow::RULES);
    frame(game, w, {}, {}, clickAt(100, 92));
    EXPECT_EQ(game.connect.hostRow, HostSetupRow::PORT);
    EXPECT_TRUE(sys::connectFieldFocused(game)) << "the port takes the keyboard whatever the mode";
    frame(game, w, {}, {}, moveTo(100, 82));
    EXPECT_TRUE(sys::connectFieldFocused(game));
    EXPECT_FALSE(game.connect.pointedRow.has_value()) << "over its up arrow is over its own row";
    frame(game, w, {}, {}, moveTo(80, 122));
    EXPECT_EQ(game.connect.hostRow, HostSetupRow::PORT) << "the keys still go to the entered port";
    EXPECT_TRUE(sys::connectFieldFocused(game)) << "moving the mouse never leaves it";
    EXPECT_EQ(game.connect.pointedRow, static_cast<std::uint8_t>(HostSetupRow::RULES))
        << "the cursor shows where the next click lands";
    frame(game, w, {}, "7");
    EXPECT_EQ(game.connect.port.value, 700u) << "typed into the port, on the digit the click picked";
    frame(game, w, {}, {}, clickAt(100, 92));
    ASSERT_TRUE(sys::connectFieldFocused(game));
    EXPECT_FALSE(game.connect.pointedRow.has_value());

    frame(game, w, {}, {}, clickAt(120, 36));
    EXPECT_TRUE(game.connect.hostKeyed);
    EXPECT_EQ(game.connect.hostRow, HostSetupRow::MODE);
    EXPECT_EQ(game.audioCues.square, SquareSfxId::TINK);
    frame(game, w, {}, "key", clickAt(60, 66));
    EXPECT_EQ(sys::textFieldValue(game.connect.password), "key");
    frame(game, w, {}, {}, clickAt(120, 36));
    EXPECT_FALSE(game.connect.hostKeyed) << "its other value again";
    frame(game, w, {}, {}, clickAt(120, 36));

    frame(game, w, {}, {}, clickAt(60, 122));
    ASSERT_EQ(game.flow.gameState, GameState::GAME_RULES) << "a click on set game rules";
    frame(game, w, {}, {}, clickAt(60, 36));
    EXPECT_TRUE(game.connect.rules.ghost);
    frame(game, w, {}, {}, clickAt(60, 64));
    EXPECT_TRUE(game.connect.rules.ghost) << "no row is there";
    frame(game, w, {}, {}, clickAt(60, 36));
    EXPECT_FALSE(game.connect.rules.ghost);
    frame(game, w, {Action::Back});
    ASSERT_EQ(game.flow.gameState, GameState::HOST_SETUP);
    EXPECT_EQ(probe.hosted, 0);

    frame(game, w, {}, {}, clickAt(60, 124));
    ASSERT_EQ(game.flow.gameState, GameState::GAME_RULES);
    EXPECT_EQ(probe.hosted, 0);
    frame(game, w, {}, {}, clickAt(60, 124));
    EXPECT_EQ(game.flow.gameState, GameState::HOST_WAITING) << "a click on start hosting";
    EXPECT_EQ(probe.hosted, 1);
    EXPECT_EQ(probe.hostPassword, "key");
}

// Each half of the presses' line gives its answer, and a click above it none.
TEST(ConnectScreens, TheNoticesAnswersTakeAClick) {
    for (const bool yes : {true, false}) {
        Probe             probe;
        const auto        w      = probe.wiring();
        const auto        answer = clickAt(yes ? 40 : 120, 136);
        GameContext       host   = atApproval(w);
        frame(host, w, {}, {}, clickAt(40, 100));
        EXPECT_EQ(host.flow.gameState, GameState::HOST_APPROVAL) << "the card";
        frame(host, w, {}, {}, answer);
        EXPECT_EQ(host.flow.gameState, GameState::HOST_WAITING);
        EXPECT_EQ(probe.approved, yes ? 1 : 0);
        EXPECT_EQ(probe.declined, yes ? 0 : 1);

        GameContext joiner = atJoinWaiting(w);
        accept(joiner, w);
        frame(joiner, w, {}, {}, answer);
        EXPECT_EQ(probe.confirmed, yes ? 1 : 0);
        EXPECT_EQ(joiner.connect.joinConfirmed, yes);
        EXPECT_EQ(joiner.flow.gameState, yes ? GameState::JOIN_CONFIRM : GameState::CONNECT_DIRECT);
        if (yes) {
            frame(joiner, w, {}, {}, kRightClick);
            EXPECT_EQ(joiner.flow.gameState, GameState::JOIN_CONFIRM) << "there is no going back from a yes";
        }
    }
}

// The arrow is on every screen while the mouse is here, until this copy has accepted the game.
TEST(ConnectScreens, EveryScreenDrawsTheBackArrow) {
    const auto arrow = [](const kirpich::ConnectState& ui, GameState state) {
        return named(contentOf(kirpich::render::ConnectScreen(ui, state, {}, {}, std::nullopt, {}, true, kAtlas,
                                                              kRamp)),
                     "back-button")
            .has_value();
    };
    for (int s = static_cast<int>(GameState::CONNECT_MENU); s <= static_cast<int>(GameState::JOIN_CONFIRM); ++s) {
        EXPECT_TRUE(arrow({.mouseHere = true}, static_cast<GameState>(s))) << s;
        EXPECT_FALSE(arrow({}, static_cast<GameState>(s))) << s;
    }
    EXPECT_FALSE(arrow({.mouseHere = true, .joinConfirmed = true}, GameState::JOIN_CONFIRM));
}

// ── The wins ──────────────────────────────────────────────────────────────────────────────────────

// The Game Rules page Host Game opens has the wins as its second row: a number entry opened at four, one to 255 in
// three places, under the ghost row. Down reaches it, A enters it, the rules the host starts with follow it, and
// Start from inside it keeps its value and hosts.
TEST(ConnectScreens, TheWinsRowIsANumberEntry) {
    Probe       probe;
    const auto  w    = probe.wiring();
    GameContext game = atGameRules(w);
    sys::NumberEntry opened;
    sys::openNumberEntry(opened, 4, 1, 255, 3);
    EXPECT_EQ(game.connect.wins, opened);
    EXPECT_EQ(game.connect.rules.wins, 4);

    frame(game, w, {Action::MenuDown});
    EXPECT_EQ(game.connect.rulesRow, GameRulesRow::WINS);
    EXPECT_EQ(game.audioCues.square, SquareSfxId::TINK);
    EXPECT_FALSE(sys::connectFieldFocused(game)) << "the cursor walks onto the row without entering it";
    frame(game, w, {Action::MenuUp});
    EXPECT_EQ(game.connect.rulesRow, GameRulesRow::GHOST);
    frame(game, w, {Action::NextField});
    EXPECT_EQ(game.connect.rulesRow, GameRulesRow::WINS);

    frame(game, w, {Action::Confirm});
    ASSERT_TRUE(sys::connectFieldFocused(game));
    EXPECT_TRUE(sys::textFieldFocused(game)) << "the digit keys type";
    frame(game, w, {Action::MenuRight});
    frame(game, w, {Action::MenuRight});
    frame(game, w, {Action::MenuUp});
    EXPECT_EQ(game.connect.wins.value, 5u);
    EXPECT_EQ(game.connect.rules.wins, 5) << "the rules follow every change";
    frame(game, w, {}, "7");
    EXPECT_EQ(game.connect.wins.value, 7u);
    frame(game, w, {Action::Back});
    EXPECT_EQ(game.connect.wins.value, 4u) << "B puts back what it held when entered";
    EXPECT_EQ(game.connect.rules.wins, 4);
    EXPECT_FALSE(sys::connectFieldFocused(game));
    EXPECT_EQ(game.flow.gameState, GameState::GAME_RULES) << "and leaves the entry, not the screen";

    frame(game, w, {Action::Confirm});
    frame(game, w, {}, "012");
    EXPECT_EQ(game.connect.wins.value, 12u);
    frame(game, w, {Action::Start});
    EXPECT_FALSE(sys::connectFieldFocused(game)) << "Start keeps it";
    EXPECT_EQ(probe.hosted, 1) << "and hosts";
    ASSERT_EQ(game.flow.gameState, GameState::HOST_WAITING);
    EXPECT_EQ(game.flow.twoPlayerRules.wins, 12) << "the game is hosted to twelve wins";
}

// No number of wins is outside one to 255: a typed zero is held to one, and 255 is an end stop.
TEST(ConnectScreens, TheWinsAreHeldToTheirRange) {
    Probe       probe;
    const auto  w    = probe.wiring();
    GameContext game = atGameRules(w);
    game.connect.rulesRow = GameRulesRow::WINS;
    frame(game, w, {Action::Confirm});
    frame(game, w, {}, "000");
    EXPECT_EQ(game.connect.wins.value, 1u);
    frame(game, w, {Action::Confirm});
    frame(game, w, {Action::Confirm});
    frame(game, w, {}, "9");
    EXPECT_EQ(game.connect.wins.value, 255u);
    frame(game, w, {Action::MenuUp});
    EXPECT_EQ(game.connect.wins.value, 255u);
    EXPECT_EQ(game.audioCues.square, SquareSfxId::NONE);
}

// Opening the setup screen from the menu returns the wins to four.
TEST(ConnectScreens, OpeningHostGameReturnsTheWinsToFour) {
    Probe       probe;
    const auto  w    = probe.wiring();
    GameContext game = atGameRules(w);
    game.connect.wins.value = 9;
    frame(game, w, {Action::Back});
    frame(game, w, {Action::Back});
    ASSERT_EQ(game.flow.gameState, GameState::CONNECT_MENU);
    frame(game, w, {Action::Confirm});
    ASSERT_EQ(game.flow.gameState, GameState::HOST_SETUP);
    EXPECT_EQ(game.connect.wins.value, 4u);
    EXPECT_EQ(game.connect.rules, kirpich::GameRules{});
}

// The mouse on the wins row: a click enters it and picks the digit under it, a click on its arrows steps it, the
// mouse over it keeps it entered, and moving onto the ghost row leaves it with its value and takes the cursor there.
// The right button puts the value back.
TEST(ConnectScreens, TheWinsRowTakesTheMouse) {
    Probe       probe;
    const auto  w    = probe.wiring();
    GameContext game = atGameRules(w);
    frame(game, w, {}, {}, clickAt(97, 50));
    EXPECT_EQ(game.connect.rulesRow, GameRulesRow::WINS);
    ASSERT_TRUE(sys::connectFieldFocused(game));
    EXPECT_EQ(game.connect.wins.place, 2) << "the ones, under the click";
    frame(game, w, {}, {}, clickAt(98, 42));
    EXPECT_EQ(game.connect.wins.value, 5u) << "its up arrow, though it stands on the ghost row's margin";
    EXPECT_EQ(game.connect.rulesRow, GameRulesRow::WINS);
    frame(game, w, {}, {}, moveTo(98, 42));
    EXPECT_TRUE(sys::connectFieldFocused(game));
    EXPECT_FALSE(game.connect.pointedRow.has_value()) << "its up arrow is the entry's, though on the ghost row's margin";
    frame(game, w, {}, {}, moveTo(60, 34));
    EXPECT_EQ(game.connect.rulesRow, GameRulesRow::WINS);
    EXPECT_TRUE(sys::connectFieldFocused(game)) << "moving the mouse never leaves the entry";
    EXPECT_EQ(game.connect.pointedRow, static_cast<std::uint8_t>(GameRulesRow::GHOST));
    EXPECT_FALSE(game.connect.rules.ghost) << "moving onto the ghost row changes nothing";
    frame(game, w, {Action::MenuUp});
    EXPECT_EQ(game.connect.wins.value, 6u) << "the pad still steps the entered wins";
    frame(game, w, {}, {}, clickAt(60, 34));
    EXPECT_EQ(game.connect.rulesRow, GameRulesRow::GHOST) << "a click outside leaves it and acts there";
    EXPECT_FALSE(sys::connectFieldFocused(game));
    EXPECT_TRUE(game.connect.rules.ghost);
    EXPECT_EQ(game.connect.wins.value, 6u) << "the value stands";

    frame(game, w, {}, {}, clickAt(97, 50));
    frame(game, w, {}, "8");
    ASSERT_EQ(game.connect.wins.value, 8u);
    frame(game, w, {}, {}, sys::PointerState{.cursor = {90, 130}, .onScreen = true, .rightClicked = true});
    EXPECT_EQ(game.connect.wins.value, 6u);
    EXPECT_EQ(game.flow.gameState, GameState::GAME_RULES);
    frame(game, w, {}, {}, sys::PointerState{.cursor = {90, 130}, .onScreen = true, .rightClicked = true});
    EXPECT_EQ(game.flow.gameState, GameState::HOST_SETUP) << "with nothing entered the right button goes back";
}

// The Game Rules page Host Game opens draws the wins row: its label under the ghost row's, the entry in the mode's
// column, and the cursor before it while it is the cursor's. It draws no room row.
TEST(ConnectScreens, GameRulesDrawsTheWinsRow) {
    kirpich::ConnectState ui;
    sys::openNumberEntry(ui.wins, 4, 1, 255, 3);
    ui.rulesRow      = GameRulesRow::WINS;
    const auto content = contentOf(
        kirpich::render::ConnectScreen(ui, GameState::GAME_RULES, {}, {}, std::nullopt, {}, true, kAtlas, kRamp));
    expectDrawn(content, kirpich::render::Glyphs("wins", 24, 48, 8, kAtlas, kRamp), "the label");
    expectDrawn(content, kirpich::render::Glyphs("004", 80, 48, 8, kAtlas, kRamp), "the entry");
    expectDrawn(content, kirpich::render::Glyphs("-", 8, 48, 8, kAtlas, kRamp), "the cursor");
    EXPECT_FALSE(named(content, "connect-wins-up").has_value());

    ui.fieldEntered    = true;
    const auto focused = contentOf(
        kirpich::render::ConnectScreen(ui, GameState::GAME_RULES, {}, {}, std::nullopt, {}, true, kAtlas, kRamp));
    expectDrawn(focused, kirpich::render::SelectedGlyphs("004", 80, 48, 8, kAtlas, kRamp), "entered");
    ASSERT_TRUE(named(focused, "connect-wins-up").has_value());
    EXPECT_EQ(named(focused, "connect-wins-up")->y, 40);
    EXPECT_EQ(named(focused, "connect-wins-right")->x, 104);

    ui.pointedRow      = static_cast<std::uint8_t>(GameRulesRow::GHOST);
    const auto pointed = contentOf(
        kirpich::render::ConnectScreen(ui, GameState::GAME_RULES, {}, {}, std::nullopt, {}, true, kAtlas, kRamp));
    expectDrawn(pointed, kirpich::render::Glyphs("-", 8, 32, 8, kAtlas, kRamp), "the cursor where the mouse points");
    expectDrawn(pointed, kirpich::render::SelectedGlyphs("004", 80, 48, 8, kAtlas, kRamp), "still entered");
}

// An entered text field stays entered while the mouse moves: the cursor is drawn on the row under the mouse, where
// the next click lands, the keys go on writing in the field, and only a click outside it leaves it.
TEST(ConnectScreens, AnEnteredFieldStaysEnteredAsTheMouseMoves) {
    Probe       probe;
    const auto  w    = probe.wiring();
    GameContext game = atAddress(w);
    frame(game, w, {}, "10.0.0.2");
    frame(game, w, {}, {}, moveTo(40, 130));
    EXPECT_EQ(game.connect.directRow, ConnectDirectRow::ADDRESS);
    EXPECT_TRUE(sys::connectFieldFocused(game));
    EXPECT_EQ(game.connect.pointedRow, static_cast<std::uint8_t>(ConnectDirectRow::CONNECT));
    frame(game, w, {}, ":4000");
    EXPECT_EQ(sys::textFieldValue(game.connect.address), "10.0.0.2:4000");
    const auto content = contentOf(kirpich::render::ConnectScreen(game.connect, GameState::CONNECT_DIRECT, {}, {},
                                                                  std::nullopt, {}, true, kAtlas, kRamp));
    expectDrawn(content, kirpich::render::Glyphs("-", 8, 128, 8, kAtlas, kRamp), "the cursor on connect");

    frame(game, w, {}, {}, moveTo(40, 50));
    EXPECT_FALSE(game.connect.pointedRow.has_value()) << "back over the field";
    frame(game, w, {}, {}, clickAt(40, 130));
    EXPECT_FALSE(sys::connectFieldFocused(game)) << "a click outside leaves it";
    ASSERT_EQ(probe.dials.size(), 1u) << "and acts where it landed";
}

// The search screen lists a found host's wins under its rules.
TEST(ConnectScreens, TheSearchScreenListsTheWins) {
    kirpich::ConnectState ui;
    ui.found        = found("10.0.0.9", 4000, false);
    ui.found->rules = {.ghost = true, .wins = 12};
    const auto content = contentOf(
        kirpich::render::ConnectScreen(ui, GameState::CONNECT_SEARCH, {}, {}, std::nullopt, {}, true, kAtlas, kRamp));
    expectDrawn(content, kirpich::render::Glyphs("ghost on", 24, 64, 8, kAtlas, kRamp), "the rules");
    expectDrawn(content, kirpich::render::Glyphs("wins 12", 24, 72, 8, kAtlas, kRamp), "the wins");
}

// The back arrow leaves the Game Rules page whatever is entered: with the wins entered, a click on it returns to the
// setup screen, the cursor on `set game rules`, the wins as they stand. The right button in the entered wins only
// leaves it.
TEST(ConnectScreens, TheBackArrowLeavesGameRulesWithTheWinsEntered) {
    Probe       probe;
    const auto  w    = probe.wiring();
    GameContext game = atGameRules(w);
    frame(game, w, {}, {}, clickAt(97, 50));
    frame(game, w, {}, "7");
    ASSERT_TRUE(sys::connectFieldFocused(game));
    frame(game, w, {}, {}, clickAt(8, 8));
    EXPECT_EQ(game.flow.gameState, GameState::HOST_SETUP);
    EXPECT_EQ(game.connect.hostRow, HostSetupRow::RULES);
    EXPECT_EQ(game.connect.wins.value, 7u);
    EXPECT_EQ(game.audioCues.square, SquareSfxId::CHANGE_SCREEN);

    frame(game, w, {Action::Confirm});
    ASSERT_EQ(game.flow.gameState, GameState::GAME_RULES);
    frame(game, w, {Action::Back});
    EXPECT_EQ(game.flow.gameState, GameState::HOST_SETUP) << "B with nothing entered still goes back";
}

// A click on no row leaves what is entered, its text or value standing: a number on Game Rules, a field on Direct.
TEST(ConnectScreens, AClickOnNoRowLeavesWhatIsEntered) {
    Probe       probe;
    const auto  w    = probe.wiring();
    GameContext game = atGameRules(w);
    frame(game, w, {}, {}, clickAt(97, 50));
    frame(game, w, {}, "7");
    frame(game, w, {}, {}, clickAt(80, 110));
    EXPECT_FALSE(sys::connectFieldFocused(game));
    EXPECT_EQ(game.flow.gameState, GameState::GAME_RULES);
    EXPECT_EQ(game.connect.wins.value, 7u);

    GameContext direct = atAddress(w);
    frame(direct, w, {}, "abc");
    frame(direct, w, {}, {}, clickAt(80, 20));
    EXPECT_FALSE(sys::connectFieldFocused(direct));
    EXPECT_EQ(sys::textFieldValue(direct.connect.address), "abc");
    EXPECT_EQ(direct.flow.gameState, GameState::CONNECT_DIRECT);
}

// ── Host Room's page ────────────────────────────────────────────────────────────────────────────────

namespace {

GameContext atHostRoom(const ConnectWiring& w) {
    GameContext game     = atMenu();
    game.connect.menuRow = ConnectMenuRow::HOST_ROOM;
    frame(game, w, {Action::Confirm});
    return game;
}

std::span<const retropp::Sprite> pictureOf(const GameContext& game, kirpich::render::Layers& keep) {
    keep = kirpich::render::ConnectScreen(game.connect, game.flow.gameState, game.flow.twoPlayerRules, {},
                                          game.link.opponentProfile, {}, true, kAtlas, kRamp, game.room);
    return contentOf(keep);
}

}  // namespace

// Room opens Host Room's page: Host Game's rows with max players at four; the room's rules carry kRoomDefaultWins,
// though no row shows them. B goes back to the menu with the cursor on room.
TEST(ConnectScreens, TheRoomRowOpensHostRoomsPage) {
    Probe       probe;
    const auto  w    = probe.wiring();
    GameContext game = atHostRoom(w);
    EXPECT_EQ(game.flow.gameState, GameState::HOST_ROOM_SETUP);
    EXPECT_TRUE(game.connect.hostingRoom);
    EXPECT_EQ(game.connect.maxPlayers.value, 4u);
    EXPECT_EQ(game.connect.maxPlayers.low, 2u);
    EXPECT_EQ(game.connect.maxPlayers.high, 16u);
    EXPECT_EQ(game.connect.maxPlayers.places, 2);
    EXPECT_EQ(game.connect.rules.wins, kirpich::kRoomDefaultWins);
    EXPECT_EQ(game.connect.rules.wins, 1);

    frame(game, w, {Action::Back});
    EXPECT_EQ(game.flow.gameState, GameState::CONNECT_MENU);
    EXPECT_EQ(game.connect.menuRow, ConnectMenuRow::HOST_ROOM);

    GameContext hostGame = atHostSetup(w);
    EXPECT_FALSE(hostGame.connect.hostingRoom);
    EXPECT_EQ(hostGame.connect.rules.wins, 4) << "a game still opens at four";
}

// The cursor walks mode, password, port, max players and set game rules, and Host Game's page has no max players.
TEST(ConnectScreens, HostRoomsWalkEndsAtSetGameRules) {
    Probe       probe;
    const auto  w    = probe.wiring();
    GameContext game = atHostRoom(w);
    const std::array walk{HostSetupRow::PASSWORD, HostSetupRow::PORT, HostSetupRow::MAX_PLAYERS, HostSetupRow::RULES,
                          HostSetupRow::RULES};
    for (const HostSetupRow row : walk) {
        frame(game, w, {Action::MenuDown});
        EXPECT_EQ(game.connect.hostRow, row);
    }
    frame(game, w, {Action::MenuUp});
    EXPECT_EQ(game.connect.hostRow, HostSetupRow::MAX_PLAYERS);
    frame(game, w, {Action::NextField});
    EXPECT_EQ(game.connect.hostRow, HostSetupRow::RULES);
    frame(game, w, {Action::NextField});
    EXPECT_EQ(game.connect.hostRow, HostSetupRow::MODE) << "Tab wraps";

    GameContext hostGame     = atHostSetup(w);
    hostGame.connect.hostRow = HostSetupRow::PORT;
    frame(hostGame, w, {Action::MenuDown});
    EXPECT_EQ(hostGame.connect.hostRow, HostSetupRow::RULES) << "Host Game has no max players";

    EXPECT_FALSE(sys::hostSetupRowSelectable(HostSetupRow::MAX_PLAYERS, false));
    EXPECT_TRUE(sys::hostSetupRowSelectable(HostSetupRow::MAX_PLAYERS, true));
    EXPECT_TRUE(sys::hostSetupRowSelectable(HostSetupRow::RULES, true));
    EXPECT_TRUE(sys::hostSetupRowSelectable(HostSetupRow::RULES, false));
}

// Max players is a number entry: entered by A, stepped by the pad and held to 2 to 16.
TEST(ConnectScreens, MaxPlayersIsANumber) {
    Probe       probe;
    const auto  w    = probe.wiring();
    GameContext game = atHostRoom(w);
    game.connect.hostRow = HostSetupRow::MAX_PLAYERS;
    frame(game, w, {Action::Confirm});
    EXPECT_TRUE(sys::connectFieldFocused(game));
    frame(game, w, {Action::MenuUp});
    EXPECT_EQ(game.connect.maxPlayers.value, 14u) << "the tens place first";
    frame(game, w, {Action::MenuUp});
    EXPECT_EQ(game.connect.maxPlayers.value, 16u) << "clamped at sixteen";
    frame(game, w, {Action::MenuUp});
    EXPECT_EQ(game.connect.maxPlayers.value, 16u) << "an end stop there";
    frame(game, w, {Action::Confirm});
    EXPECT_FALSE(sys::connectFieldFocused(game));
    EXPECT_EQ(game.connect.hostRow, HostSetupRow::MAX_PLAYERS);
}

// The Game Rules page Host Room opens: the ghost row, the room's mode, a Series' games, then start hosting. There is
// no wins row, and the wins entry takes nothing there.
TEST(ConnectScreens, HostRoomsGameRulesHaveTheModeAndNoWins) {
    Probe       probe;
    const auto  w    = probe.wiring();
    GameContext game = atHostRoom(w);
    game.connect.hostRow = HostSetupRow::RULES;
    frame(game, w, {Action::Confirm});
    ASSERT_EQ(game.flow.gameState, GameState::GAME_RULES);
    EXPECT_EQ(game.connect.rulesRow, GameRulesRow::GHOST);
    frame(game, w, {Action::MenuDown});
    EXPECT_EQ(game.connect.rulesRow, GameRulesRow::MODE);
    frame(game, w, {Action::MenuDown});
    EXPECT_EQ(game.connect.rulesRow, GameRulesRow::GAMES) << "a Series' games";
    frame(game, w, {Action::MenuDown});
    EXPECT_EQ(game.connect.rulesRow, GameRulesRow::START);
    frame(game, w, {Action::NextField});
    EXPECT_EQ(game.connect.rulesRow, GameRulesRow::GHOST);

    game.connect.rulesRow     = GameRulesRow::WINS;
    game.connect.fieldEntered = true;
    EXPECT_FALSE(sys::connectFieldFocused(game)) << "no wins on a room's page";

    using kirpich::RoomKind;
    EXPECT_TRUE(sys::gameRulesRowShown(GameRulesRow::WINS, false, RoomKind::SERIES));
    EXPECT_FALSE(sys::gameRulesRowShown(GameRulesRow::WINS, true, RoomKind::SERIES));
    EXPECT_TRUE(sys::gameRulesRowShown(GameRulesRow::MODE, true, RoomKind::ENDLESS));
    EXPECT_FALSE(sys::gameRulesRowShown(GameRulesRow::MODE, false, RoomKind::SERIES));
    EXPECT_TRUE(sys::gameRulesRowShown(GameRulesRow::GAMES, true, RoomKind::SERIES));
    EXPECT_FALSE(sys::gameRulesRowShown(GameRulesRow::GAMES, true, RoomKind::KNOCKOUT));
    EXPECT_FALSE(sys::gameRulesRowShown(GameRulesRow::GAMES, true, RoomKind::ENDLESS));
    EXPECT_FALSE(sys::gameRulesRowShown(GameRulesRow::GAMES, false, RoomKind::SERIES));
    EXPECT_TRUE(sys::gameRulesRowSelectable(GameRulesRow::MODE, true, RoomKind::ENDLESS));
    EXPECT_TRUE(sys::gameRulesRowSelectable(GameRulesRow::WINS, false, RoomKind::SERIES));
    EXPECT_TRUE(sys::gameRulesRowSelectable(GameRulesRow::START, true, RoomKind::KNOCKOUT));
}

// The room's mode opens at series and steps series, knockout, endless with Left and Right, an end stop at each end
// and TINK on each step. Only a Series has the games row; stepping off series walks the cursor past it.
TEST(ConnectScreens, TheRoomsModeStepsSeriesKnockoutEndless) {
    using kirpich::RoomKind;
    Probe       probe;
    const auto  w    = probe.wiring();
    GameContext game = atHostRoom(w);
    game.connect.hostRow = HostSetupRow::RULES;
    frame(game, w, {Action::Confirm});
    ASSERT_EQ(game.flow.gameState, GameState::GAME_RULES);
    EXPECT_EQ(game.connect.roomKind, RoomKind::SERIES) << "opening at series";
    EXPECT_EQ(game.connect.games.value, 2u);
    game.connect.rulesRow = GameRulesRow::MODE;

    game.audioCues = {};
    frame(game, w, {Action::MenuLeft});
    EXPECT_EQ(game.connect.roomKind, RoomKind::SERIES) << "an end stop";
    EXPECT_NE(game.audioCues.square, SquareSfxId::TINK);
    frame(game, w, {Action::MenuRight});
    EXPECT_EQ(game.connect.roomKind, RoomKind::KNOCKOUT);
    EXPECT_EQ(game.audioCues.square, SquareSfxId::TINK);
    frame(game, w, {Action::MenuDown});
    EXPECT_EQ(game.connect.rulesRow, GameRulesRow::START) << "a Knockout has no games";
    frame(game, w, {Action::MenuUp});
    frame(game, w, {Action::MenuRight});
    EXPECT_EQ(game.connect.roomKind, RoomKind::ENDLESS);
    game.audioCues = {};
    frame(game, w, {Action::MenuRight});
    EXPECT_EQ(game.connect.roomKind, RoomKind::ENDLESS) << "an end stop";
    EXPECT_NE(game.audioCues.square, SquareSfxId::TINK);
    frame(game, w, {Action::MenuLeft});
    frame(game, w, {Action::MenuLeft});
    EXPECT_EQ(game.connect.roomKind, RoomKind::SERIES);

    // Back on the setup page and in again keeps the mode; the menu opening Host Room again returns it to series.
    game.connect.roomKind = RoomKind::ENDLESS;
    frame(game, w, {Action::Back});
    ASSERT_EQ(game.flow.gameState, GameState::HOST_ROOM_SETUP);
    frame(game, w, {Action::Confirm});
    EXPECT_EQ(game.connect.roomKind, RoomKind::ENDLESS);
    EXPECT_EQ(atHostRoom(w).connect.roomKind, RoomKind::SERIES);
}

// A Series' games are a number entered as the wins are: A enters it, Up steps it, and Start from inside it hosts the
// Series with them. Start hosting hosts the mode the page reads.
TEST(ConnectScreens, ASeriesIsHostedWithItsGames) {
    using kirpich::RoomKind;
    Probe       probe;
    const auto  w    = probe.wiring();
    GameContext game = atHostRoom(w);
    game.connect.hostRow = HostSetupRow::RULES;
    frame(game, w, {Action::Confirm});
    game.connect.rulesRow = GameRulesRow::GAMES;
    frame(game, w, {Action::Confirm});
    EXPECT_TRUE(sys::connectFieldFocused(game)) << "A enters the games";
    frame(game, w, {Action::MenuUp});
    EXPECT_EQ(game.connect.games.value, 12u) << "the picked place is the tens";
    frame(game, w, {Action::Start});
    EXPECT_EQ(probe.roomsHosted, 1);
    EXPECT_EQ(probe.roomKind, RoomKind::SERIES);
    EXPECT_EQ(probe.roomGames, 12);
    EXPECT_EQ(game.room.kind, RoomKind::SERIES);
    EXPECT_EQ(game.room.games, 12);

    Probe       other;
    const auto  ow       = other.wiring();
    GameContext knockout = atHostRoom(ow);
    knockout.connect.hostRow = HostSetupRow::RULES;
    frame(knockout, ow, {Action::Confirm});
    knockout.connect.rulesRow = GameRulesRow::MODE;
    frame(knockout, ow, {Action::MenuRight});
    frame(knockout, ow, {Action::Start});
    EXPECT_EQ(other.roomKind, RoomKind::KNOCKOUT);
    EXPECT_EQ(knockout.room.kind, RoomKind::KNOCKOUT);
}

// A click on the room's mode's words cycles it - series, knockout, endless and back to series - as a click on the
// ghost row gives it its other value; a click on an arrow steps that way, the arrow's column at either end doing
// nothing; a click on the games row enters the games.
TEST(ConnectScreens, AClickOnTheWordsCyclesTheRoomsModeAndAnArrowStepsIt) {
    using kirpich::RoomKind;
    Probe       probe;
    const auto  w     = probe.wiring();
    const auto  click = [](int x, int y) {
        return sys::PointerState{.cursor = {x, y}, .onScreen = true, .moved = true, .clicked = true};
    };
    GameContext game = atHostRoom(w);
    game.connect.hostRow = HostSetupRow::RULES;
    frame(game, w, {Action::Confirm});
    ASSERT_EQ(game.flow.gameState, GameState::GAME_RULES);
    game.audioCues = {};
    frame(game, w, {}, {}, click(100, 50));
    EXPECT_EQ(game.connect.rulesRow, GameRulesRow::MODE);
    EXPECT_EQ(game.connect.roomKind, RoomKind::KNOCKOUT);
    EXPECT_EQ(game.audioCues.square, SquareSfxId::TINK);
    frame(game, w, {}, {}, click(30, 50));
    EXPECT_EQ(game.connect.roomKind, RoomKind::ENDLESS) << "anywhere on the row's words";
    frame(game, w, {}, {}, click(147, 50));
    EXPECT_EQ(game.connect.roomKind, RoomKind::ENDLESS) << "the right arrow at the last mode is its end stop";
    frame(game, w, {}, {}, click(100, 50));
    EXPECT_EQ(game.connect.roomKind, RoomKind::SERIES) << "the words, from the last back to the first";
    frame(game, w, {}, {}, click(76, 50));
    EXPECT_EQ(game.connect.roomKind, RoomKind::SERIES) << "the left arrow at the first mode is its end stop";
    frame(game, w, {}, {}, click(147, 50));
    EXPECT_EQ(game.connect.roomKind, RoomKind::KNOCKOUT) << "the right arrow steps on";
    frame(game, w, {}, {}, click(76, 50));
    EXPECT_EQ(game.connect.roomKind, RoomKind::SERIES) << "the left arrow steps back";
    frame(game, w, {}, {}, click(60, 66));
    EXPECT_EQ(game.connect.rulesRow, GameRulesRow::GAMES);
    EXPECT_TRUE(sys::connectFieldFocused(game)) << "a click enters the games";

    const auto hover = sys::PointerState{.cursor = {100, 50}, .onScreen = true, .moved = true};
    GameContext moved = atHostRoom(w);
    moved.connect.hostRow = HostSetupRow::RULES;
    frame(moved, w, {Action::Confirm});
    frame(moved, w, {}, {}, hover);
    EXPECT_EQ(moved.connect.rulesRow, GameRulesRow::MODE) << "moving onto it puts the cursor there";
    EXPECT_EQ(moved.connect.roomKind, RoomKind::SERIES) << "and changes nothing";
}

// Start hosting on the Game Rules page Host Room opens hosts a room with the password, the port and max players, and
// goes to the room's lobby as the room's host, seated, with the room's rules. A port that cannot be taken keeps the
// page and says so.
TEST(ConnectScreens, StartHostingARoomOpensTheLobby) {
    Probe       probe;
    const auto  w    = probe.wiring();
    GameContext game = atHostRoom(w);
    game.connect.maxPlayers.value = 9;
    game.connect.hostRow          = HostSetupRow::RULES;
    frame(game, w, {Action::Confirm});
    ASSERT_EQ(game.flow.gameState, GameState::GAME_RULES);
    EXPECT_EQ(probe.roomsHosted, 0) << "set game rules hosts nothing";
    frame(game, w, {Action::MenuRight});
    game.connect.rulesRow = GameRulesRow::START;
    frame(game, w, {Action::Confirm});
    EXPECT_EQ(probe.roomsHosted, 1);
    EXPECT_EQ(probe.hosted, 0);
    EXPECT_EQ(probe.roomMax, 9);
    EXPECT_EQ(probe.roomKind, kirpich::RoomKind::SERIES) << "the mode the page opens at";
    EXPECT_EQ(probe.roomGames, 2);
    EXPECT_EQ(probe.hostPort, 0);
    EXPECT_EQ(game.flow.gameState, GameState::ROOM_LOBBY);
    EXPECT_TRUE(game.room.inRoom);
    EXPECT_TRUE(game.room.hosting);
    EXPECT_EQ(game.room.maxPlayers, 9);
    EXPECT_EQ(game.flow.twoPlayerRules, (kirpich::GameRules{.ghost = true, .wins = kirpich::kRoomDefaultWins}));
    EXPECT_EQ(game.connect.hostPort, 52011);

    Probe refused;
    refused.hostAnswer = std::nullopt;
    const auto  rw     = refused.wiring();
    GameContext again  = atHostRoom(rw);
    again.connect.hostRow = HostSetupRow::RULES;
    frame(again, rw, {Action::Confirm});
    frame(again, rw, {Action::Start});
    EXPECT_EQ(again.flow.gameState, GameState::GAME_RULES);
    EXPECT_EQ(again.connect.status, ConnectStatus::CANNOT_HOST);
}

// The Game Rules page opened from Host Room's page returns to it, the cursor on set game rules.
TEST(ConnectScreens, GameRulesReturnsToThePageThatOpenedIt) {
    Probe       probe;
    const auto  w    = probe.wiring();
    GameContext game = atHostRoom(w);
    game.connect.hostRow = HostSetupRow::RULES;
    frame(game, w, {Action::Confirm});
    ASSERT_EQ(game.flow.gameState, GameState::GAME_RULES);
    frame(game, w, {Action::Back});
    EXPECT_EQ(game.flow.gameState, GameState::HOST_ROOM_SETUP);
    EXPECT_EQ(game.connect.hostRow, HostSetupRow::RULES);
}

// The mouse finds Host Room's rows on their lines, and the Game Rules page's.
TEST(ConnectScreens, HostRoomsPageTakesTheMouse) {
    Probe       probe;
    const auto  w     = probe.wiring();
    const auto  click = [](int y) {
        return sys::PointerState{.cursor = {60, y}, .onScreen = true, .moved = true, .clicked = true};
    };
    GameContext game = atHostRoom(w);
    frame(game, w, {}, {}, click(80));
    EXPECT_EQ(game.connect.hostRow, HostSetupRow::MAX_PLAYERS);
    EXPECT_TRUE(sys::connectFieldFocused(game)) << "a click enters the number";

    GameContext still = atHostRoom(w);
    frame(still, w, {}, {}, click(104));
    EXPECT_EQ(still.connect.hostRow, HostSetupRow::MODE) << "no row between max players and set game rules";
    EXPECT_EQ(still.flow.gameState, GameState::HOST_ROOM_SETUP);

    GameContext rules = atHostRoom(w);
    frame(rules, w, {}, {}, click(122));
    ASSERT_EQ(rules.flow.gameState, GameState::GAME_RULES);
    frame(rules, w, {}, {}, click(50));
    EXPECT_EQ(rules.connect.rulesRow, GameRulesRow::MODE) << "the room's mode";
    EXPECT_FALSE(rules.connect.rules.ghost);
    frame(rules, w, {}, {}, click(122));
    EXPECT_EQ(rules.flow.gameState, GameState::ROOM_LOBBY) << "a click on start hosting";
}

// Host Room's page as drawn: mode, password, its field, port and max players at a pitch of 12 from 32, max players'
// number at x 128, and set game rules at 120. No room, games, wins or start hosting.
TEST(ConnectScreens, HostRoomsPageDrawsItsSixLines) {
    namespace r = kirpich::render;
    Probe       probe;
    const auto  w    = probe.wiring();
    GameContext game = atHostRoom(w);
    r::Layers   keep;
    const auto  content = pictureOf(game, keep);
    expectDrawn(content, r::Glyphs("host room", 44, 16, 8, kAtlas, kRamp), "the heading");
    expectDrawn(content, r::Glyphs("mode", 24, 32, 8, kAtlas, kRamp), "mode");
    expectDrawn(content, r::DimGlyphs("password", 24, 44, 8, kAtlas, kRamp), "the password, dimmed while open");
    expectDrawn(content, r::Glyphs("port", 24, 68, 8, kAtlas, kRamp), "port");
    expectDrawn(content, r::Glyphs("max players", 24, 80, 8, kAtlas, kRamp), "max players");
    expectDrawn(content, r::Glyphs("04", 128, 80, 8, kAtlas, kRamp), "four players");
    expectDrawn(content, r::Glyphs("set game rules", 24, 120, 8, kAtlas, kRamp), "set game rules");
    expectDrawn(content, r::Glyphs("-", 8, 32, 8, kAtlas, kRamp), "the cursor on mode");
    for (const retropp::Sprite& sprite : content) {
        EXPECT_TRUE(sprite.y <= 80 || sprite.y == 120)
            << sprite.key.value << " at " << sprite.y << ": nothing after max players but set game rules";
    }
}

// The Game Rules page Host Room opens, as drawn: the heading, ghost and its value at 32, mode at 48 reading its mode
// with an arrow toward each mode that lies that way, a Series' games at 64, and start hosting at 120. No wins.
TEST(ConnectScreens, HostRoomsGameRulesDrawTheMode) {
    namespace r = kirpich::render;
    using kirpich::RoomKind;
    kirpich::ConnectState ui;
    ui.hostingRoom = true;
    sys::openNumberEntry(ui.wins, 4, 1, 255, 3);
    sys::openNumberEntry(ui.games, 2, 2, 99, 2);
    const auto draw = [&ui] {
        return contentOf(r::ConnectScreen(ui, GameState::GAME_RULES, {}, {}, std::nullopt, {}, true, kAtlas, kRamp));
    };
    const auto arrowAt = [](const auto& content, int x) {
        return std::ranges::any_of(content, [x](const retropp::Sprite& s) { return s.y == 48 && s.x == x; });
    };

    ui.roomKind        = RoomKind::SERIES;
    const auto series  = draw();
    expectDrawn(series, r::Glyphs("game rules", 40, 16, 8, kAtlas, kRamp), "the heading");
    expectDrawn(series, r::Glyphs("ghost", 24, 32, 8, kAtlas, kRamp), "ghost");
    expectDrawn(series, r::Glyphs("off", 80, 32, 8, kAtlas, kRamp), "its value");
    expectDrawn(series, r::Glyphs("mode", 24, 48, 8, kAtlas, kRamp), "mode");
    expectDrawn(series, r::Glyphs("series", 80, 48, 8, kAtlas, kRamp), "series");
    expectDrawn(series, r::Glyphs("games", 24, 64, 8, kAtlas, kRamp), "games");
    expectDrawn(series, r::Glyphs("start hosting", 24, 120, 8, kAtlas, kRamp), "start hosting");
    EXPECT_FALSE(arrowAt(series, 72)) << "nothing before series";
    EXPECT_TRUE(arrowAt(series, 144)) << "knockout after it";
    for (const retropp::Sprite& sprite : series) {
        EXPECT_LT(sprite.y, 136) << sprite.key.value << ": nothing on the status line with nothing to say";
    }

    ui.roomKind          = RoomKind::KNOCKOUT;
    const auto knockout  = draw();
    expectDrawn(knockout, r::Glyphs("knockout", 80, 48, 8, kAtlas, kRamp), "knockout");
    EXPECT_TRUE(arrowAt(knockout, 72));
    EXPECT_TRUE(arrowAt(knockout, 144));
    for (const retropp::Sprite& sprite : knockout) {
        EXPECT_TRUE(sprite.y <= 48 || sprite.y >= 120) << sprite.key.value << ": no games for a Knockout";
    }

    ui.roomKind         = RoomKind::ENDLESS;
    const auto endless  = draw();
    expectDrawn(endless, r::Glyphs("endless", 80, 48, 8, kAtlas, kRamp), "endless");
    EXPECT_TRUE(arrowAt(endless, 72));
    EXPECT_FALSE(arrowAt(endless, 144)) << "nothing after endless";
}

// A found room shows its count under the wins; a found game shows none.
TEST(ConnectScreens, TheSearchScreenShowsAFoundRoomsCount) {
    namespace r = kirpich::render;
    Probe probe;
    FoundHost host = found("192.168.1.20", 51234, false);
    host.room      = kirpich::AnnouncedRoom{.kind = 1, .count = 3, .maxPlayers = 8};
    GameContext game;
    game.flow.gameState = GameState::CONNECT_SEARCH;
    game.connect.found  = host;
    r::Layers  keep;
    const auto roomPicture = pictureOf(game, keep);
    expectDrawn(roomPicture, r::Glyphs("room 3 of 8", 24, 72, 8, kAtlas, kRamp), "the room line, in the wins' place");
    // A room has no wins rule, so the wins' line holds the room's count and nothing else.
    const std::string winsKey = r::Glyphs("wins 4", 24, 72, 8, kAtlas, kRamp)[3].key.value;
    EXPECT_NE(named(roomPicture, winsKey).value().tile, r::Glyphs("wins 4", 24, 72, 8, kAtlas, kRamp)[3].tile)
        << "the room's line, not the wins";

    game.connect.found->room = {};
    r::Layers none;
    const auto plain = pictureOf(game, none);
    expectDrawn(plain, r::Glyphs("wins 4", 24, 72, 8, kAtlas, kRamp), "a game's wins");
    // A space draws no glyph, so the room line's last glyph, its 8, is the one that would stand past the wins.
    EXPECT_FALSE(named(plain, r::Glyphs("room 3 of 8", 24, 72, 8, kAtlas, kRamp).back().key.value).has_value())
        << "no room line past the wins";
}

// The confirm screen from a room shows the room's mode and count under the rules, `connected` kept while the
// lines fit above the card and left out when a two-line address would push them into it.
TEST(ConnectScreens, TheConfirmScreenShowsTheRoom) {
    namespace r = kirpich::render;
    GameContext game;
    game.flow.gameState       = GameState::JOIN_CONFIRM;
    game.connect.joinedHost   = kirpich::addressPlaces("192.168.1.20");
    game.connect.joinedPort   = 51234;
    game.flow.twoPlayerRules  = kirpich::GameRules{.ghost = true, .wins = 1};
    game.room.kind            = kirpich::RoomKind::ENDLESS;
    game.room.maxPlayers      = 8;
    game.room.welcomeCount    = 3;
    r::Layers  keep;
    const auto content = pictureOf(game, keep);
    expectDrawn(content, r::Glyphs("connected", 44, 56, 8, kAtlas, kRamp), "connected, with room for it");
    expectDrawn(content, r::Glyphs("ghost on", 48, 72, 8, kAtlas, kRamp), "a room's rules: the ghost piece alone");
    expectDrawn(content, r::Glyphs("endless 3 of 8", 24, 80, 8, kAtlas, kRamp), "the room line, last");

    game.connect.joinedHost = kirpich::addressPlaces("a-long-host-name.example.network");
    r::Layers  longer;
    const auto tight = pictureOf(game, longer);
    // Two lines of address and `connected` would put the room line at 88, over the card; without `connected`
    // it stands at 80.
    expectDrawn(tight, r::Glyphs("endless 3 of 8", 24, 80, 8, kAtlas, kRamp), "the room line still fits");
}

// The room line names a Series and a Knockout by their words, as it names an Endless room.
TEST(ConnectScreens, TheConfirmScreenNamesEveryRoomMode) {
    namespace r = kirpich::render;
    struct Case {
        kirpich::RoomKind kind;
        std::string_view  line;
        int               x;
    };
    for (const Case c : {Case{kirpich::RoomKind::SERIES, "series 3 of 8", 28},
                         Case{kirpich::RoomKind::KNOCKOUT, "knockout 3 of 8", 20}}) {
        GameContext game;
        game.flow.gameState      = GameState::JOIN_CONFIRM;
        game.connect.joinedHost  = kirpich::addressPlaces("192.168.1.20");
        game.connect.joinedPort  = 51234;
        game.flow.twoPlayerRules = kirpich::GameRules{.ghost = true, .wins = 1};
        game.room.kind           = c.kind;
        game.room.maxPlayers     = 8;
        game.room.welcomeCount   = 3;
        r::Layers keep;
        expectDrawn(pictureOf(game, keep), r::Glyphs(c.line, c.x, 80, 8, kAtlas, kRamp), c.line);
    }
}

// A room's joiner that has accepted goes to the room's lobby once the room seats it.
TEST(ConnectScreens, ASeatedJoinerGoesToTheLobby) {
    Probe       probe;
    const auto  w = probe.wiring();
    GameContext game;
    game.flow.gameState        = GameState::JOIN_CONFIRM;
    game.link.linked           = true;
    game.connect.joinConfirmed = true;
    frame(game, w);
    EXPECT_EQ(game.flow.gameState, GameState::JOIN_CONFIRM) << "not seated yet";
    game.room.inRoom = true;
    frame(game, w);
    EXPECT_EQ(game.flow.gameState, GameState::ROOM_LOBBY);
}

// The approval screen returns to the screen it was raised over.
TEST(ConnectScreens, TheApprovalReturnsToTheScreenItWasRaisedOver) {
    Probe       probe;
    const auto  w = probe.wiring();
    for (const Action answer : {Action::Confirm, Action::Back}) {
        GameContext game;
        game.flow.gameState         = GameState::HOST_APPROVAL;
        game.connect.joinerKnocking = true;
        game.connect.approvalReturn = GameState::ROOM_RESULT;
        frame(game, w, {answer});
        EXPECT_EQ(game.flow.gameState, GameState::ROOM_RESULT);
    }
    GameContext gone;
    gone.flow.gameState         = GameState::HOST_APPROVAL;
    gone.connect.approvalReturn = GameState::ROOM_LOBBY;
    frame(gone, w);
    EXPECT_EQ(gone.flow.gameState, GameState::ROOM_LOBBY) << "a joiner gone in the meantime";
}

// A full room's refusal ends the dial with its words.
TEST(ConnectScreens, AFullRoomEndsTheDial) {
    Probe       probe;
    const auto  w    = probe.wiring();
    GameContext game = atAddress(w);
    frame(game, w, {}, "10.0.0.2:5000");
    frame(game, w, {Action::Start});
    ASSERT_EQ(game.flow.gameState, GameState::JOIN_WAITING);
    game.connect.status = ConnectStatus::ROOM_FULL;
    frame(game, w);
    EXPECT_EQ(game.flow.gameState, GameState::CONNECT_DIRECT);
    EXPECT_EQ(::kirpich::render::connect::statusWords(ConnectStatus::ROOM_FULL), "room is full");
}
