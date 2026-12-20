// A room's screens - behavioral tests over their logic (src/render/screens/room/room_screens.h) and their
// pictures (src/render/screens/room/screen.h, roster.h).
//
// Device-free. The logic reaches the room and the network only through its two wirings, so every case drives
// the handlers with stand-ins that record what they were asked. The pictures are pure functions over the
// room and the screens' state, so the atlas is a plain value with distinguishable handles. The screens are
// the port's own, so every asserted value comes from their stated behavior and the approved pictures.

#include <gtest/gtest.h>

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
#include <kirpich/serial_code.h>
#include <kirpich/serial_role.h>

#include "data/sfx.h"
#include "render/components/arrow.h"
#include "render/components/back_button.h"
#include "render/components/glyphs.h"
#include "render/components/player_card.h"
#include "render/components/question_mark.h"
#include "render/components/role_face.h"
#include "render/components/yes_no_question.h"
#include "render/screens/connect/connect.h"
#include "render/screens/room/layout.h"
#include "render/screens/room/room_screens.h"
#include "render/screens/room/roster.h"
#include "render/components/page_arrows.h"
#include "render/screens/connect/connection_info.h"
#include "render/screens/room/screen.h"
#include "render/tile_atlas.h"
#include "retropp/input.h"
#include "systems/game_context.h"
#include "systems/game_state_dispatcher.h"
#include "systems/input.h"
#include "systems/serial_link.h"
#include "two_player_test_support.h"  // standInProfile, deliverBytes

namespace {

namespace sys    = kirpich::systems;
namespace r      = kirpich::render;
namespace layout = kirpich::render::room;
using kirpich::Action;
using kirpich::GameState;
using kirpich::LinkedProfile;
using kirpich::SerialRole;
using kirpich::SquareSfxId;
using sys::GameContext;
using two_player_test::standInProfile;

// ── Stand-ins ───────────────────────────────────────────────────────────────────────────────────

// The room and the network, as the screens reach them: what each seam was asked.
struct Probe {
    bool              startAnswer = true;
    int               starts = 0, stoppedHosting = 0, cancels = 0, announced = 0, restarts = 0, closes = 0;
    std::vector<bool> reports;

    sys::RoomWiring room() {
        return sys::RoomWiring{
            .startMatch = [this] {
                ++starts;
                return startAnswer;
            },
            .report    = [this](bool won) { reports.push_back(won); },
            .restart   = [this] { ++restarts; },
            .closeRoom = [this] { ++closes; },
        };
    }
    sys::ConnectWiring connect() {
        return sys::ConnectWiring{
            .stopHosting = [this] { ++stoppedHosting; },
            .announce    = [this] { ++announced; },
            .cancelDial  = [this] { ++cancels; },
        };
    }
};

retropp::ActionSet actionSet(std::initializer_list<Action> as) {
    retropp::ActionSet s;
    for (const Action a : as) s.set(retropp::actionId(a), true);
    return s;
}

void run(GameContext& game, Probe& probe) {
    const sys::RoomWiring    room    = probe.room();
    const sys::ConnectWiring connect = probe.connect();
    switch (game.flow.gameState) {
        case GameState::ROOM_LOBBY:   sys::roomLobby(game, room, connect); return;
        case GameState::ROOM_RESULT:  sys::roomResult(game, room, connect); return;
        case GameState::ROOM_UPDATES: sys::roomUpdates(game, room, connect); return;
        case GameState::ROOM_TIE_BREAK: sys::roomTieBreak(game, room, connect); return;
        case GameState::ROOM_CHOICE: sys::roomChoice(game, room, connect); return;
        case GameState::SPECTATING: sys::spectate(game, room, connect); return;
        default: FAIL() << "not a room screen: " << static_cast<int>(game.flow.gameState);
    }
}

// One frame with `as` newly pressed, and the mouse as given.
void frame(GameContext& game, Probe& probe, std::initializer_list<Action> as = {}, sys::PointerState mouse = {}) {
    game.joypad.pointer = mouse;
    game.joypad.pressed = actionSet(as);
    game.joypad.held    = actionSet(as);
    game.audioCues      = sys::AudioCues{};
    run(game, probe);
}

sys::PointerState click(int x, int y, bool right = false) {
    return sys::PointerState{.cursor = {x, y}, .onScreen = true, .clicked = !right, .rightClicked = right};
}

LinkedProfile named(std::string_view name, std::uint32_t won = 0, std::uint32_t lost = 0) {
    LinkedProfile profile = standInProfile(name, 100);
    profile.iconEdited    = false;
    profile.figures.matchesWon  = won;
    profile.figures.matchesLost = lost;
    return profile;
}

// A room of `names`, seated in that order, as this copy holds it.
GameContext inRoom(std::initializer_list<std::string_view> names, bool hosting, GameState state) {
    GameContext game;
    game.multiplayer.isMultiplayer = true;
    game.link.linked               = true;
    game.room.inRoom               = true;
    game.room.hosting              = hosting;
    game.room.maxPlayers           = 8;
    for (const std::string_view name : names) game.room.roster.push_back(named(name));
    game.flow.gameState = state;
    game.flow.timer1    = 5;  // no blink this frame
    return game;
}

// ── The pictures' atlas ─────────────────────────────────────────────────────────────────────────

constexpr std::uint8_t kRamp = 3;

r::TileAtlas makeAtlas() {
    r::TileAtlas atlas{
        .font             = static_cast<retropp::AtlasId>(11),
        .copyrightTitle   = static_cast<retropp::AtlasId>(22),
        .gameplay         = static_cast<retropp::AtlasId>(33),
        .multiplayerBuran = static_cast<retropp::AtlasId>(44),
    };
    atlas.glyphExtras = static_cast<retropp::AtlasId>(55);
    for (std::size_t ramp = 0; ramp < r::kShadeRampCount; ++ramp) {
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

const r::TileAtlas kAtlas = makeAtlas();

const std::array<r::IconSheet, 16> kNoIcons{};

r::Layers screenOf(const GameContext& game, const std::optional<LinkedProfile>& other = std::nullopt) {
    return r::RoomScreen(game.roomScreen, game.room, game.flow.gameState, game.flow.twoPlayerRules,
                         game.multiplayer.role, other, r::IconSheet{}, kNoIcons, true, kAtlas, kRamp);
}

std::span<const retropp::Sprite> contentOf(const r::Layers& layers) {
    return std::get<retropp::SpriteContent>(layers[1].content).sprites;
}

std::optional<retropp::Sprite> find(std::span<const retropp::Sprite> sprites, std::string_view key) {
    for (const retropp::Sprite& s : sprites) {
        if (s.key.value == key) return s;
    }
    return std::nullopt;
}

// Whether any sprite of the content is part of a card.
bool hasCard(std::span<const retropp::Sprite> sprites) {
    for (const retropp::Sprite& s : sprites) {
        if (s.key.value.starts_with("room-card")) return true;
    }
    return false;
}

// Whether the content holds every sprite of `expected`, by name, with its tile, place and palette.
void expectDrawn(std::span<const retropp::Sprite> content, const r::Sprites& expected, std::string_view what) {
    ASSERT_FALSE(expected.empty()) << what;
    for (const retropp::Sprite& want : expected) {
        const auto got = find(content, want.key.value);
        ASSERT_TRUE(got.has_value()) << what << " is missing " << want.key.value;
        EXPECT_EQ(got->tile, want.tile) << what << ": " << want.key.value;
        EXPECT_EQ(got->palette, want.palette) << what << ": " << want.key.value;
        EXPECT_EQ(got->x, want.x) << what << ": " << want.key.value;
        EXPECT_EQ(got->y, want.y) << what << ": " << want.key.value;
    }
}

// A centered run of text as the screens draw it.
r::Sprites centered(std::string_view text, int y) {
    return r::Glyphs(text, layout::centeredX(text), y, layout::kGlyph, kAtlas, kRamp);
}

}  // namespace

// ── Which states draw here ──────────────────────────────────────────────────────────────────────

TEST(RoomScreens, TheFiveStatesDrawHere) {
    EXPECT_TRUE(r::roomScreenShown(GameState::ROOM_LOBBY));
    EXPECT_TRUE(r::roomScreenShown(GameState::ROOM_RESULT));
    EXPECT_TRUE(r::roomScreenShown(GameState::ROOM_UPDATES));
    EXPECT_TRUE(r::roomScreenShown(GameState::ROOM_TIE_BREAK));
    EXPECT_TRUE(r::roomScreenShown(GameState::ROOM_CHOICE));
    EXPECT_FALSE(r::roomScreenShown(GameState::HOST_ROOM_SETUP));
    EXPECT_FALSE(r::roomScreenShown(GameState::HOST_APPROVAL));
    EXPECT_FALSE(r::roomScreenShown(GameState::TWO_PLAYER_VICTORY));
}

// ── The lobby's picture ─────────────────────────────────────────────────────────────────────────

// The heading, the room's mode and count against its maximum with two spaces between, the rules - the ghost
// piece alone, a room having no wins - and the host's presses.
TEST(RoomScreens, TheLobbyShowsTheRoomAndItsRules) {
    GameContext game = inRoom({"host", "ann", "bob"}, true, GameState::ROOM_LOBBY);
    game.flow.twoPlayerRules = kirpich::GameRules{.ghost = false, .wins = 1};
    r::Layers  layers  = screenOf(game);
    const auto content = contentOf(layers);
    expectDrawn(content, centered("hosting room", 16), "the host's heading");
    expectDrawn(content, centered("endless  3 of 8", 32), "the mode and count");
    expectDrawn(content, centered("ghost off", 40), "the rules");
    expectDrawn(content, centered("start begin  b close", 132), "the host's presses");

    game.flow.twoPlayerRules.ghost = true;
    game.room.hosting              = false;
    r::Layers  joiner        = screenOf(game);
    const auto joinerContent = contentOf(joiner);
    expectDrawn(joinerContent, centered("room", 16), "a joiner's heading");
    expectDrawn(joinerContent, centered("ghost on", 40), "the ghost piece on");
    expectDrawn(joinerContent, centered("b leave", 132), "a joiner's press");
    EXPECT_FALSE(find(joinerContent, centered("start begin  b close", 132)[0].key.value).has_value())
        << "a joiner has no start";
}

// A row a seat from y 56, 16 apart: the picture at x 8, the name at 28, the record ending at 152. The first seat
// has Mario's face and the rest Luigi's; a player with no username is a question mark named `player`.
TEST(RoomScreens, TheRosterIsARowASeat) {
    std::vector<LinkedProfile> roster{named("host", 12, 7), named("ann", 7, 9), LinkedProfile{}};
    const r::Sprites rows = r::Roster(roster, std::nullopt, 0, kNoIcons, kAtlas, kRamp);
    expectDrawn(rows, r::RoleFace("room-roster-0-face", SerialRole::MASTER, 8, 56, kAtlas, kRamp), "Mario");
    expectDrawn(rows, r::Glyphs("host", 28, 56, 8, kAtlas, kRamp), "the first name");
    expectDrawn(rows, r::Glyphs("12-7", 152 - 32, 56, 8, kAtlas, kRamp), "the first record");
    expectDrawn(rows, r::RoleFace("room-roster-1-face", SerialRole::SLAVE, 8, 72, kAtlas, kRamp), "Luigi");
    expectDrawn(rows, r::Glyphs("ann", 28, 72, 8, kAtlas, kRamp), "the second name");
    expectDrawn(rows, r::Glyphs("7-9", 152 - 24, 72, 8, kAtlas, kRamp), "the second record");
    expectDrawn(rows, r::QuestionMark("room-roster-2-unnamed", 8, 88, kAtlas, kRamp), "no username");
    expectDrawn(rows, r::Glyphs("player", 28, 88, 8, kAtlas, kRamp), "named player");
    EXPECT_FALSE(find(rows, "room-standing").has_value()) << "no mark before the first match";
    EXPECT_FALSE(find(rows, "room-scroll-down").has_value());
    EXPECT_FALSE(find(rows, "room-scroll-up").has_value());
}

// The standing winner's row carries the arrow at x 0, four below its line.
TEST(RoomScreens, TheStandingWinnerIsMarked) {
    std::vector<LinkedProfile> roster{named("ann"), named("bob")};
    const r::Sprites rows = r::Roster(roster, 0, 0, kNoIcons, kAtlas, kRamp);
    expectDrawn(rows, r::Arrow("room-standing", 0, 60, r::ArrowDirection::RIGHT, layout::kRoomArrowZ, kAtlas, kRamp),
                "the mark");
}

// Four rows show; past them an arrow points down at (76, 120), and scrolled, one points up at (76, 48). The
// scroll goes no further than leaves the last four rows filled.
TEST(RoomScreens, TheRosterScrolls) {
    std::vector<LinkedProfile> roster;
    for (const std::string_view name : {"a", "b", "c", "d", "e", "f"}) roster.push_back(named(name));
    const r::Sprites top = r::Roster(roster, 0, 0, kNoIcons, kAtlas, kRamp);
    EXPECT_FALSE(find(top, r::Glyphs("e", 28, 120, 8, kAtlas, kRamp)[0].key.value).has_value()) << "four rows";
    expectDrawn(top, r::Arrow("room-scroll-down", 76, 120, r::ArrowDirection::DOWN, layout::kRoomArrowZ, kAtlas, kRamp),
                "more below");
    EXPECT_FALSE(find(top, "room-scroll-up").has_value());

    const r::Sprites bottom = r::Roster(roster, 0, 2, kNoIcons, kAtlas, kRamp);
    expectDrawn(bottom, r::Glyphs("c", 28, 56, 8, kAtlas, kRamp), "the third seat first");
    expectDrawn(bottom, r::Glyphs("f", 28, 104, 8, kAtlas, kRamp), "the last seat last");
    expectDrawn(bottom, r::Arrow("room-scroll-up", 76, 48, r::ArrowDirection::UP, layout::kRoomArrowZ, kAtlas, kRamp),
                "more above");
    EXPECT_FALSE(find(bottom, "room-scroll-down").has_value());
    EXPECT_FALSE(find(bottom, "room-standing").has_value()) << "the first seat is scrolled off";

    EXPECT_EQ(r::rosterScrollLimit(6), 2);
    EXPECT_EQ(r::rosterScrollLimit(3), 0);
}

// ── The lobby's presses ─────────────────────────────────────────────────────────────────────────

// Up and Down scroll a row with TINK, and stop at either end saying nothing.
TEST(RoomScreens, UpAndDownScrollTheLobby) {
    Probe       probe;
    GameContext game = inRoom({"a", "b", "c", "d", "e"}, false, GameState::ROOM_LOBBY);
    frame(game, probe, {Action::MenuUp});
    EXPECT_EQ(game.roomScreen.scroll, 0);
    EXPECT_EQ(game.audioCues.square, SquareSfxId::NONE);
    frame(game, probe, {Action::MenuDown});
    EXPECT_EQ(game.roomScreen.scroll, 1);
    EXPECT_EQ(game.audioCues.square, SquareSfxId::TINK);
    frame(game, probe, {Action::MenuDown});
    EXPECT_EQ(game.roomScreen.scroll, 1) << "the end";
    EXPECT_EQ(game.audioCues.square, SquareSfxId::NONE);
    frame(game, probe, {}, click(78, 50));
    EXPECT_EQ(game.roomScreen.scroll, 0) << "a click on the up arrow";
}

// The host's lobby has a page above its roster, where the room can be reached. The roster's page carries the page
// arrow above the heading, at the settings family's place; Up from the roster's top goes to the page above, with
// TINK, after the roster has scrolled back to its top. The page above shows Host Game's connection lines at their
// places, no roster, the down page arrow at (80, 120) and the presses; Up there does nothing, Down comes back.
TEST(RoomScreens, TheHostsLobbyHasThePageAbove) {
    Probe       probe;
    GameContext game = inRoom({"host", "ann", "bob", "cat", "dan"}, true, GameState::ROOM_LOBBY);
    const r::RoomConnection connection{.address = "192.168.1.24", .port = 51234, .password = "tetris"};
    const auto              screen = [&] {
        return r::RoomScreen(game.roomScreen, game.room, game.flow.gameState, game.flow.twoPlayerRules,
                             game.multiplayer.role, std::nullopt, r::IconSheet{}, kNoIcons, true, kAtlas, kRamp,
                             connection);
    };
    {
        const r::Layers layers  = screen();
        const auto      content = contentOf(layers);
        expectDrawn(content, r::PageArrows("room-page", true, false, kAtlas, kRamp), "the page arrow");
        expectDrawn(content, r::Arrow("room-page-up", 80, 8, r::ArrowDirection::UP, r::kPageArrowZ, kAtlas, kRamp),
                    "above the heading");
        EXPECT_FALSE(find(content, "room-scroll-up").has_value()) << "the roster is at its top";
    }

    frame(game, probe, {Action::MenuDown});
    ASSERT_EQ(game.roomScreen.scroll, 1);
    frame(game, probe, {Action::MenuUp});
    EXPECT_EQ(game.roomScreen.scroll, 0) << "the roster scrolls back first";
    EXPECT_FALSE(game.roomScreen.connectionShown);
    frame(game, probe, {Action::MenuUp});
    EXPECT_TRUE(game.roomScreen.connectionShown);
    EXPECT_EQ(game.audioCues.square, SquareSfxId::TINK);
    {
        const r::Layers layers  = screen();
        const auto      content = contentOf(layers);
        expectDrawn(content, r::ConnectionInfo("192.168.1.24", 51234, "tetris", kAtlas, kRamp), "where it is");
        expectDrawn(content,
                    r::Arrow("room-page-down", 80, 120, r::ArrowDirection::DOWN, r::kPageArrowZ, kAtlas, kRamp),
                    "the way back down");
        expectDrawn(content, centered("start begin  b close", 132), "the presses");
        EXPECT_FALSE(find(content, "room-page-up").has_value());
        EXPECT_FALSE(find(content, "room-roster-0").has_value()) << "no roster";
        for (const retropp::Sprite& sprite : content) {
            EXPECT_NE(sprite.y, 32) << "no count line: " << sprite.key.value;
        }
    }
    frame(game, probe, {Action::MenuUp});
    EXPECT_TRUE(game.roomScreen.connectionShown) << "nothing above it";
    EXPECT_EQ(game.audioCues.square, SquareSfxId::NONE);
    frame(game, probe, {Action::MenuDown});
    EXPECT_FALSE(game.roomScreen.connectionShown);
    EXPECT_EQ(game.roomScreen.scroll, 0);
    EXPECT_EQ(game.audioCues.square, SquareSfxId::TINK);

    // The page arrows take a click; the roster's scroll arrows do nothing on the page above.
    frame(game, probe, {}, click(82, 10));
    EXPECT_TRUE(game.roomScreen.connectionShown);
    frame(game, probe, {}, click(77, 121));  // where the roster's down arrow stands, clear of the page arrow
    EXPECT_TRUE(game.roomScreen.connectionShown);
    EXPECT_EQ(game.roomScreen.scroll, 0) << "the roster does not scroll under the page above";
    frame(game, probe, {}, click(82, 122));
    EXPECT_FALSE(game.roomScreen.connectionShown);
    EXPECT_EQ(game.roomScreen.scroll, 0);
}

// An open room's page above has no password lines; a joiner's lobby has no page above and no page arrow.
TEST(RoomScreens, OnlyTheHostHasThePageAbove) {
    GameContext host                 = inRoom({"host", "ann"}, true, GameState::ROOM_LOBBY);
    host.roomScreen.connectionShown  = true;
    const r::Layers open = r::RoomScreen(host.roomScreen, host.room, host.flow.gameState, host.flow.twoPlayerRules,
                                         host.multiplayer.role, std::nullopt, r::IconSheet{}, kNoIcons, true, kAtlas,
                                         kRamp, r::RoomConnection{.address = "10.0.0.2", .port = 7000});
    expectDrawn(contentOf(open), r::ConnectionInfo("10.0.0.2", 7000, std::nullopt, kAtlas, kRamp), "open");
    for (const retropp::Sprite& sprite : contentOf(open)) {
        EXPECT_NE(sprite.y, 96) << "no password lines: " << sprite.key.value;
    }

    Probe       probe;
    GameContext joiner = inRoom({"host", "ann"}, false, GameState::ROOM_LOBBY);
    frame(joiner, probe, {Action::MenuUp});
    EXPECT_FALSE(joiner.roomScreen.connectionShown);
    frame(joiner, probe, {}, click(82, 10));
    EXPECT_FALSE(joiner.roomScreen.connectionShown);
    const r::Layers layers = screenOf(joiner);
    EXPECT_FALSE(find(contentOf(layers), "room-page-up").has_value());
}

// The host's Start begins a match; a joiner's does nothing.
TEST(RoomScreens, TheHostsStartBeginsAMatch) {
    Probe       probe;
    GameContext host = inRoom({"host", "ann"}, true, GameState::ROOM_LOBBY);
    frame(host, probe, {Action::Start});
    EXPECT_EQ(probe.starts, 1);
    frame(host, probe, {}, click(20, 134));
    EXPECT_EQ(probe.starts, 2) << "the left half of the presses";

    GameContext joiner = inRoom({"host", "ann"}, false, GameState::ROOM_LOBBY);
    frame(joiner, probe, {Action::Start});
    EXPECT_EQ(probe.starts, 2);
}

// Every way out of the lobby asks first, opening on "no"; "no" leaves the lobby as it was. On "yes" the host's
// room closes for the Game Rules page and a joiner leaves for the screen it dialed from.
TEST(RoomScreens, LeavingTheLobbyAsksFirst) {
    for (const sys::PointerState mouse : {sys::PointerState{}, click(140, 134), click(80, 80, true), click(6, 6)}) {
        Probe       probe;
        GameContext host = inRoom({"host", "ann"}, true, GameState::ROOM_LOBBY);
        if (mouse.onScreen) {
            frame(host, probe, {}, mouse);
        } else {
            frame(host, probe, {Action::Back});
        }
        EXPECT_EQ(host.flow.gameState, GameState::ROOM_LOBBY);
        EXPECT_TRUE(host.roomScreen.asking);
        EXPECT_FALSE(host.roomScreen.answerYes) << "it opens on no";
        EXPECT_EQ(probe.stoppedHosting, 0);
        {
            r::Layers layers = screenOf(host);
            ASSERT_EQ(layers.size(), 2u);
            EXPECT_EQ(layers[1].key.value, "room-question");
        }
        frame(host, probe, {Action::Confirm});  // "no"
        EXPECT_FALSE(host.roomScreen.asking);
        EXPECT_EQ(host.flow.gameState, GameState::ROOM_LOBBY);
        EXPECT_EQ(probe.stoppedHosting, 0);

        frame(host, probe, {Action::Back});
        frame(host, probe, {Action::MenuRight});
        frame(host, probe, {Action::Confirm});  // "yes"
        EXPECT_EQ(host.flow.gameState, GameState::GAME_RULES);
        EXPECT_EQ(host.connect.rulesRow, kirpich::GameRulesRow::START);
        EXPECT_EQ(probe.stoppedHosting, 1);
        EXPECT_EQ(host.room, kirpich::RoomState{}) << "the room is forgotten";
    }

    Probe       probe;
    GameContext joiner        = inRoom({"host", "ann"}, false, GameState::ROOM_LOBBY);
    joiner.connect.joinedFrom = GameState::CONNECT_DIRECT;
    frame(joiner, probe, {}, click(20, 134));
    EXPECT_TRUE(joiner.roomScreen.asking) << "either half of a joiner's press asks";
    frame(joiner, probe, {Action::MenuRight});
    frame(joiner, probe, {Action::Start});
    EXPECT_EQ(joiner.flow.gameState, GameState::CONNECT_DIRECT);
    EXPECT_EQ(probe.cancels, 1);
    EXPECT_EQ(joiner.room, kirpich::RoomState{});
}

// The question's words, under the lobby's heading: the host's close the room, a joiner's leave it.
TEST(RoomScreens, TheQuestionNamesWhatLeavingDoes) {
    // The shared question keeps its sprites under its key, so each expected picture is copied out before the
    // screen draws the same key.
    const auto sprites = [](const retropp::DrawLayer& layer) {
        const auto span = std::get<retropp::SpriteContent>(layer.content).sprites;
        return r::Sprites(span.begin(), span.end());
    };
    struct Case {
        bool             hosting;
        std::string_view heading, first;
    };
    for (const Case c : {Case{true, "hosting room", "close"}, Case{false, "room", "leave"}}) {
        const r::Sprites expected =
            sprites(r::YesNoQuestion("room-question", c.heading, c.first, "the room", false, true, kAtlas, kRamp));
        GameContext game       = inRoom({"host", "ann"}, c.hosting, GameState::ROOM_LOBBY);
        game.roomScreen.asking = true;
        r::Layers layers       = screenOf(game);
        ASSERT_EQ(layers.size(), 2u);
        EXPECT_EQ(layers[1].key.value, "room-question");
        expectDrawn(contentOf(layers), expected, c.heading);
    }
}

// A match that takes this copy off the lobby drops the question.
TEST(RoomScreens, AMatchStartingDropsTheQuestion) {
    Probe       probe;
    GameContext game       = inRoom({"ann", "bob"}, false, GameState::ROOM_LOBBY);
    game.roomScreen.asking = true;
    game.room.lastMatch    = kirpich::MatchEnd{.winner = 0, .loser = 1, .next = std::nullopt};
    frame(game, probe);
    EXPECT_EQ(game.flow.gameState, GameState::ROOM_RESULT);
    EXPECT_FALSE(game.roomScreen.asking);
}

// While a match is being played the host's lobby shows only b close, and a click on either half asks to close.
TEST(RoomScreens, TheHostsLobbyDuringAMatchOffersOnlyClose) {
    Probe       probe;
    GameContext host       = inRoom({"host", "ann", "bob"}, true, GameState::ROOM_LOBBY);
    host.room.matchPlaying = true;
    {
        r::Layers  layers  = screenOf(host);
        const auto content = contentOf(layers);
        expectDrawn(content, centered("b close", 132), "b close alone");
        EXPECT_FALSE(find(content, centered("start begin  b close", 132)[0].key.value).has_value());
    }
    frame(host, probe, {}, click(20, 134));
    EXPECT_EQ(probe.starts, 0);
    EXPECT_TRUE(host.roomScreen.asking);
}

// The host announces the room as the waiting screen does; a joiner announces nothing.
TEST(RoomScreens, TheHostsLobbyAnnounces) {
    Probe       probe;
    GameContext host = inRoom({"host"}, true, GameState::ROOM_LOBBY);
    frame(host, probe);
    EXPECT_EQ(probe.announced, 1);
    GameContext joiner = inRoom({"host", "ann"}, false, GameState::ROOM_LOBBY);
    frame(joiner, probe);
    EXPECT_EQ(probe.announced, 1);
}

// A joiner asking to come in raises the host's approval over whichever room screen is up, and it returns there.
TEST(RoomScreens, AJoinerAskingRaisesTheApproval) {
    for (const GameState state : {GameState::ROOM_LOBBY, GameState::ROOM_RESULT, GameState::ROOM_UPDATES,
                                  GameState::ROOM_TIE_BREAK, GameState::ROOM_CHOICE}) {
        Probe       probe;
        GameContext host            = inRoom({"host", "ann"}, true, state);
        host.connect.joinerKnocking = true;
        frame(host, probe);
        EXPECT_EQ(host.flow.gameState, GameState::HOST_APPROVAL);
        EXPECT_EQ(host.connect.approvalReturn, state);
    }
    Probe       probe;
    GameContext joiner            = inRoom({"host", "ann"}, false, GameState::ROOM_LOBBY);
    joiner.connect.joinerKnocking = true;
    frame(joiner, probe);
    EXPECT_EQ(joiner.flow.gameState, GameState::ROOM_LOBBY) << "only the host is asked";
}

// A seated player waiting on the lobby is brought to the end-of-match screen when the match it watched ends.
TEST(RoomScreens, AWatcherIsBroughtToTheResult) {
    Probe       probe;
    GameContext game = inRoom({"ann", "bob", "cid"}, false, GameState::ROOM_LOBBY);
    game.room.ownSeat = 2;
    frame(game, probe);
    EXPECT_EQ(game.flow.gameState, GameState::ROOM_LOBBY);
    game.room.lastMatch = kirpich::MatchEnd{.winner = 0, .loser = 2, .next = 1};
    frame(game, probe);
    EXPECT_EQ(game.flow.gameState, GameState::ROOM_RESULT);
    EXPECT_FALSE(game.roomScreen.played);
}

// The next match's start empties the room's last match and its departures; a copy that does not play it stays on
// the screen it is on until its round arrives, and that screen keeps what it showed: the loser's, the watcher's
// and Room Updates' words.
TEST(RoomScreens, TheEndOfAMatchKeepsItsWordsOnceTheNextStarts) {
    const auto nextMatchStarts = [](GameContext& game) {
        game.room.matchStart = kirpich::RoomMatchStart{};  // a match that does not name this copy
        game.room.lastMatch.reset();
        game.room.departures.clear();
        game.room.watching = true;
    };

    // The host lost the match that ended, and starts the next from its end-of-match screen.
    Probe       probe;
    GameContext loser = inRoom({"ann", "bob", "host"}, true, GameState::ROOM_RESULT);
    loser.room.ownSeat          = 2;
    loser.roomScreen.played     = true;
    loser.roomScreen.won        = false;
    loser.roomScreen.resultShown = true;
    loser.room.lastMatch        = kirpich::MatchEnd{.winner = 0, .loser = 2, .next = 1};
    frame(loser, probe);
    nextMatchStarts(loser);
    frame(loser, probe);
    EXPECT_EQ(loser.flow.gameState, GameState::ROOM_RESULT) << "until the round arrives";
    {
        r::Layers layers = screenOf(loser);
        expectDrawn(contentOf(layers), centered("you lost!", 32), "the loser's words, kept");
    }

    // A watcher of the match that ended.
    GameContext watcher = inRoom({"ann", "bob", "cid"}, false, GameState::ROOM_RESULT);
    watcher.room.ownSeat          = 2;
    watcher.roomScreen.resultShown = true;
    watcher.room.lastMatch        = kirpich::MatchEnd{.winner = 0, .loser = 1, .next = 2};
    frame(watcher, probe);
    nextMatchStarts(watcher);
    frame(watcher, probe);
    {
        r::Layers layers = screenOf(watcher);
        expectDrawn(contentOf(layers), centered("ann has defeated", 32), "the watcher's words, kept");
        expectDrawn(contentOf(layers), centered("bob!", 40), "wrapped");
    }

    // Room Updates.
    GameContext updates = inRoom({"ann", "bob", "cid"}, false, GameState::ROOM_UPDATES);
    updates.room.departures = {named("sorelose")};
    frame(updates, probe);
    nextMatchStarts(updates);
    frame(updates, probe);
    {
        r::Layers layers = screenOf(updates);
        expectDrawn(contentOf(layers), centered("sorelose has left", 32), "the departure, kept");
    }
}

// ── A match the host starts ─────────────────────────────────────────────────────────────────────

// A copy that is not in the match stays on the room screen it is on while the players pick the music and the
// height, and goes to watch once the round reaches it - or the winner's victory screen, when that is the first -
// from every room screen a match starts from, with the screen-change cue.
TEST(RoomScreens, ACopyNotPlayingWatchesOnceTheRoundReachesIt) {
    for (const bool victoryFirst : {false, true}) {
        // A match starts from the tie-breaker screen only while the room is at its tie-breaker; from the choice
        // screen, never.
        for (const GameState state : {GameState::ROOM_LOBBY, GameState::ROOM_RESULT, GameState::ROOM_UPDATES,
                                      GameState::ROOM_TIE_BREAK}) {
            Probe       probe;
            GameContext game     = inRoom({"ann", "bob", "cid"}, false, state);
            game.room.ownSeat    = 2;
            if (state == GameState::ROOM_TIE_BREAK) {
                game.room.phase = kirpich::RoomPhase::TIE_BREAK;
                game.room.standings.resize(game.room.roster.size());
            }
            game.room.matchStart = kirpich::RoomMatchStart{};
            game.room.watching   = true;
            frame(game, probe);
            EXPECT_EQ(game.flow.gameState, state) << "the music and height screens are not shown";
            EXPECT_FALSE(game.room.matchStart.has_value());
            EXPECT_FALSE(game.roomScreen.played);

            (victoryFirst ? game.room.watched.screen.celebration : game.room.watched.screen.roundOnScreen) = true;
            frame(game, probe);
            EXPECT_EQ(game.flow.gameState, GameState::SPECTATING) << static_cast<int>(state);
            EXPECT_EQ(game.audioCues.square, SquareSfxId::CHANGE_SCREEN);
        }
    }
}

// A copy asking whether to leave the room answers first: on "no" it goes to watch the round; on "yes" it leaves.
TEST(RoomScreens, AQuestionIsAnsweredBeforeWatching) {
    Probe       probe;
    GameContext game                        = inRoom({"ann", "bob", "cid"}, false, GameState::ROOM_LOBBY);
    game.room.ownSeat                       = 2;
    game.roomScreen.asking                  = true;
    game.room.watching                      = true;
    game.room.watched.screen.roundOnScreen  = true;
    frame(game, probe);
    EXPECT_EQ(game.flow.gameState, GameState::ROOM_LOBBY);
    EXPECT_TRUE(game.roomScreen.asking) << "the question stays";
    frame(game, probe, {Action::Confirm});  // "no"
    EXPECT_FALSE(game.roomScreen.asking);
    frame(game, probe);
    EXPECT_EQ(game.flow.gameState, GameState::SPECTATING);
}

// The two players of a match handshake from the room screens - the master clocks, the slave answers - and both
// go to the music screen with the roles the host gave them. A joiner names its opponent from the roster.
TEST(RoomScreens, TheTwoPlayersHandshakeAndGoOn) {
    Probe       probe;
    GameContext master = inRoom({"ann", "bob"}, false, GameState::ROOM_RESULT);
    GameContext slave  = inRoom({"ann", "bob"}, false, GameState::ROOM_LOBBY);
    slave.room.ownSeat = 1;
    master.room.roster[1].iconEdited = true;
    master.room.matchStart = kirpich::RoomMatchStart{.opponentSeat = 1, .clocks = true};
    slave.room.matchStart  = kirpich::RoomMatchStart{.opponentSeat = 0, .clocks = false};

    for (int i = 0; i < 6 && !(master.flow.gameState == GameState::INIT_2P_MUSIC_SELECTION &&
                               slave.flow.gameState == GameState::INIT_2P_MUSIC_SELECTION);
         ++i) {
        for (GameContext* g : {&master, &slave}) {
            if (g->flow.gameState != GameState::INIT_2P_MUSIC_SELECTION) frame(*g, probe);
            sys::linkBeat(*g);
        }
        two_player_test::deliverBytes(master, slave);
        two_player_test::deliverBytes(slave, master);
    }
    EXPECT_EQ(master.flow.gameState, GameState::INIT_2P_MUSIC_SELECTION);
    EXPECT_EQ(slave.flow.gameState, GameState::INIT_2P_MUSIC_SELECTION);
    EXPECT_EQ(master.multiplayer.role, SerialRole::MASTER);
    EXPECT_EQ(slave.multiplayer.role, SerialRole::SLAVE);
    EXPECT_FALSE(master.room.matchStart.has_value());
    ASSERT_TRUE(master.link.opponentProfile.has_value());
    EXPECT_EQ(master.link.opponentProfile, master.room.roster[1]);
    EXPECT_TRUE(master.link.opponentIconPending) << "the opponent's icon to go up";
    EXPECT_EQ(slave.link.opponentProfile, slave.room.roster[0]);
}

// A clock with no answer has the master clock again.
TEST(RoomScreens, AnUnansweredClockIsClockedAgain) {
    Probe       probe;
    GameContext master     = inRoom({"ann", "bob"}, false, GameState::ROOM_LOBBY);
    master.room.matchStart = kirpich::RoomMatchStart{.opponentSeat = 1, .clocks = true};
    frame(master, probe);
    ASSERT_EQ(master.link.outgoing.size(), 1u);
    master.link.outgoing = {};
    master.multiplayer.transferCompleted = 1;  // the wait ran out, electing nothing
    frame(master, probe);
    EXPECT_EQ(master.flow.gameState, GameState::ROOM_LOBBY);
    EXPECT_TRUE(master.link.outgoing.empty());
    frame(master, probe);
    EXPECT_EQ(master.link.outgoing.size(), 1u) << "clocked again";
}

// ── The watched match ───────────────────────────────────────────────────────────────────────────

// Start opens the settings over the match being watched, which they return to.
TEST(RoomScreens, AWatchersStartOpensTheSettings) {
    Probe       probe;
    GameContext game  = inRoom({"ann", "bob", "cid"}, false, GameState::SPECTATING);
    game.room.ownSeat = 2;
    frame(game, probe, {Action::Start});
    EXPECT_EQ(game.flow.gameState, GameState::INIT_SETTINGS);
    EXPECT_TRUE(game.screens.settingsOpen);
    EXPECT_EQ(game.screens.settingsReturn, GameState::SPECTATING);
}

// Nothing else a watcher presses acts but Select (TheRoomMenuOpensFromTheWatchedMatch, test_room_menu.cpp): no B,
// no A, no back arrow, no right button, no click.
TEST(RoomScreens, NothingElseActsOnAWatchedMatch) {
    for (const Action action : {Action::Back, Action::Confirm, Action::MenuUp, Action::MenuDown}) {
        Probe       probe;
        GameContext game  = inRoom({"ann", "bob", "cid"}, true, GameState::SPECTATING);
        frame(game, probe, {action});
        EXPECT_EQ(game.flow.gameState, GameState::SPECTATING) << static_cast<int>(action);
        EXPECT_FALSE(game.roomScreen.asking);
        EXPECT_EQ(game.audioCues.square, SquareSfxId::NONE);
        EXPECT_EQ(probe.starts, 0);
    }
    for (const sys::PointerState mouse : {click(6, 6), click(80, 80, true), click(20, 134), click(80, 60)}) {
        Probe       probe;
        GameContext game = inRoom({"ann", "bob", "cid"}, true, GameState::SPECTATING);
        frame(game, probe, {}, mouse);
        EXPECT_EQ(game.flow.gameState, GameState::SPECTATING);
        EXPECT_FALSE(game.roomScreen.asking);
        EXPECT_EQ(probe.starts, 0);
    }
}

// The watched match's end brings the watcher to the end-of-match screen, or to Room Updates ahead of it, once.
TEST(RoomScreens, AWatchedMatchsEndBringsTheResult) {
    for (const bool departed : {false, true}) {
        Probe       probe;
        GameContext game  = inRoom({"ann", "bob", "cid"}, false, GameState::SPECTATING);
        game.room.ownSeat = 2;
        frame(game, probe);
        EXPECT_EQ(game.flow.gameState, GameState::SPECTATING);
        game.room.lastMatch = kirpich::MatchEnd{.winner = 0, .loser = 1, .next = 2};
        if (departed) game.room.departures.push_back(named("dan"));
        frame(game, probe);
        EXPECT_EQ(game.flow.gameState, departed ? GameState::ROOM_UPDATES : GameState::ROOM_RESULT);
        EXPECT_FALSE(game.roomScreen.played);
    }
}

// A match the host starts that the watcher plays is taken up from the watched match as from every room screen.
TEST(RoomScreens, AWatcherTakesUpAMatchItPlays) {
    Probe       probe;
    GameContext game                  = inRoom({"ann", "bob", "cid"}, false, GameState::SPECTATING);
    game.room.ownSeat                 = 1;
    game.room.matchStart              = kirpich::RoomMatchStart{.opponentSeat = 0, .clocks = false};
    game.multiplayer.role             = SerialRole::SLAVE;  // the master's clock elected it
    game.multiplayer.transferCompleted = 1;
    frame(game, probe);
    EXPECT_EQ(game.flow.gameState, GameState::INIT_2P_MUSIC_SELECTION);
    EXPECT_EQ(game.link.opponentProfile, game.room.roster[0]);
}

// The host announces the room while it watches, as its lobby does; a joiner announces nothing.
TEST(RoomScreens, TheHostAnnouncesWhileWatching) {
    Probe       probe;
    GameContext host = inRoom({"ann", "bob", "host"}, true, GameState::SPECTATING);
    frame(host, probe);
    EXPECT_EQ(probe.announced, 1);
    GameContext joiner = inRoom({"ann", "bob", "cid"}, false, GameState::SPECTATING);
    frame(joiner, probe);
    EXPECT_EQ(probe.announced, 1);
}

// ── The end-of-match screen ─────────────────────────────────────────────────────────────────────

// The winner: `you won!`, and `the next challenger` over the challenger's card once the host has said who; with
// nobody waiting, neither.
TEST(RoomScreens, TheWinnersScreen) {
    GameContext game = inRoom({"ann", "bob", "cid"}, false, GameState::ROOM_RESULT);
    sys::enterRoomResult(game, true, true);
    {
        r::Layers  layers  = screenOf(game);
        const auto content = contentOf(layers);
        expectDrawn(content, centered("you won!", 32), "you won");
        EXPECT_FALSE(find(content, centered("the next challenger", 72)[0].key.value).has_value())
            << "nobody named yet";
        EXPECT_FALSE(hasCard(content)) << "no card before the host says who";
    }
    game.room.lastMatch = kirpich::MatchEnd{.winner = 0, .loser = 1, .next = std::nullopt};
    {
        r::Layers layers = screenOf(game);
        EXPECT_FALSE(find(contentOf(layers), centered("the next challenger", 72)[0].key.value).has_value())
            << "nobody waiting";
    }
    game.room.lastMatch = kirpich::MatchEnd{.winner = 0, .loser = 2, .next = 1};
    r::Layers  layers  = screenOf(game);
    const auto content = contentOf(layers);
    expectDrawn(content, centered("the next challenger", 72), "the next challenger");
    expectDrawn(content,
                r::PlayerCard("room-card", game.room.roster[1], SerialRole::SLAVE, r::IconSheet{}, layout::kCardLayout,
                              kAtlas, kRamp),
                "the challenger's card");
    EXPECT_FALSE(find(content, centered("start next match", 132)[0].key.value).has_value()) << "a joiner";
}

// The loser: `you lost!` and its fate wrapped to twenty characters from y 64; no card.
TEST(RoomScreens, TheLosersScreen) {
    GameContext game = inRoom({"ann", "bob", "cid"}, false, GameState::ROOM_RESULT);
    sys::enterRoomResult(game, false, true);
    game.room.lastMatch = kirpich::MatchEnd{.winner = 0, .loser = 2, .next = 1};
    r::Layers  layers  = screenOf(game);
    const auto content = contentOf(layers);
    expectDrawn(content, centered("you lost!", 32), "you lost");
    expectDrawn(content, centered("you will return to", 64), "the fate's first line");
    expectDrawn(content, centered("the back of the", 72), "its second");
    expectDrawn(content, centered("queue", 80), "its third");
    EXPECT_FALSE(hasCard(content)) << "the loser's screen has no card";
}

// A watcher: who defeated whom, wrapped, `next challenger`, and the card; who won when the loser has left.
TEST(RoomScreens, AWatchersScreen) {
    GameContext game    = inRoom({"ann", "bob", "cid"}, false, GameState::ROOM_RESULT);
    game.room.lastMatch = kirpich::MatchEnd{.winner = 0, .loser = 2, .next = 1};
    {
        r::Layers  layers  = screenOf(game);
        const auto content = contentOf(layers);
        expectDrawn(content, centered("ann has defeated", 32), "who defeated whom, first line");
        expectDrawn(content, centered("cid!", 40), "its second line");
        expectDrawn(content, centered("next challenger", 72), "next challenger");
        expectDrawn(content, r::PlayerCard("room-card", game.room.roster[1], SerialRole::SLAVE, r::IconSheet{},
                                           layout::kCardLayout, kAtlas, kRamp),
                    "the card");
    }
    game.room.lastMatch = kirpich::MatchEnd{.winner = 0, .loser = -1, .next = 1};
    r::Layers layers = screenOf(game);
    expectDrawn(contentOf(layers), centered("ann has won!", 32), "the loser has left");
}

// The host's screen shows `start next match` while a match can start, and Start or a click on it starts one.
TEST(RoomScreens, TheHostStartsTheNextMatchFromTheResult) {
    Probe       probe;
    GameContext host = inRoom({"host", "ann", "bob"}, true, GameState::ROOM_RESULT);
    sys::enterRoomResult(host, true, true);
    {
        r::Layers layers = screenOf(host);
        EXPECT_FALSE(find(contentOf(layers), centered("start next match", 132)[0].key.value).has_value());
    }
    host.room.canStart = true;
    r::Layers layers   = screenOf(host);
    expectDrawn(contentOf(layers), centered("start next match", 132), "start next match");

    frame(host, probe, {Action::Start});
    EXPECT_EQ(probe.starts, 1);
    EXPECT_EQ(probe.reports, std::vector<bool>{true}) << "the result told once, on the first frame";
    frame(host, probe, {}, click(100, 134));
    EXPECT_EQ(probe.starts, 2);
    EXPECT_EQ(probe.reports.size(), 1u);
}

// Room Updates is shown once a match: from the end-of-match screen, A and a click stay where they are, so the
// two never take turns.
TEST(RoomScreens, TheResultDoesNotReturnToRoomUpdates) {
    Probe       probe;
    GameContext game     = inRoom({"ann", "bob"}, false, GameState::ROOM_RESULT);
    game.room.departures = {named("sorelose")};
    sys::enterRoomResult(game, false, false);
    ASSERT_EQ(game.flow.gameState, GameState::ROOM_UPDATES);
    frame(game, probe, {}, click(80, 60));
    ASSERT_EQ(game.flow.gameState, GameState::ROOM_RESULT);
    for (int i = 0; i < 3; ++i) {
        frame(game, probe, {}, click(80, 60));
        EXPECT_EQ(game.flow.gameState, GameState::ROOM_RESULT);
        frame(game, probe, {Action::Confirm});
        EXPECT_EQ(game.flow.gameState, GameState::ROOM_RESULT);
    }
}

// In a room, B, the back arrow and the right button go to the lobby, which does not send the copy back: a host
// left alone - Room Updates, then the end-of-match screen - can close the room from there.
TEST(RoomScreens, BLeavesTheResultForTheLobby) {
    for (const sys::PointerState mouse : {sys::PointerState{}, click(6, 6), click(80, 80, true)}) {
        Probe       probe;
        GameContext host = inRoom({"host"}, true, GameState::ROOM_RESULT);
        host.room.lastMatch  = kirpich::MatchEnd{.winner = 0, .loser = -1, .next = std::nullopt};
        host.room.departures = {named("fartnokr")};
        sys::enterRoomResult(host, true, false);
        ASSERT_EQ(host.flow.gameState, GameState::ROOM_UPDATES) << "who has left, first";
        frame(host, probe, {Action::Confirm});
        ASSERT_EQ(host.flow.gameState, GameState::ROOM_RESULT);
        if (mouse.onScreen) {
            frame(host, probe, {}, mouse);
        } else {
            frame(host, probe, {Action::Back});
        }
        EXPECT_EQ(host.flow.gameState, GameState::ROOM_LOBBY);
        frame(host, probe);
        EXPECT_EQ(host.flow.gameState, GameState::ROOM_LOBBY) << "the match's end is shown once";
        frame(host, probe, {Action::Back});
        EXPECT_TRUE(host.roomScreen.asking) << "and the room can be closed";
    }
    GameContext game;
    game.multiplayer.role = SerialRole::MASTER;
    sys::enterRoomResult(game, true, false);
    Probe probe;
    frame(game, probe, {Action::Back});
    EXPECT_EQ(game.flow.gameState, GameState::ROOM_RESULT) << "a Host Game's takes no B";
}

// A room's end-of-match screen has the back arrow while the mouse is here; a Host Game's has none.
TEST(RoomScreens, TheResultsBackArrow) {
    GameContext room          = inRoom({"ann", "bob"}, false, GameState::ROOM_RESULT);
    room.roomScreen.mouseHere = true;
    r::Layers roomLayers      = screenOf(room);
    EXPECT_TRUE(find(contentOf(roomLayers), "back-button").has_value());
    GameContext game;
    game.flow.gameState       = GameState::ROOM_RESULT;
    game.roomScreen.mouseHere = true;
    r::Layers gameLayers      = screenOf(game);
    EXPECT_FALSE(find(contentOf(gameLayers), "back-button").has_value());
}

// In a Host Game the other player's card counts the match just played: their win when this copy lost.
TEST(RoomScreens, AHostGamesCardCountsTheMatch) {
    GameContext game;
    game.multiplayer.role     = SerialRole::SLAVE;
    game.link.opponentProfile = named("ann", 3, 4);
    sys::enterRoomResult(game, false, true);
    EXPECT_EQ(game.link.opponentProfile->figures.matchesWon, 4u);
    EXPECT_EQ(game.link.opponentProfile->figures.matchesLost, 4u);
    EXPECT_EQ(game.link.opponentProfile->figures.matches, 1u);
    sys::enterRoomResult(game, true, true);
    EXPECT_EQ(game.link.opponentProfile->figures.matchesLost, 5u);

    GameContext room          = inRoom({"ann", "bob"}, false, GameState::ROOM_RESULT);
    room.link.opponentProfile = named("bob", 3, 4);
    sys::enterRoomResult(room, true, true);
    EXPECT_EQ(room.link.opponentProfile->figures.matchesLost, 4u) << "a room's records are the host's to count";
}

// Room Updates comes up by itself after a match while anyone has left: straight away when the news is already
// in, as soon as it arrives otherwise, and for a watcher too. Any press moves on to the end-of-match screen,
// once.
TEST(RoomScreens, RoomUpdatesComesFirst) {
    Probe       probe;
    GameContext player = inRoom({"ann", "bob"}, false, GameState::ROOM_RESULT);
    sys::enterRoomResult(player, true, true);
    EXPECT_EQ(player.flow.gameState, GameState::ROOM_RESULT) << "nobody gone yet";
    frame(player, probe);
    EXPECT_EQ(probe.reports, std::vector<bool>{true});
    player.room.departures = {named("cid")};
    frame(player, probe);
    EXPECT_EQ(player.flow.gameState, GameState::ROOM_UPDATES) << "as soon as the host says";
    for (const Action press : {Action::Confirm, Action::Back, Action::Start}) {
        player.flow.gameState = GameState::ROOM_UPDATES;
        frame(player, probe, {press});
        EXPECT_EQ(player.flow.gameState, GameState::ROOM_RESULT);
        frame(player, probe);
        EXPECT_EQ(player.flow.gameState, GameState::ROOM_RESULT) << "shown once";
    }
    player.flow.gameState = GameState::ROOM_UPDATES;
    frame(player, probe, {}, click(80, 60));
    EXPECT_EQ(player.flow.gameState, GameState::ROOM_RESULT) << "a click moves on too";

    // The news already in: Room Updates is the first screen, and it sends the report and resets the protocol.
    GameContext first   = inRoom({"ann", "bob"}, false, GameState::ROOM_RESULT);
    first.room.departures = {named("cid")};
    first.multiplayer.role = SerialRole::MASTER;
    sys::enterRoomResult(first, false, true);
    EXPECT_EQ(first.flow.gameState, GameState::ROOM_UPDATES);
    Probe firstProbe;
    frame(first, firstProbe);
    EXPECT_EQ(firstProbe.reports, std::vector<bool>{false});
    EXPECT_EQ(first.multiplayer.role, SerialRole{});

    // A watcher.
    GameContext watcher   = inRoom({"ann", "bob", "cid"}, false, GameState::ROOM_LOBBY);
    watcher.room.departures = {named("dee")};
    watcher.room.lastMatch  = kirpich::MatchEnd{.winner = 0, .loser = 1, .next = 2};
    frame(watcher, probe);
    EXPECT_EQ(watcher.flow.gameState, GameState::ROOM_UPDATES);

}

// ── Room Updates ────────────────────────────────────────────────────────────────────────────────

// A passage per departure, wrapped to twenty characters from y 32, a blank line between two; B goes back.
TEST(RoomScreens, RoomUpdatesNamesWhoHasLeft) {
    Probe       probe;
    GameContext game = inRoom({"ann", "bob"}, false, GameState::ROOM_UPDATES);
    game.room.departures = {named("sorelose"), LinkedProfile{}};
    r::Layers  layers  = screenOf(game);
    const auto content = contentOf(layers);
    expectDrawn(content, centered("room updates", 16), "the heading");
    expectDrawn(content, centered("sorelose has left", 32), "the first passage's first line");
    expectDrawn(content, centered("the room", 40), "its second");
    expectDrawn(content, centered("player has left the", 56), "the second passage, after a blank line");
    expectDrawn(content, centered("room", 64), "its second line");

    frame(game, probe, {Action::Back});
    EXPECT_EQ(game.flow.gameState, GameState::ROOM_RESULT);
}

// Room Updates is the same for every copy: the host's Start moves on to the end-of-match screen as anyone's
// does, and starts no match, whether or not one can start; the page shows no presses.
TEST(RoomScreens, RoomUpdatesStartsNoMatch) {
    Probe       probe;
    GameContext host     = inRoom({"host", "ann"}, true, GameState::ROOM_UPDATES);
    host.room.canStart   = true;
    host.room.departures = {named("bob")};
    {
        r::Layers layers = screenOf(host);
        EXPECT_FALSE(find(contentOf(layers), centered("start next match", 132)[0].key.value).has_value());
    }
    frame(host, probe, {Action::Start});
    EXPECT_EQ(probe.starts, 0);
    EXPECT_EQ(host.flow.gameState, GameState::ROOM_RESULT);
    host.flow.gameState = GameState::ROOM_UPDATES;
    frame(host, probe, {}, click(30, 134));
    EXPECT_EQ(probe.starts, 0);
    EXPECT_EQ(host.flow.gameState, GameState::ROOM_RESULT);
}

// No more passages are begun than fit above the presses.
TEST(RoomScreens, RoomUpdatesStopsAboveThePresses) {
    GameContext game = inRoom({"ann", "bob"}, false, GameState::ROOM_UPDATES);
    for (int i = 0; i < 8; ++i) game.room.departures.push_back(named("sorelose"));
    r::Layers layers = screenOf(game);
    for (const retropp::Sprite& s : contentOf(layers)) {
        EXPECT_LE(s.y + 8, 132) << s.key.value;
    }
    // Two lines and a blank each: four passages fill 32 through 120.
    EXPECT_TRUE(find(contentOf(layers), centered("sorelose has left", 104)[0].key.value).has_value());
    EXPECT_FALSE(find(contentOf(layers), centered("sorelose has left", 128)[0].key.value).has_value());
}

// ── A Host Game's end-of-match screen ───────────────────────────────────────────────────────────

// The other player is the next challenger; the master's screen says push start, and its Start begins the next
// match for both: the start code goes out, and the slave leaves when it reads it.
TEST(RoomScreens, AHostGamesResultIsTheRematch) {
    Probe       probe;
    GameContext master;
    master.multiplayer.role = SerialRole::MASTER;
    sys::enterRoomResult(master, true, true);
    const LinkedProfile other = named("bob", 3, 4);
    {
        r::Layers  layers  = screenOf(master, other);
        const auto content = contentOf(layers);
        expectDrawn(content, centered("you won!", 32), "you won");
        expectDrawn(content, centered("the next challenger", 72), "the next challenger");
        expectDrawn(content, r::PlayerCard("room-card", other, SerialRole::SLAVE, r::IconSheet{}, layout::kCardLayout,
                                           kAtlas, kRamp),
                    "the other player's card, as Luigi");
        expectDrawn(content, centered("push start", 132), "push start");
    }
    EXPECT_FALSE(master.roomScreen.reportOwed) << "a Host Game has no room to tell";

    GameContext slave;
    slave.multiplayer.role = SerialRole::SLAVE;
    sys::enterRoomResult(slave, false, true);
    {
        r::Layers  layers  = screenOf(slave, named("ann"));
        const auto content = contentOf(layers);
        expectDrawn(content, centered("you lost!", 32), "you lost");
        expectDrawn(content, centered("the next challenger", 72), "the same words on the loser's");
        EXPECT_FALSE(find(content, centered("push start", 132)[0].key.value).has_value()) << "the slave's";
    }

    frame(slave, probe, {Action::Start});
    EXPECT_EQ(slave.flow.gameState, GameState::ROOM_RESULT) << "the slave's Start does nothing";

    master.multiplayer.subsequentRound = true;
    frame(master, probe, {Action::Start});
    EXPECT_EQ(master.flow.gameState, GameState::INIT_2P_DIFFICULTY);
    EXPECT_EQ(master.multiplayer.tx, kirpich::kSerialStartGame);
    EXPECT_EQ(master.multiplayer.sendPending, kirpich::kSerialStartGame);
    EXPECT_FALSE(master.multiplayer.subsequentRound) << "a new match";

    slave.multiplayer.rx = kirpich::kSerialStartGame;
    frame(slave, probe);
    EXPECT_EQ(slave.flow.gameState, GameState::INIT_2P_DIFFICULTY);
    EXPECT_EQ(probe.reports.size(), 0u);
}

// On a Host Game's end-of-match screen the master's click on the presses' line is its Start; the slave's
// click does nothing, and a Host Game's screen takes no way back.
TEST(RoomScreens, AHostGameMastersClickStartsTheNextMatch) {
    Probe       probe;
    GameContext slave;
    slave.multiplayer.role = SerialRole::SLAVE;
    sys::enterRoomResult(slave, false, true);
    frame(slave, probe, {}, click(80, 134));
    frame(slave, probe, {Action::Back}, click(80, 80, true));
    EXPECT_EQ(slave.flow.gameState, GameState::ROOM_RESULT);

    GameContext master;
    master.multiplayer.role = SerialRole::MASTER;
    sys::enterRoomResult(master, true, true);
    frame(master, probe, {}, click(80, 80));
    EXPECT_EQ(master.flow.gameState, GameState::ROOM_RESULT) << "a click off the presses";
    frame(master, probe, {}, click(80, 134));
    EXPECT_EQ(master.flow.gameState, GameState::INIT_2P_DIFFICULTY);
    EXPECT_EQ(master.multiplayer.sendPending, kirpich::kSerialStartGame);
}

// ── The installer ───────────────────────────────────────────────────────────────────────────────

TEST(RoomScreens, TheInstallerFillsTheSixSlots) {
    Probe                    probe;
    sys::GameStateDispatcher dispatcher;
    sys::installRoomScreens(dispatcher, probe.room(), probe.connect());
    GameContext host = inRoom({"host", "ann"}, true, GameState::ROOM_LOBBY);
    dispatcher.tick(host, actionSet({Action::Start}));
    EXPECT_EQ(probe.starts, 1);

    GameContext result = inRoom({"host", "ann"}, false, GameState::ROOM_RESULT);
    sys::enterRoomResult(result, true, true);
    dispatcher.tick(result, retropp::ActionSet{});
    EXPECT_EQ(probe.reports.size(), 1u);

    GameContext updates = inRoom({"host", "ann"}, false, GameState::ROOM_UPDATES);
    dispatcher.tick(updates, retropp::ActionSet{});
    dispatcher.tick(updates, actionSet({Action::Back}));
    EXPECT_EQ(updates.flow.gameState, GameState::ROOM_RESULT);

    GameContext tie = inRoom({"host", "ann"}, true, GameState::ROOM_TIE_BREAK);
    tie.room.phase  = kirpich::RoomPhase::TIE_BREAK;
    dispatcher.tick(tie, actionSet({Action::Start}));
    EXPECT_EQ(probe.starts, 2);

    GameContext choice = inRoom({"host", "ann"}, true, GameState::ROOM_CHOICE);
    choice.room.phase  = kirpich::RoomPhase::OVER;
    dispatcher.tick(choice, actionSet({Action::Confirm}));
    EXPECT_EQ(probe.restarts, 1);

    GameContext watching = inRoom({"ann", "bob", "host"}, true, GameState::SPECTATING);
    dispatcher.tick(watching, actionSet({Action::Start}));
    EXPECT_EQ(watching.flow.gameState, GameState::INIT_SETTINGS);
}

// ── The room's tie-breaker and its end ──────────────────────────────────────────────────────────

namespace {

// A room of `names` at `phase`, as this copy holds it, each seat with no series wins or losses.
GameContext roomAt(std::initializer_list<std::string_view> names, bool hosting, GameState state,
                   kirpich::RoomPhase phase, kirpich::RoomKind kind = kirpich::RoomKind::SERIES) {
    GameContext game = inRoom(names, hosting, state);
    game.room.kind   = kind;
    game.room.phase  = phase;
    game.room.standings.resize(game.room.roster.size());
    return game;
}

bool drawn(std::span<const retropp::Sprite> content, std::string_view text, int y) {
    return find(content, centered(text, y)[0].key.value).has_value() &&
           find(content, centered(text, y)[0].key.value)->y == y;
}

}  // namespace

// The lobby's count line names the room's mode: `series` and `knockout` as it names `endless`.
TEST(RoomScreens, TheLobbyNamesEveryRoomMode) {
    for (const auto& [kind, line] : {std::pair{kirpich::RoomKind::SERIES, std::string_view{"series  3 of 8"}},
                                     std::pair{kirpich::RoomKind::KNOCKOUT, std::string_view{"knockout  3 of 8"}}}) {
        GameContext game = roomAt({"host", "ann", "bob"}, true, GameState::ROOM_LOBBY, kirpich::RoomPhase::PLAYING, kind);
        r::Layers   layers = screenOf(game);
        expectDrawn(contentOf(layers), centered(line, 32), line);
    }
}

// A Knockout's loser is eliminated: `you have been eliminated`, wrapped from y 64, in place of the queue line.
TEST(RoomScreens, AKnockoutsLoserIsEliminated) {
    GameContext game = roomAt({"ann", "bob", "cid"}, false, GameState::ROOM_RESULT, kirpich::RoomPhase::PLAYING,
                              kirpich::RoomKind::KNOCKOUT);
    sys::enterRoomResult(game, false, true);
    game.room.lastMatch = kirpich::MatchEnd{.winner = 0, .loser = 2, .next = 1};
    r::Layers  layers   = screenOf(game);
    const auto content  = contentOf(layers);
    expectDrawn(content, centered("you lost!", 32), "you lost");
    expectDrawn(content, centered("you have been", 64), "the elimination's first line");
    expectDrawn(content, centered("eliminated", 72), "its second");
    EXPECT_FALSE(drawn(content, "you will return to", 64)) << "no queue to return to";
}

// A match that brings the room to its tie-breaker or its end shows no `start next match`, though two seats
// could play, and the host's Start moves on rather than starting one.
TEST(RoomScreens, TheRoomsEndShowsNoStartNextMatch) {
    for (const kirpich::RoomPhase phase : {kirpich::RoomPhase::TIE_BREAK, kirpich::RoomPhase::OVER}) {
        Probe       probe;
        GameContext host = roomAt({"host", "ann", "bob"}, true, GameState::ROOM_RESULT, phase);
        sys::enterRoomResult(host, true, true);
        host.room.canStart  = true;
        host.room.lastMatch = kirpich::MatchEnd{.winner = 0, .loser = 2, .next = std::nullopt};
        {
            r::Layers layers = screenOf(host);
            EXPECT_FALSE(drawn(contentOf(layers), "start next match", 132));
        }
        frame(host, probe);
        frame(host, probe, {Action::Start});
        EXPECT_EQ(probe.starts, 0);
        EXPECT_EQ(host.flow.gameState, phase == kirpich::RoomPhase::TIE_BREAK ? GameState::ROOM_TIE_BREAK
                                                                              : GameState::ROOM_CHOICE);
        EXPECT_EQ(host.audioCues.square, SquareSfxId::CHANGE_SCREEN);
    }
}

// Every press moves every copy on from the end-of-match screen to the room's tie-breaker or its end; nothing
// takes it to the lobby, and nothing moves it on without a press.
TEST(RoomScreens, EveryPressMovesOnToTheRoomsEnd) {
    struct Press {
        std::initializer_list<Action> actions;
        sys::PointerState             mouse;
    };
    const std::array<Press, 6> presses{{{{Action::Confirm}, {}},
                                        {{Action::Start}, {}},
                                        {{Action::Back}, {}},
                                        {{}, click(80, 100)},
                                        {{}, click(80, 100, true)},
                                        {{}, click(6, 6)}}};
    for (const Press& press : presses) {
        Probe       probe;
        GameContext game = roomAt({"ann", "bob", "cid"}, false, GameState::ROOM_RESULT, kirpich::RoomPhase::OVER);
        game.room.ownSeat   = 2;
        game.room.lastMatch = kirpich::MatchEnd{.winner = 0, .loser = 1, .next = std::nullopt};
        sys::enterRoomResult(game, false, true);
        frame(game, probe);
        ASSERT_EQ(game.flow.gameState, GameState::ROOM_RESULT) << "nothing moves on by itself";
        frame(game, probe, press.actions, press.mouse);
        EXPECT_EQ(game.flow.gameState, GameState::ROOM_CHOICE);
        EXPECT_TRUE(game.roomScreen.endShown);
    }
}

// The tie-breaker screen: the lobby's heading, `the series is tied!`, `tie breaker` over the first two seats' rows
// ending with their series records, and the host's `start begin`; a joiner's has no presses.
TEST(RoomScreens, TheTieBreakerScreen) {
    GameContext host = roomAt({"ann", "bob", "cid"}, true, GameState::ROOM_TIE_BREAK, kirpich::RoomPhase::TIE_BREAK);
    host.room.standings[0] = kirpich::RoomSeatStanding{.seriesWins = 2, .seriesLosses = 1};
    host.room.standings[1] = kirpich::RoomSeatStanding{.seriesWins = 2, .seriesLosses = 1};
    host.room.standings[2] = kirpich::RoomSeatStanding{.seriesWins = 0, .seriesLosses = 2};
    {
        r::Layers  layers  = screenOf(host);
        const auto content = contentOf(layers);
        expectDrawn(content, centered("hosting room", 16), "the host's heading");
        expectDrawn(content, centered("the series is tied!", 32), "the tie");
        expectDrawn(content, centered("tie breaker", 56), "tie breaker");
        expectDrawn(content, r::TieBreakRows(host.room.roster, host.room.standings, kNoIcons, kAtlas, kRamp),
                    "the tied players");
        expectDrawn(content, r::Glyphs("2-1", 152 - 3 * layout::kGlyph, 72, layout::kGlyph, kAtlas, kRamp),
                    "the first tied player's series record");
        expectDrawn(content, r::Glyphs("bob", layout::kRosterNameX, 88, layout::kGlyph, kAtlas, kRamp),
                    "the second tied player, a row under");
        EXPECT_FALSE(find(content, "room-tie-2-icon").has_value()) << "two rows";
        expectDrawn(content, centered("start begin", 132), "the host's presses");
    }
    GameContext joiner = roomAt({"ann", "bob"}, false, GameState::ROOM_TIE_BREAK, kirpich::RoomPhase::TIE_BREAK);
    r::Layers   layers = screenOf(joiner);
    expectDrawn(contentOf(layers), centered("room", 16), "a joiner's heading");
    EXPECT_FALSE(drawn(contentOf(layers), "start begin", 132)) << "a joiner waits for the host";
}

// The tie-breaker's rows draw a seat's series wins and losses, never the player's lifetime record.
TEST(RoomScreens, TheTieBreakersRowsReadTheSeriesRecord) {
    std::vector<LinkedProfile> roster{named("ann", 40, 2), named("bob", 1, 30)};
    const std::vector<kirpich::RoomSeatStanding> standings{{.seriesWins = 1, .seriesLosses = 3},
                                                          {.seriesWins = 3, .seriesLosses = 1}};
    const r::Sprites rows = r::TieBreakRows(roster, standings, kNoIcons, kAtlas, kRamp);
    EXPECT_EQ(r::seriesRecordText(standings[0]), "1-3");
    expectDrawn(rows, r::Glyphs("1-3", 152 - 3 * layout::kGlyph, 72, layout::kGlyph, kAtlas, kRamp), "ann's");
    expectDrawn(rows, r::Glyphs("3-1", 152 - 3 * layout::kGlyph, 88, layout::kGlyph, kAtlas, kRamp), "bob's");
    for (const retropp::Sprite& sprite : rows) {
        EXPECT_NE(sprite.y, 104) << "two rows, no third";
    }
}

// The host's Start, or a click on the presses' line, begins the tie-breaker; a joiner's does nothing.
TEST(RoomScreens, TheHostStartsTheTieBreaker) {
    Probe       probe;
    GameContext host = roomAt({"host", "ann"}, true, GameState::ROOM_TIE_BREAK, kirpich::RoomPhase::TIE_BREAK);
    frame(host, probe, {Action::Start});
    EXPECT_EQ(probe.starts, 1);
    frame(host, probe, {}, click(140, 134));
    EXPECT_EQ(probe.starts, 2);
    EXPECT_EQ(host.flow.gameState, GameState::ROOM_TIE_BREAK);

    GameContext joiner = roomAt({"host", "ann"}, false, GameState::ROOM_TIE_BREAK, kirpich::RoomPhase::TIE_BREAK);
    frame(joiner, probe, {Action::Start});
    frame(joiner, probe, {}, click(80, 134));
    EXPECT_EQ(probe.starts, 2);
    EXPECT_FALSE(joiner.roomScreen.asking);
}

// Every way out of the tie-breaker screen asks first, as the lobby does, under its heading.
TEST(RoomScreens, LeavingTheTieBreakerAsksFirst) {
    for (const sys::PointerState mouse : {sys::PointerState{}, click(80, 80, true), click(6, 6)}) {
        Probe       probe;
        GameContext host = roomAt({"host", "ann"}, true, GameState::ROOM_TIE_BREAK, kirpich::RoomPhase::TIE_BREAK);
        if (mouse.onScreen) {
            frame(host, probe, {}, mouse);
        } else {
            frame(host, probe, {Action::Back});
        }
        EXPECT_TRUE(host.roomScreen.asking);
        {
            r::Layers layers = screenOf(host);
            EXPECT_EQ(layers[1].key.value, "room-question");
        }
        frame(host, probe, {Action::MenuRight});
        frame(host, probe, {Action::Confirm});  // "yes"
        EXPECT_EQ(host.flow.gameState, GameState::GAME_RULES);
        EXPECT_EQ(probe.stoppedHosting, 1);
        EXPECT_EQ(host.room, kirpich::RoomState{});
    }
}

// The choice screen names who won the room, by its mode, and gives the host its two rows with the cursor before
// the chosen one; a joiner waits for the host.
TEST(RoomScreens, TheChoiceScreensWords) {
    GameContext host  = roomAt({"mario", "luigi"}, true, GameState::ROOM_CHOICE, kirpich::RoomPhase::OVER);
    host.room.winner  = 0;
    host.roomScreen.mouseHere = true;
    {
        r::Layers  layers  = screenOf(host);
        const auto content = contentOf(layers);
        expectDrawn(content, centered("hosting room", 16), "the host's heading");
        expectDrawn(content, centered("mario wins the", 32), "the series' winner, first line");
        expectDrawn(content, centered("series!", 40), "its second");
        expectDrawn(content, r::Glyphs("play again", 24, 72, layout::kGlyph, kAtlas, kRamp), "play again");
        expectDrawn(content, r::Glyphs("close room", 24, 88, layout::kGlyph, kAtlas, kRamp), "close room");
        expectDrawn(content, r::Glyphs("-", 8, 72, layout::kGlyph, kAtlas, kRamp), "the cursor on play again");
        EXPECT_FALSE(find(content, r::BackButton(true, kAtlas, kRamp)[0].key.value).has_value())
            << "the host's has no back arrow";
    }
    host.room.kind          = kirpich::RoomKind::KNOCKOUT;
    host.roomScreen.chooseClose = true;
    {
        r::Layers  layers  = screenOf(host);
        const auto content = contentOf(layers);
        expectDrawn(content, centered("mario is the last", 32), "the last standing, first line");
        expectDrawn(content, centered("one standing!", 40), "its second");
        expectDrawn(content, r::Glyphs("-", 8, 88, layout::kGlyph, kAtlas, kRamp), "the cursor on close room");
    }
    host.room.kind = kirpich::RoomKind::ENDLESS;
    {
        r::Layers  layers  = screenOf(host);
        const auto content = contentOf(layers);
        expectDrawn(content, centered("the host has ended", 32), "an Endless room the host ended: the line");
        expectDrawn(content, centered("the game early", 40), "its second");
        expectDrawn(content, centered("mario has won!", 48), "then the winner");
        for (const retropp::Sprite& sprite : content) {
            EXPECT_NE(sprite.y, 56) << "nothing after the winner";
        }
    }
    {
        // A joiner reads the same, over its own line.
        GameContext endless = roomAt({"mario", "luigi"}, false, GameState::ROOM_CHOICE, kirpich::RoomPhase::OVER);
        endless.room.winner = 0;
        endless.room.kind   = kirpich::RoomKind::ENDLESS;
        r::Layers  layers   = screenOf(endless);
        const auto content  = contentOf(layers);
        expectDrawn(content, centered("the host has ended", 32), "a joiner's: the line");
        expectDrawn(content, centered("the game early", 40), "its second");
        expectDrawn(content, centered("mario has won!", 48), "then the winner");
        expectDrawn(content, centered("waiting for the host", 72), "the joiner's own line");
    }
    host.room.kind = kirpich::RoomKind::KNOCKOUT;
    host.room.winner.reset();
    {
        r::Layers layers = screenOf(host);
        EXPECT_FALSE(drawn(contentOf(layers), "mario is the last", 32)) << "nobody seated won it";
    }

    GameContext joiner = roomAt({"mario", "luigi"}, false, GameState::ROOM_CHOICE, kirpich::RoomPhase::OVER);
    joiner.room.winner = 1;
    joiner.roomScreen.mouseHere = true;
    r::Layers  layers  = screenOf(joiner);
    const auto content = contentOf(layers);
    expectDrawn(content, centered("room", 16), "a joiner's heading");
    expectDrawn(content, centered("luigi wins the", 32), "the winner");
    expectDrawn(content, centered("waiting for the host", 72), "a joiner waits");
    expectDrawn(content, r::BackButton(true, kAtlas, kRamp), "a joiner's back arrow");
    for (const retropp::Sprite& sprite : content) {
        EXPECT_NE(sprite.y, 88) << "no rows on a joiner's";
    }
    const retropp::Sprite cursor = r::Glyphs("-", 8, 72, layout::kGlyph, kAtlas, kRamp)[0];
    const auto            at8    = find(content, cursor.key.value);
    EXPECT_FALSE(at8 && at8->tile == cursor.tile) << "no cursor on a joiner's: the line's own letter stands there";
}

// The host's choice: Up and Down move the cursor with end stops and TINK; A takes the row - play again restarts
// the room, close room closes it and forgets it.
TEST(RoomScreens, TheHostsChoice) {
    Probe       probe;
    GameContext host = roomAt({"host", "ann"}, true, GameState::ROOM_CHOICE, kirpich::RoomPhase::OVER);
    frame(host, probe, {Action::MenuUp});
    EXPECT_FALSE(host.roomScreen.chooseClose);
    EXPECT_EQ(host.audioCues.square, SquareSfxId{}) << "an end stop says nothing";
    frame(host, probe, {Action::MenuDown});
    EXPECT_TRUE(host.roomScreen.chooseClose);
    EXPECT_EQ(host.audioCues.square, SquareSfxId::TINK);
    frame(host, probe, {Action::MenuDown});
    EXPECT_EQ(host.audioCues.square, SquareSfxId{}) << "an end stop says nothing";
    frame(host, probe, {Action::MenuUp});
    EXPECT_FALSE(host.roomScreen.chooseClose);

    frame(host, probe, {Action::Confirm});
    EXPECT_EQ(probe.restarts, 1);
    EXPECT_EQ(probe.closes, 0);
    EXPECT_EQ(host.flow.gameState, GameState::ROOM_CHOICE) << "the room's playing again takes it to the lobby";

    frame(host, probe, {Action::MenuDown});
    frame(host, probe, {Action::Confirm});
    EXPECT_EQ(probe.closes, 1);
    EXPECT_EQ(host.room, kirpich::RoomState{}) << "the room is forgotten";
    EXPECT_FALSE(host.roomScreen.asking) << "no question first";
}

// The mouse on the host's choice: moving onto a row puts the cursor there, a click takes it, and the right button
// does nothing.
TEST(RoomScreens, TheHostsChoiceTakesTheMouse) {
    Probe       probe;
    GameContext host = roomAt({"host", "ann"}, true, GameState::ROOM_CHOICE, kirpich::RoomPhase::OVER);
    sys::PointerState over{.cursor = {40, 90}, .onScreen = true, .moved = true};
    frame(host, probe, {}, over);
    EXPECT_TRUE(host.roomScreen.chooseClose);
    EXPECT_EQ(probe.closes, 0);
    frame(host, probe, {}, click(80, 80, true));
    frame(host, probe, {}, click(6, 6));
    EXPECT_FALSE(host.roomScreen.asking);
    EXPECT_EQ(host.flow.gameState, GameState::ROOM_CHOICE);
    frame(host, probe, {}, click(40, 73));
    EXPECT_EQ(probe.restarts, 1);
    EXPECT_FALSE(host.roomScreen.chooseClose);
    frame(host, probe, {}, click(150, 89));
    EXPECT_EQ(probe.closes, 1);
}

// A joiner's choice screen waits: A and Start do nothing, and every way out asks before leaving the room.
TEST(RoomScreens, AJoinersChoiceWaits) {
    for (const sys::PointerState mouse : {sys::PointerState{}, click(80, 80, true), click(6, 6)}) {
        Probe       probe;
        GameContext joiner        = roomAt({"host", "ann"}, false, GameState::ROOM_CHOICE, kirpich::RoomPhase::OVER);
        joiner.connect.joinedFrom = GameState::CONNECT_SEARCH;
        frame(joiner, probe, {Action::Confirm});
        frame(joiner, probe, {Action::Start});
        frame(joiner, probe, {}, click(40, 73));
        EXPECT_EQ(probe.restarts + probe.closes, 0);
        EXPECT_FALSE(joiner.roomScreen.asking);
        if (mouse.onScreen) {
            frame(joiner, probe, {}, mouse);
        } else {
            frame(joiner, probe, {Action::Back});
        }
        EXPECT_TRUE(joiner.roomScreen.asking);
        frame(joiner, probe, {Action::MenuRight});
        frame(joiner, probe, {Action::Confirm});  // "yes"
        EXPECT_EQ(joiner.flow.gameState, GameState::CONNECT_SEARCH);
        EXPECT_EQ(probe.cancels, 1);
    }
}

// Both screens follow the room: playing again takes every copy to the lobby with the roster from its front, and a
// tie a departure settled gives way to the choice.
TEST(RoomScreens, TheRoomsEndFollowsTheRoom) {
    for (const GameState state : {GameState::ROOM_TIE_BREAK, GameState::ROOM_CHOICE}) {
        Probe       probe;
        GameContext game       = roomAt({"ann", "bob", "cid", "dan", "eve"}, false, state, kirpich::RoomPhase::PLAYING);
        game.roomScreen.scroll   = 1;
        game.roomScreen.endShown = true;
        frame(game, probe);
        EXPECT_EQ(game.flow.gameState, GameState::ROOM_LOBBY);
        EXPECT_EQ(game.roomScreen.scroll, 0);
        EXPECT_FALSE(game.roomScreen.endShown);
    }
    Probe       probe;
    GameContext game = roomAt({"ann", "bob"}, false, GameState::ROOM_TIE_BREAK, kirpich::RoomPhase::OVER);
    frame(game, probe);
    EXPECT_EQ(game.flow.gameState, GameState::ROOM_CHOICE);
}

// A copy on the lobby when the room has stopped playing is taken on to the tie-breaker or the end, once: a seated
// player who does not play the tie-breaker waits on the tie-breaker screen for its round, then watches it without
// being sent back, and is taken on again only when the room stops again.
TEST(RoomScreens, TheLobbyTakesACopyToTheRoomsEndOnce) {
    Probe       probe;
    GameContext game = roomAt({"ann", "bob", "cid"}, false, GameState::ROOM_LOBBY, kirpich::RoomPhase::TIE_BREAK);
    game.room.ownSeat = 2;
    frame(game, probe);
    EXPECT_EQ(game.flow.gameState, GameState::ROOM_TIE_BREAK);

    game.room.matchStart = kirpich::RoomMatchStart{};  // the tie-breaker, without this copy
    game.room.watching   = true;
    frame(game, probe);
    ASSERT_EQ(game.flow.gameState, GameState::ROOM_TIE_BREAK) << "it waits for the tie-breaker's round";
    game.room.watched.screen.roundOnScreen = true;
    frame(game, probe);
    ASSERT_EQ(game.flow.gameState, GameState::SPECTATING);
    frame(game, probe);
    EXPECT_EQ(game.flow.gameState, GameState::SPECTATING) << "it watches the tie-breaker, not sent back";

    game.room.phase = kirpich::RoomPhase::PLAYING;
    frame(game, probe);
    EXPECT_FALSE(game.roomScreen.endShown);
    game.room.phase = kirpich::RoomPhase::OVER;
    frame(game, probe);
    EXPECT_EQ(game.flow.gameState, GameState::ROOM_CHOICE) << "a room that stops again is shown again";
}

// A room that stops playing while a copy watches takes it on to the tie-breaker screen or the choice screen.
TEST(RoomScreens, AWatchedRoomThatStopsGoesOn) {
    Probe       probe;
    GameContext game = roomAt({"ann", "bob", "cid"}, false, GameState::SPECTATING, kirpich::RoomPhase::OVER,
                              kirpich::RoomKind::KNOCKOUT);
    frame(game, probe);
    EXPECT_EQ(game.flow.gameState, GameState::ROOM_CHOICE);
}
