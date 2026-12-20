// The Room menu - behavioral tests over its logic (src/render/screens/room/room_screens.h), its picture
// (src/render/screens/room/screen.h, card_list.h) and its places (src/render/screens/room/layout.h).
//
// Device-free. The logic reaches the room and the network only through its two wirings, so every case drives the
// handlers with stand-ins that record what they were asked. The pictures are pure functions over the room and the
// screens' state, so the atlas is a plain value with distinguishable handles. The menu is the port's own, so every
// asserted value comes from its stated behavior and the approved pictures.

#include <gtest/gtest.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include <kirpich/action.h>
#include <kirpich/game_state.h>
#include <kirpich/serial_role.h>

#include "data/sfx.h"
#include "render/components/arrow.h"
#include "render/components/box_border.h"
#include "render/components/glyphs.h"
#include "render/components/player_card.h"
#include "render/components/selection_corners.h"
#include "render/components/yes_no_question.h"
#include "render/screens/connect/connect.h"
#include "render/screens/room/layout.h"
#include "render/screens/room/room_screens.h"
#include "render/screens/room/screen.h"
#include "render/tile_atlas.h"
#include "retropp/input.h"
#include "systems/game_context.h"
#include "systems/link_discovery.h"  // kAnnounceEveryTicks
#include "systems/picture.h"         // roomMenuOverTwoPlayerRound
#include "two_player_test_support.h"  // standInProfile

namespace {

namespace sys    = kirpich::systems;
namespace r      = kirpich::render;
namespace layout = kirpich::render::room;
using kirpich::Action;
using kirpich::GameState;
using kirpich::LinkedProfile;
using kirpich::RoomCardMenuRow;
using kirpich::RoomHostMenuRow;
using kirpich::RoomKind;
using kirpich::RoomMenuAsk;
using kirpich::RoomMenuView;
using kirpich::RoomPhase;
using kirpich::SerialRole;
using kirpich::SquareSfxId;
using sys::GameContext;
using two_player_test::standInProfile;

// ── Stand-ins ───────────────────────────────────────────────────────────────────────────────────

// The room and the network, as the menu reaches them: what each seam was asked.
struct Probe {
    int               starts = 0, stoppedHosting = 0, ends = 0, announced = 0;
    std::vector<int>  removed;
    std::vector<bool> marks;

    sys::RoomWiring room() {
        return sys::RoomWiring{
            .startMatch = [this] {
                ++starts;
                return true;
            },
            .removePlayer = [this](int seat) { removed.push_back(seat); },
            .endGame      = [this] { ++ends; },
            .markLastGame = [this](bool last) { marks.push_back(last); },
        };
    }
    sys::ConnectWiring connect() {
        return sys::ConnectWiring{
            .stopHosting = [this] { ++stoppedHosting; },
            .announce    = [this] { ++announced; },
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
        case GameState::ROOM_LOBBY: sys::roomLobby(game, room, connect); return;
        case GameState::SPECTATING: sys::spectate(game, room, connect); return;
        case GameState::ROOM_MENU:  sys::roomMenu(game, room, connect); return;
        default: FAIL() << "not a screen of this test: " << static_cast<int>(game.flow.gameState);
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

sys::PointerState moveTo(int x, int y) {
    return sys::PointerState{.cursor = {x, y}, .onScreen = true, .moved = true};
}

LinkedProfile named(std::string_view name) {
    LinkedProfile profile = standInProfile(name, 100);
    profile.iconEdited    = false;
    return profile;
}

// A room of `names`, seated in that order, as this copy holds it, on `state`.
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

// The same room with the menu open on its cards, opened from `from`.
GameContext onMenu(std::initializer_list<std::string_view> names, bool hosting,
                   GameState from = GameState::ROOM_LOBBY) {
    GameContext game = inRoom(names, hosting, from);
    sys::openRoomMenu(game, from);
    game.flow.timer1 = 5;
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

r::Layers screenOf(const GameContext& game, bool blinkOn = true) {
    return r::RoomScreen(game.roomScreen, game.room, game.flow.gameState, game.flow.twoPlayerRules,
                         game.multiplayer.role, std::nullopt, r::IconSheet{}, kNoIcons, blinkOn, kAtlas, kRamp);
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

bool hasRegion(std::span<const retropp::Region> regions, std::string_view key) {
    for (const retropp::Region& region : regions) {
        if (region.key.value == key) return true;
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

// Whether the regions hold every region of `expected`, by name, with its points.
void expectRegions(std::span<const retropp::Region> regions, const r::Regions& expected, std::string_view what) {
    ASSERT_FALSE(expected.empty()) << what;
    for (const retropp::Region& want : expected) {
        const retropp::Region* got = nullptr;
        for (const retropp::Region& region : regions) {
            if (region.key.value == want.key.value) got = &region;
        }
        ASSERT_NE(got, nullptr) << what << " is missing " << want.key.value;
        ASSERT_EQ(got->shape.points.size(), want.shape.points.size()) << what;
        for (std::size_t p = 0; p < want.shape.points.size(); ++p) {
            EXPECT_EQ(got->shape.points[p].x, want.shape.points[p].x) << what << ": " << want.key.value;
            EXPECT_EQ(got->shape.points[p].y, want.shape.points[p].y) << what << ": " << want.key.value;
        }
    }
}

bool drawnAt(std::span<const retropp::Sprite> content, std::string_view text, int x, int y) {
    const r::Sprites want = r::Glyphs(text, x, y, layout::kGlyph, kAtlas, kRamp);
    const auto       got  = find(content, want[0].key.value);
    return got && got->x == want[0].x && got->y == want[0].y && got->tile == want[0].tile;
}

// A centered run of text as the screens draw it.
r::Sprites centered(std::string_view text, int y) {
    return r::Glyphs(text, layout::centeredX(text), y, layout::kGlyph, kAtlas, kRamp);
}

}  // namespace

// ── Opening and leaving ─────────────────────────────────────────────────────────────────────────

// Select on the lobby opens the menu on its cards, the cursor on the first seat, for the host and a joiner alike.
TEST(RoomMenu, SelectOnTheLobbyOpensIt) {
    for (const bool hosting : {false, true}) {
        Probe       probe;
        GameContext game = inRoom({"ann", "bob", "cid"}, hosting, GameState::ROOM_LOBBY);
        game.roomScreen.menu.cursor = 2;
        frame(game, probe, {Action::Select});
        EXPECT_EQ(game.flow.gameState, GameState::ROOM_MENU) << hosting;
        EXPECT_EQ(game.roomScreen.menu.view, RoomMenuView::CARDS);
        EXPECT_EQ(game.roomScreen.menu.cursor, 0) << "the first seat's card";
        EXPECT_EQ(game.roomScreen.menu.first, 0);
        EXPECT_EQ(game.roomScreen.menu.returnTo, GameState::ROOM_LOBBY);
        EXPECT_EQ(game.audioCues.square, SquareSfxId::CHANGE_SCREEN);
    }
}

// Select on the watched match opens the menu over it.
TEST(RoomMenu, TheRoomMenuOpensFromTheWatchedMatch) {
    Probe       probe;
    GameContext game  = inRoom({"ann", "bob", "cid"}, false, GameState::SPECTATING);
    game.room.ownSeat = 2;
    frame(game, probe, {Action::Select});
    EXPECT_EQ(game.flow.gameState, GameState::ROOM_MENU);
    EXPECT_EQ(game.roomScreen.menu.returnTo, GameState::SPECTATING);
    EXPECT_EQ(game.audioCues.square, SquareSfxId::CHANGE_SCREEN);
}

// B, the back arrow and the right button return to the screen the menu opened from.
TEST(RoomMenu, BackReturnsWhereTheMenuOpened) {
    for (const GameState from : {GameState::ROOM_LOBBY, GameState::SPECTATING}) {
        for (const int way : {0, 1, 2}) {
            Probe       probe;
            GameContext game = onMenu({"ann", "bob"}, false, from);
            if (way == 0) frame(game, probe, {Action::Back});
            if (way == 1) frame(game, probe, {}, click(6, 6));
            if (way == 2) frame(game, probe, {}, click(80, 80, true));
            EXPECT_EQ(game.flow.gameState, from) << static_cast<int>(from) << " way " << way;
            EXPECT_EQ(game.audioCues.square, SquareSfxId::CHANGE_SCREEN);
            EXPECT_EQ(game.roomScreen.menu.view, RoomMenuView::CARDS);
        }
    }
}

// ── The cards ───────────────────────────────────────────────────────────────────────────────────

// The lobby's heading and count line over two cards from y 52, 36 apart, each the connect screens' card in its box
// at x 4, and the presses: a member's `a profile  b back`, the host's `start menu  b back`.
TEST(RoomMenu, TheCardsAreTheApprovedPicture) {
    GameContext member = onMenu({"mario", "luigi", "peach"}, false);
    r::Layers   layers = screenOf(member);
    const auto  content = contentOf(layers);
    expectDrawn(content, centered("room", 16), "a member's heading");
    expectDrawn(content, centered("endless  3 of 8", 32), "the mode and count");
    expectDrawn(content,
                r::PlayerCard("room-menu-card-0", member.room.roster[0], SerialRole::MASTER, r::IconSheet{},
                              layout::menuCardLayout(52), kAtlas, kRamp),
                "the first card");
    expectDrawn(content,
                r::PlayerCard("room-menu-card-1", member.room.roster[1], SerialRole::SLAVE, r::IconSheet{},
                              layout::menuCardLayout(88), kAtlas, kRamp),
                "the second card");
    EXPECT_TRUE(drawnAt(content, "mario", 28, 56)) << "the name beside the picture";
    EXPECT_FALSE(find(content, "room-menu-card-2-face").has_value()) << "two cards at a time";
    expectDrawn(content, centered("a profile  b back", 132), "a member's presses");
    expectRegions(layers[1].regions,
                  r::BoxBorder("room-menu-card-0-box", 4, 52, 152, 32, 1, r::shadesOf(kAtlas, kRamp)[0]),
                  "the first card's box");
    expectRegions(layers[1].regions,
                  r::BoxBorder("room-menu-card-1-box", 4, 88, 152, 32, 1, r::shadesOf(kAtlas, kRamp)[0]),
                  "the second card's box");

    GameContext host = onMenu({"mario", "luigi"}, true);
    r::Layers   hostLayers  = screenOf(host);
    const auto  hostContent = contentOf(hostLayers);
    expectDrawn(hostContent, centered("hosting room", 16), "the host's heading");
    expectDrawn(hostContent, centered("start menu  b back", 132), "the host's presses");
}

// The cursor is the icon library's corners, two pixels outside the cursor's card, drawn while the blink is on.
TEST(RoomMenu, TheCursorIsTheCornersAroundACard) {
    GameContext game            = onMenu({"ann", "bob"}, false);
    game.roomScreen.menu.cursor = 1;
    const r::Layers on          = screenOf(game, true);
    expectRegions(on[1].regions,
                  r::SelectionCorners("room-menu-cursor", 2, 86, 156, 36, r::shadesOf(kAtlas, kRamp)[0]),
                  "the corners around the second card");
    const r::Layers off = screenOf(game, false);
    EXPECT_FALSE(hasRegion(off[1].regions, "room-menu-cursor-tl")) << "blink off";
    for (const retropp::Region& region : off[1].regions) {
        EXPECT_FALSE(region.key.value.starts_with("room-menu-cursor")) << region.key.value;
    }
}

// The standing winner's card carries the arrow at x 0, level with its score row.
TEST(RoomMenu, TheStandingWinnersCardIsMarked) {
    GameContext game   = onMenu({"ann", "bob"}, false);
    game.room.standing = 0;
    r::Layers layers   = screenOf(game);
    expectDrawn(contentOf(layers),
                r::Arrow("room-menu-standing", 0, 64, r::ArrowDirection::RIGHT, layout::kRoomArrowZ, kAtlas, kRamp),
                "the mark");
    game.room.standing.reset();
    r::Layers none = screenOf(game);
    EXPECT_FALSE(find(contentOf(none), "room-menu-standing").has_value());
}

// Up and Down move the cursor a card with TINK, the cards following so its card is shown, and stop at either end
// saying nothing. The arrows show where more lie: down at (76, 124), up at (76, 44).
TEST(RoomMenu, UpAndDownMoveTheCursorAndTheCardsFollow) {
    Probe       probe;
    GameContext game = onMenu({"a", "b", "c", "d", "e"}, false);
    frame(game, probe, {Action::MenuUp});
    EXPECT_EQ(game.roomScreen.menu.cursor, 0);
    EXPECT_EQ(game.audioCues.square, SquareSfxId::NONE) << "an end stop";
    frame(game, probe, {Action::MenuDown});
    EXPECT_EQ(game.roomScreen.menu.cursor, 1);
    EXPECT_EQ(game.roomScreen.menu.first, 0) << "the second card is shown already";
    EXPECT_EQ(game.audioCues.square, SquareSfxId::TINK);
    {
        r::Layers layers = screenOf(game);
        expectDrawn(contentOf(layers),
                    r::Arrow("room-menu-down", 76, 124, r::ArrowDirection::DOWN, layout::kRoomArrowZ, kAtlas, kRamp),
                    "more below");
        EXPECT_FALSE(find(contentOf(layers), "room-menu-up").has_value());
    }
    frame(game, probe, {Action::MenuDown});
    EXPECT_EQ(game.roomScreen.menu.cursor, 2);
    EXPECT_EQ(game.roomScreen.menu.first, 1) << "the cards follow";
    {
        r::Layers layers = screenOf(game);
        EXPECT_TRUE(find(contentOf(layers), "room-menu-up").has_value()) << "one seat above";
        EXPECT_TRUE(find(contentOf(layers), "room-menu-down").has_value());
    }
    frame(game, probe, {Action::MenuDown});
    EXPECT_EQ(game.roomScreen.menu.first, 2);
    {
        r::Layers layers = screenOf(game);
        EXPECT_TRUE(find(contentOf(layers), "room-menu-down").has_value()) << "one seat below";
    }
    frame(game, probe, {Action::MenuUp});
    frame(game, probe, {Action::MenuDown});
    frame(game, probe, {Action::MenuDown});
    EXPECT_EQ(game.roomScreen.menu.cursor, 4);
    EXPECT_EQ(game.roomScreen.menu.first, 3);
    frame(game, probe, {Action::MenuDown});
    EXPECT_EQ(game.roomScreen.menu.cursor, 4) << "the end";
    EXPECT_EQ(game.audioCues.square, SquareSfxId::NONE);
    {
        r::Layers layers = screenOf(game);
        expectDrawn(contentOf(layers),
                    r::Arrow("room-menu-up", 76, 44, r::ArrowDirection::UP, layout::kRoomArrowZ, kAtlas, kRamp),
                    "more above");
        EXPECT_FALSE(find(contentOf(layers), "room-menu-down").has_value());
        EXPECT_TRUE(drawnAt(contentOf(layers), "d", 28, 56)) << "the fourth seat first";
    }
    frame(game, probe, {Action::MenuUp});
    frame(game, probe, {Action::MenuUp});
    EXPECT_EQ(game.roomScreen.menu.cursor, 2);
    EXPECT_EQ(game.roomScreen.menu.first, 2) << "the cards follow up";
}

// The mouse moving onto a card puts the cursor on it; a click on a scroll arrow moves the cards a card.
TEST(RoomMenu, TheMouseOnTheCards) {
    Probe       probe;
    GameContext game = onMenu({"a", "b", "c", "d"}, false);
    frame(game, probe, {}, moveTo(80, 100));
    EXPECT_EQ(game.roomScreen.menu.cursor, 1);
    EXPECT_EQ(game.flow.gameState, GameState::ROOM_MENU) << "moving takes nothing";
    frame(game, probe, {}, click(78, 126));
    EXPECT_EQ(game.roomScreen.menu.first, 1) << "the down arrow";
    EXPECT_EQ(game.roomScreen.menu.cursor, 1) << "still shown";
    frame(game, probe, {}, click(78, 126));
    EXPECT_EQ(game.roomScreen.menu.first, 2);
    EXPECT_EQ(game.roomScreen.menu.cursor, 2) << "kept on a shown card";
    frame(game, probe, {}, click(78, 126));
    EXPECT_EQ(game.roomScreen.menu.first, 2) << "the end";
    frame(game, probe, {}, click(78, 46));
    EXPECT_EQ(game.roomScreen.menu.first, 1) << "the up arrow";
}

// A on a member's menu, or a click on a card, opens that player's profile.
TEST(RoomMenu, AMemberOpensAPlayersProfile) {
    Probe       probe;
    GameContext game = onMenu({"ann", "bob", "cid"}, false);
    frame(game, probe, {Action::MenuDown});
    frame(game, probe, {Action::Confirm});
    EXPECT_EQ(game.flow.gameState, GameState::PROFILE);
    EXPECT_EQ(game.profileScreen.viewingSeat, std::optional<std::uint8_t>{1});
    EXPECT_EQ(game.roomScreen.menu.cursor, 1) << "kept for the way back";

    GameContext clicked = onMenu({"ann", "bob", "cid"}, false);
    frame(clicked, probe, {}, click(80, 60));
    EXPECT_EQ(clicked.flow.gameState, GameState::PROFILE);
    EXPECT_EQ(clicked.profileScreen.viewingSeat, std::optional<std::uint8_t>{0});
}

// A member's Start does nothing.
TEST(RoomMenu, AMembersStartDoesNothing) {
    Probe       probe;
    GameContext game = onMenu({"ann", "bob"}, false);
    frame(game, probe, {Action::Start});
    EXPECT_EQ(game.flow.gameState, GameState::ROOM_MENU);
    EXPECT_EQ(game.roomScreen.menu.view, RoomMenuView::CARDS);
    EXPECT_EQ(probe.starts, 0);
}

// ── The host's card menu ────────────────────────────────────────────────────────────────────────

// The host's A on a card opens its menu: the card at y 32, `view profile` at (24, 76) and `remove player` at
// (24, 92), the cursor before the first, and `b back`.
TEST(RoomMenu, TheHostsAOpensTheCardMenu) {
    Probe       probe;
    GameContext game = onMenu({"host", "luigi"}, true);
    frame(game, probe, {Action::MenuDown});
    frame(game, probe, {Action::Confirm});
    EXPECT_EQ(game.flow.gameState, GameState::ROOM_MENU);
    EXPECT_EQ(game.roomScreen.menu.view, RoomMenuView::CARD_MENU);
    EXPECT_EQ(game.roomScreen.menu.cardRow, RoomCardMenuRow::VIEW_PROFILE);
    EXPECT_EQ(game.audioCues.square, SquareSfxId::CHANGE_SCREEN);

    r::Layers  layers  = screenOf(game);
    const auto content = contentOf(layers);
    expectDrawn(content, centered("hosting room", 16), "the heading");
    expectDrawn(content,
                r::PlayerCard("room-menu-card", game.room.roster[1], SerialRole::SLAVE, r::IconSheet{},
                              layout::menuCardLayout(32), kAtlas, kRamp),
                "the card");
    EXPECT_TRUE(drawnAt(content, "view profile", 24, 76));
    EXPECT_TRUE(drawnAt(content, "remove player", 24, 92));
    EXPECT_TRUE(drawnAt(content, "-", 8, 76)) << "the cursor before the first row";
    expectDrawn(content, centered("b back", 132), "the presses");
    expectRegions(layers[1].regions,
                  r::BoxBorder("room-menu-card", 4, 32, 152, 32, 1, r::shadesOf(kAtlas, kRamp)[0]), "the box");

    frame(game, probe, {Action::MenuDown});
    EXPECT_EQ(game.roomScreen.menu.cardRow, RoomCardMenuRow::REMOVE_PLAYER);
    EXPECT_EQ(game.audioCues.square, SquareSfxId::TINK);
    frame(game, probe, {Action::MenuDown});
    EXPECT_EQ(game.audioCues.square, SquareSfxId::NONE) << "an end stop";
    r::Layers moved = screenOf(game);
    EXPECT_TRUE(drawnAt(contentOf(moved), "-", 8, 92));

    frame(game, probe, {Action::Back});
    EXPECT_EQ(game.roomScreen.menu.view, RoomMenuView::CARDS) << "B back to the cards";
    EXPECT_EQ(game.flow.gameState, GameState::ROOM_MENU);
    EXPECT_EQ(game.roomScreen.menu.cursor, 1);
}

// The host's own card offers `view profile` alone.
TEST(RoomMenu, TheHostsOwnCardOffersViewProfileAlone) {
    Probe       probe;
    GameContext game  = onMenu({"host", "luigi"}, true);
    game.room.ownSeat = 0;
    frame(game, probe, {Action::Confirm});
    ASSERT_EQ(game.roomScreen.menu.view, RoomMenuView::CARD_MENU);
    frame(game, probe, {Action::MenuDown});
    EXPECT_EQ(game.roomScreen.menu.cardRow, RoomCardMenuRow::VIEW_PROFILE);
    EXPECT_EQ(game.audioCues.square, SquareSfxId::NONE);
    r::Layers layers = screenOf(game);
    EXPECT_TRUE(drawnAt(contentOf(layers), "view profile", 24, 76));
    EXPECT_FALSE(drawnAt(contentOf(layers), "remove player", 24, 92));
    frame(game, probe, {}, click(60, 94));
    EXPECT_EQ(game.roomScreen.menu.view, RoomMenuView::CARD_MENU) << "nothing there to click";
    EXPECT_FALSE(game.roomScreen.asking);
}

// `view profile` opens that player's profile.
TEST(RoomMenu, ViewProfileOpensThePlayersProfile) {
    Probe       probe;
    GameContext game = onMenu({"host", "luigi"}, true);
    frame(game, probe, {Action::MenuDown});
    frame(game, probe, {Action::Confirm});
    frame(game, probe, {Action::Confirm});
    EXPECT_EQ(game.flow.gameState, GameState::PROFILE);
    EXPECT_EQ(game.profileScreen.viewingSeat, std::optional<std::uint8_t>{1});
}

// `remove player` asks first, under the heading: `remove <name>` / `from the room?`. "Yes" removes that seat and
// returns to the cards; "no" returns to the card menu as it was.
TEST(RoomMenu, RemovingAPlayerAsksFirst) {
    Probe       probe;
    GameContext game = onMenu({"host", "luigi", "peach"}, true);
    frame(game, probe, {Action::MenuDown});
    frame(game, probe, {Action::Confirm});
    frame(game, probe, {Action::MenuDown});
    frame(game, probe, {Action::Confirm});
    ASSERT_TRUE(game.roomScreen.asking);
    EXPECT_EQ(game.roomScreen.menu.ask, RoomMenuAsk::REMOVE);
    {
        r::Layers  layers   = screenOf(game);
        const auto want     = r::YesNoQuestion("expected", "hosting room", "remove luigi", "from the room?",
                                               false, true, kAtlas, kRamp);
        const auto got      = std::get<retropp::SpriteContent>(layers[1].content).sprites;
        const auto expected = std::get<retropp::SpriteContent>(want.content).sprites;
        ASSERT_EQ(got.size(), expected.size());
        for (std::size_t i = 0; i < got.size(); ++i) {
            EXPECT_EQ(got[i].key.value, expected[i].key.value);
            EXPECT_EQ(got[i].x, expected[i].x);
            EXPECT_EQ(got[i].y, expected[i].y);
            EXPECT_EQ(got[i].tile, expected[i].tile);
        }
    }
    frame(game, probe, {Action::Confirm});  // "no"
    EXPECT_FALSE(game.roomScreen.asking);
    EXPECT_TRUE(probe.removed.empty());
    EXPECT_EQ(game.roomScreen.menu.view, RoomMenuView::CARD_MENU);
    EXPECT_EQ(game.roomScreen.menu.cardRow, RoomCardMenuRow::REMOVE_PLAYER);

    frame(game, probe, {Action::Confirm});
    frame(game, probe, {Action::MenuRight});
    frame(game, probe, {Action::Confirm});  // "yes"
    EXPECT_EQ(probe.removed, std::vector<int>{1});
    EXPECT_FALSE(game.roomScreen.asking);
    EXPECT_EQ(game.roomScreen.menu.view, RoomMenuView::CARDS);
    EXPECT_EQ(game.flow.gameState, GameState::ROOM_MENU);
}

// The card menu takes the mouse: moving onto a row puts the cursor there, and a click on one takes it.
TEST(RoomMenu, TheCardMenuTakesTheMouse) {
    Probe       probe;
    GameContext game = onMenu({"host", "luigi"}, true);
    frame(game, probe, {}, click(80, 100));
    ASSERT_EQ(game.roomScreen.menu.view, RoomMenuView::CARD_MENU) << "a click on the second card";
    EXPECT_EQ(game.roomScreen.menu.cursor, 1);
    frame(game, probe, {}, moveTo(60, 93));
    EXPECT_EQ(game.roomScreen.menu.cardRow, RoomCardMenuRow::REMOVE_PLAYER);
    frame(game, probe, {}, click(60, 77));
    EXPECT_EQ(game.flow.gameState, GameState::PROFILE) << "view profile";
}

// ── The host's menu ─────────────────────────────────────────────────────────────────────────────

// The host's Start on the cards opens its menu. In an Endless room with a standing winner, or with a match being
// played: `end game` at (24, 72) and `close room` at (24, 88), the cursor on the first. Otherwise `close room`
// alone at 72.
TEST(RoomMenu, TheHostsMenuOffersEndGameWhileTheRoomCanEnd) {
    Probe       probe;
    GameContext game   = onMenu({"host", "luigi"}, true);
    game.room.standing = 0;
    frame(game, probe, {Action::Start});
    EXPECT_EQ(game.roomScreen.menu.view, RoomMenuView::HOST_MENU);
    EXPECT_EQ(game.roomScreen.menu.hostRow, RoomHostMenuRow::END_GAME);
    EXPECT_EQ(game.audioCues.square, SquareSfxId::CHANGE_SCREEN);
    {
        r::Layers  layers  = screenOf(game);
        const auto content = contentOf(layers);
        EXPECT_TRUE(drawnAt(content, "end game", 24, 72));
        EXPECT_TRUE(drawnAt(content, "close room", 24, 88));
        EXPECT_TRUE(drawnAt(content, "-", 8, 72));
        expectDrawn(content, centered("b back", 132), "the presses");
    }
    frame(game, probe, {Action::MenuDown});
    EXPECT_EQ(game.roomScreen.menu.hostRow, RoomHostMenuRow::CLOSE_ROOM);

    // During a match it is offered too, with or without a standing winner: it marks the match the room's last.
    for (const bool standing : {true, false}) {
        GameContext playing       = onMenu({"host", "luigi"}, true);
        playing.room.matchPlaying = true;
        if (!standing) playing.room.standing.reset();
        frame(playing, probe, {Action::Start});
        EXPECT_EQ(playing.roomScreen.menu.hostRow, RoomHostMenuRow::END_GAME) << standing;
        const r::Layers layers = screenOf(playing);
        EXPECT_TRUE(drawnAt(contentOf(layers), "end game", 24, 72)) << standing;
    }

    for (const int otherwise : {0, 1}) {
        GameContext other   = onMenu({"host", "luigi"}, true);
        other.room.standing = 0;
        if (otherwise == 0) other.room.kind = RoomKind::SERIES;
        if (otherwise == 1) other.room.standing.reset();
        frame(other, probe, {Action::Start});
        EXPECT_EQ(other.roomScreen.menu.hostRow, RoomHostMenuRow::CLOSE_ROOM) << otherwise;
        r::Layers  layers  = screenOf(other);
        const auto content = contentOf(layers);
        EXPECT_TRUE(drawnAt(content, "close room", 24, 72)) << otherwise;
        EXPECT_FALSE(drawnAt(content, "end game", 24, 72)) << otherwise;
        frame(other, probe, {Action::MenuUp});
        EXPECT_EQ(other.roomScreen.menu.hostRow, RoomHostMenuRow::CLOSE_ROOM) << "one row";
        EXPECT_EQ(other.audioCues.square, SquareSfxId::NONE);
    }
}

// `end game` asks `end the game?` / `<standing winner> has won` - the standing winner's name, wherever the cards'
// cursor is; "yes" ends the game.
TEST(RoomMenu, EndingTheGameAsksFirst) {
    Probe       probe;
    GameContext game   = onMenu({"mario", "luigi"}, true);
    game.room.standing = 1;
    frame(game, probe, {Action::Start});
    frame(game, probe, {Action::Confirm});
    ASSERT_TRUE(game.roomScreen.asking);
    EXPECT_EQ(game.roomScreen.menu.ask, RoomMenuAsk::END);
    {
        r::Layers  layers = screenOf(game);
        const auto want   = r::YesNoQuestion("expected", "hosting room", "end the game?", "luigi has won",
                                             false, true, kAtlas, kRamp);
        const auto got      = std::get<retropp::SpriteContent>(layers[1].content).sprites;
        const auto expected = std::get<retropp::SpriteContent>(want.content).sprites;
        ASSERT_EQ(got.size(), expected.size());
        for (std::size_t i = 0; i < got.size(); ++i) {
            EXPECT_EQ(got[i].key.value, expected[i].key.value);
            EXPECT_EQ(got[i].tile, expected[i].tile);
        }
    }
    frame(game, probe, {Action::Back});  // "no"
    EXPECT_EQ(probe.ends, 0);
    EXPECT_EQ(game.roomScreen.menu.view, RoomMenuView::HOST_MENU);

    frame(game, probe, {Action::Confirm});
    frame(game, probe, {Action::MenuRight});
    frame(game, probe, {Action::Confirm});
    EXPECT_EQ(probe.ends, 1);
    EXPECT_FALSE(game.roomScreen.asking);

    // The room ends, and the menu takes the copy on to the choice screen.
    game.room.phase  = RoomPhase::OVER;
    game.room.winner = 0;
    frame(game, probe);
    EXPECT_EQ(game.flow.gameState, GameState::ROOM_CHOICE);
}

// `close room` asks the lobby's question, and "yes" closes the room as the lobby's does.
TEST(RoomMenu, ClosingTheRoomAsksFirst) {
    Probe       probe;
    GameContext game = onMenu({"host", "luigi"}, true);
    frame(game, probe, {Action::Start});
    frame(game, probe, {Action::Confirm});
    ASSERT_TRUE(game.roomScreen.asking);
    EXPECT_EQ(game.roomScreen.menu.ask, RoomMenuAsk::CLOSE);
    frame(game, probe, {Action::MenuRight});
    frame(game, probe, {Action::Confirm});
    EXPECT_EQ(probe.stoppedHosting, 1);
    EXPECT_FALSE(game.room.inRoom) << "the room forgotten";
    EXPECT_EQ(game.flow.gameState, GameState::GAME_RULES);
}

// B, the back arrow and the right button on the host's menu return to the cards.
TEST(RoomMenu, BackFromTheHostsMenuReturnsToTheCards) {
    for (const int way : {0, 1, 2}) {
        Probe       probe;
        GameContext game = onMenu({"host", "luigi"}, true);
        frame(game, probe, {Action::Start});
        if (way == 0) frame(game, probe, {Action::Back});
        if (way == 1) frame(game, probe, {}, click(6, 6));
        if (way == 2) frame(game, probe, {}, click(80, 80, true));
        EXPECT_EQ(game.roomScreen.menu.view, RoomMenuView::CARDS) << way;
        EXPECT_EQ(game.flow.gameState, GameState::ROOM_MENU) << way;
    }
}

// The host's menu takes the mouse.
TEST(RoomMenu, TheHostsMenuTakesTheMouse) {
    Probe       probe;
    GameContext game   = onMenu({"host", "luigi"}, true);
    game.room.standing = 0;
    frame(game, probe, {Action::Start});
    frame(game, probe, {}, moveTo(60, 89));
    EXPECT_EQ(game.roomScreen.menu.hostRow, RoomHostMenuRow::CLOSE_ROOM);
    frame(game, probe, {}, click(60, 73));
    EXPECT_TRUE(game.roomScreen.asking);
    EXPECT_EQ(game.roomScreen.menu.ask, RoomMenuAsk::END);
}

// ── The room around the menu ────────────────────────────────────────────────────────────────────

// A match the host starts that names this copy is taken up from the menu: the master clocks the handshake.
TEST(RoomMenu, AMatchThatNamesThisCopyIsTakenUp) {
    Probe       probe;
    GameContext game     = onMenu({"ann", "bob"}, false);
    game.room.matchStart = kirpich::RoomMatchStart{.opponentSeat = 1, .clocks = true};
    frame(game, probe);
    EXPECT_EQ(game.link.outgoing.size(), 1u) << "clocked";
    EXPECT_EQ(game.flow.gameState, GameState::ROOM_MENU);
}

// Opened from the lobby, the menu gives way to the watched match once its round reaches this copy; opened from
// the watched match, it stays up over it.
TEST(RoomMenu, TheMenuFollowsTheWatchedMatchAsTheLobbyDoes) {
    for (const GameState from : {GameState::ROOM_LOBBY, GameState::SPECTATING}) {
        Probe       probe;
        GameContext game                         = onMenu({"ann", "bob", "cid"}, false, from);
        game.room.ownSeat                        = 2;
        game.room.watching                       = true;
        game.room.watched.screen.roundOnScreen   = true;
        frame(game, probe);
        EXPECT_EQ(game.flow.gameState, from == GameState::ROOM_LOBBY ? GameState::SPECTATING : GameState::ROOM_MENU)
            << static_cast<int>(from);
    }
}

// A match's end brings the menu to the end-of-match screen; a room that has stopped playing, to its end.
TEST(RoomMenu, TheMatchsEndAndTheRoomsEndTakeTheMenuOn) {
    Probe       probe;
    GameContext game    = onMenu({"ann", "bob", "cid"}, false, GameState::SPECTATING);
    game.room.ownSeat   = 2;
    game.room.lastMatch = kirpich::MatchEnd{.winner = 0, .loser = 1, .next = 2};
    frame(game, probe);
    EXPECT_EQ(game.flow.gameState, GameState::ROOM_RESULT);

    GameContext over  = onMenu({"ann", "bob"}, false);
    over.room.phase   = RoomPhase::OVER;
    over.room.winner  = 0;
    frame(over, probe);
    EXPECT_EQ(over.flow.gameState, GameState::ROOM_CHOICE);
}

// The host's approval is raised over the menu, between matches.
TEST(RoomMenu, TheHostsApprovalIsRaisedOverTheMenu) {
    Probe       probe;
    GameContext game              = onMenu({"host", "luigi"}, true);
    game.connect.joinerKnocking   = true;
    frame(game, probe);
    EXPECT_EQ(game.flow.gameState, GameState::HOST_APPROVAL);
    EXPECT_EQ(game.connect.approvalReturn, GameState::ROOM_MENU);
}

// A seat that leaves takes the cursor with it to the last seat held, and the card menu for it gives way to the
// cards.
TEST(RoomMenu, TheCursorStaysOnASeatTheRoomHolds) {
    Probe       probe;
    GameContext game = onMenu({"host", "luigi", "peach"}, true);
    frame(game, probe, {Action::MenuDown});
    frame(game, probe, {Action::MenuDown});
    frame(game, probe, {Action::Confirm});
    ASSERT_EQ(game.roomScreen.menu.view, RoomMenuView::CARD_MENU);
    game.room.roster.pop_back();
    frame(game, probe);
    EXPECT_EQ(game.roomScreen.menu.cursor, 1);
    EXPECT_EQ(game.roomScreen.menu.first, 0);
    EXPECT_EQ(game.roomScreen.menu.view, RoomMenuView::CARDS);
}

// A player leaving moves every seat behind theirs up, so a seat no longer names whom it named: the question about
// removing a player gives way to the cards and removes nobody, and so does the card menu.
TEST(RoomMenu, ADepartureClosesWhatNamesASeat) {
    Probe       probe;
    GameContext game = onMenu({"host", "luigi", "peach"}, true);
    frame(game, probe, {Action::MenuDown});
    frame(game, probe, {Action::MenuDown});
    frame(game, probe, {Action::Confirm});
    frame(game, probe, {Action::MenuDown});
    frame(game, probe, {Action::Confirm});
    ASSERT_TRUE(game.roomScreen.asking);
    game.room.roster.erase(game.room.roster.begin() + 1);  // luigi leaves; peach moves up to seat 1
    frame(game, probe, {Action::MenuRight});
    EXPECT_FALSE(game.roomScreen.asking);
    EXPECT_EQ(game.roomScreen.menu.view, RoomMenuView::CARDS);
    frame(game, probe, {Action::Confirm});
    EXPECT_TRUE(probe.removed.empty()) << "nobody removed";

    GameContext cardMenu = onMenu({"host", "luigi", "peach"}, true);
    frame(cardMenu, probe, {Action::MenuDown});
    frame(cardMenu, probe, {Action::Confirm});
    ASSERT_EQ(cardMenu.roomScreen.menu.view, RoomMenuView::CARD_MENU);
    cardMenu.room.roster.erase(cardMenu.room.roster.begin() + 2);  // a seat behind leaves
    frame(cardMenu, probe);
    EXPECT_EQ(cardMenu.roomScreen.menu.view, RoomMenuView::CARDS);

    GameContext joined = onMenu({"host", "luigi"}, true);
    frame(joined, probe, {Action::MenuDown});
    frame(joined, probe, {Action::Confirm});
    joined.room.roster.push_back(named("peach"));  // a player seated at the back moves nobody
    frame(joined, probe);
    EXPECT_EQ(joined.roomScreen.menu.view, RoomMenuView::CARD_MENU);
}

// The host's copy announces the room from the menu, as its lobby does.
TEST(RoomMenu, TheHostAnnouncesTheRoomFromTheMenu) {
    Probe       probe;
    GameContext game = onMenu({"host", "luigi"}, true);
    frame(game, probe);
    EXPECT_EQ(probe.announced, 1);
}

// The menu's places: the cards' boxes and the rows are found where they are drawn, and nowhere else.
TEST(RoomMenu, ThePlacesAreTheApprovedPictures) {
    EXPECT_EQ(layout::menuCardY(0), 52);
    EXPECT_EQ(layout::menuCardY(1), 88);
    EXPECT_EQ(layout::menuCardAt(80, 60), std::optional<int>{0});
    EXPECT_EQ(layout::menuCardAt(80, 100), std::optional<int>{1});
    EXPECT_FALSE(layout::menuCardAt(80, 40).has_value());
    EXPECT_EQ(layout::menuScrollArrowAt(78, 126), std::optional<bool>{true});
    EXPECT_EQ(layout::menuScrollArrowAt(78, 46), std::optional<bool>{false});
    EXPECT_EQ(layout::menuRowY(layout::kCardMenuFirstRowY, 1), 92);
    EXPECT_EQ(layout::menuRowY(layout::kHostMenuFirstRowY, 1), 88);
}

// ── Over the host's paused round ─────────────────────────────────────────────────────────────────

namespace {

// The host's menu over its own paused round, in a room of `kind` with a match being played.
GameContext overHostsRound(RoomKind kind = RoomKind::ENDLESS) {
    GameContext game        = onMenu({"host", "luigi", "toad"}, true, GameState::TWO_PLAYER_GAME);
    game.flow.paused        = true;
    game.room.kind          = kind;
    game.room.matchPlaying  = true;
    return game;
}

}  // namespace

// The round's exchange owns the staged byte, so the menu over it stages nothing, and the host does not announce
// the room from it, as it does not from the round. The same menu from the lobby does both.
TEST(RoomMenu, OverTheHostsRoundTheMenuLeavesTheLinkAlone) {
    Probe       probe;
    GameContext game = overHostsRound();
    constexpr std::uint8_t kRoundByte = 0x42;  // neither role's code
    static_assert(kRoundByte != static_cast<std::uint8_t>(SerialRole::SLAVE));
    game.link.staged = kRoundByte;
    for (std::uint32_t i = 0; i <= sys::kAnnounceEveryTicks; ++i) frame(game, probe);
    EXPECT_EQ(game.link.staged, kRoundByte);
    EXPECT_EQ(probe.announced, 0);

    Probe       lobbyProbe;
    GameContext lobby = onMenu({"host", "luigi"}, true);
    lobby.link.staged = kRoundByte;
    for (std::uint32_t i = 0; i <= sys::kAnnounceEveryTicks; ++i) frame(lobby, lobbyProbe);
    EXPECT_EQ(lobby.link.staged, static_cast<std::uint8_t>(SerialRole::SLAVE));
    EXPECT_GT(lobbyProbe.announced, 0);
}

// B on the cards goes back to the round, still paused, with the screen-change cue.
TEST(RoomMenu, OverTheHostsRoundBReturnsToThePausedRound) {
    Probe       probe;
    GameContext game = overHostsRound();
    frame(game, probe, {Action::Back});
    EXPECT_EQ(game.flow.gameState, GameState::TWO_PLAYER_GAME);
    EXPECT_TRUE(game.flow.paused);
    EXPECT_EQ(game.audioCues.square, SquareSfxId::CHANGE_SCREEN);
}

// Every card's menu offers `view profile` alone, the host's own and the others'; Down stays on it. The same card
// from the lobby offers `remove player` too.
TEST(RoomMenu, OverTheHostsRoundEveryCardOffersViewProfileAlone) {
    Probe probe;
    for (int seat = 0; seat < 3; ++seat) {
        GameContext game = overHostsRound();
        for (int i = 0; i < seat; ++i) frame(game, probe, {Action::MenuDown});
        frame(game, probe, {Action::Confirm});
        ASSERT_EQ(game.roomScreen.menu.view, RoomMenuView::CARD_MENU) << seat;
        frame(game, probe, {Action::MenuDown});
        EXPECT_EQ(game.roomScreen.menu.cardRow, RoomCardMenuRow::VIEW_PROFILE) << seat;
        const r::Layers layers  = screenOf(game);
        const auto      content = contentOf(layers);
        EXPECT_TRUE(drawnAt(content, "view profile", 24, layout::menuRowY(layout::kCardMenuFirstRowY, 0))) << seat;
        EXPECT_FALSE(drawnAt(content, "remove player", 24, layout::menuRowY(layout::kCardMenuFirstRowY, 1))) << seat;
    }

    GameContext lobby = onMenu({"host", "luigi", "toad"}, true);
    frame(lobby, probe, {Action::MenuDown});
    frame(lobby, probe, {Action::Confirm});
    const r::Layers layers = screenOf(lobby);
    EXPECT_TRUE(drawnAt(contentOf(layers), "remove player", 24, layout::menuRowY(layout::kCardMenuFirstRowY, 1)));
}

// In an Endless room the host's menu over its round offers `end game` alone - no `close room` - and the cards'
// presses name Start. In a Series or a Knockout it offers nothing: Start does nothing and the presses are B's alone.
TEST(RoomMenu, OverTheHostsRoundTheHostsMenuOffersEndGameAlone) {
    Probe       probe;
    GameContext endless = overHostsRound();
    {
        const r::Layers layers = screenOf(endless);
        expectDrawn(contentOf(layers), centered("start menu  b back", 132), "the host's presses");
    }
    frame(endless, probe, {Action::Start});
    ASSERT_EQ(endless.roomScreen.menu.view, RoomMenuView::HOST_MENU);
    EXPECT_EQ(endless.roomScreen.menu.hostRow, RoomHostMenuRow::END_GAME);
    frame(endless, probe, {Action::MenuDown});
    EXPECT_EQ(endless.roomScreen.menu.hostRow, RoomHostMenuRow::END_GAME) << "one row";
    EXPECT_EQ(endless.audioCues.square, SquareSfxId::NONE);
    {
        const r::Layers layers  = screenOf(endless);
        const auto      content = contentOf(layers);
        EXPECT_TRUE(drawnAt(content, "end game", 24, 72));
        EXPECT_FALSE(drawnAt(content, "close room", 24, 88));
        EXPECT_FALSE(drawnAt(content, "close room", 24, 72));
    }

    for (const RoomKind kind : {RoomKind::SERIES, RoomKind::KNOCKOUT}) {
        GameContext game = overHostsRound(kind);
        frame(game, probe, {Action::Start});
        EXPECT_EQ(game.roomScreen.menu.view, RoomMenuView::CARDS) << static_cast<int>(kind);
        EXPECT_EQ(game.audioCues.square, SquareSfxId::NONE) << static_cast<int>(kind);
        const r::Layers layers  = screenOf(game);
        const auto      content = contentOf(layers);
        expectDrawn(content, centered("b back", 132), "B alone");
        EXPECT_FALSE(drawnAt(content, "start menu  b back", layout::centeredX("start menu  b back"), 132));
    }
}

// A on a card's `view profile` opens that player's profile over the round, which is still the menu's to come back
// to.
TEST(RoomMenu, OverTheHostsRoundAProfileOpensOverTheRound) {
    Probe       probe;
    GameContext game = overHostsRound();
    frame(game, probe, {Action::MenuDown});
    frame(game, probe, {Action::Confirm});
    frame(game, probe, {Action::Confirm});
    ASSERT_EQ(game.flow.gameState, GameState::PROFILE);
    EXPECT_EQ(game.profileScreen.viewingSeat, std::optional<std::uint8_t>{1});
    EXPECT_TRUE(sys::roomMenuOverTwoPlayerRound(game));
}

// During an Endless match `end game` asks `end the game` / `after this match?`; "yes" marks the match the room's
// last, ending nothing yet, and the menu returns to the cards.
TEST(RoomMenu, EndGameDuringAMatchMarksItTheLast) {
    for (const GameState from : {GameState::TWO_PLAYER_GAME, GameState::SPECTATING, GameState::ROOM_LOBBY}) {
        Probe       probe;
        GameContext game       = onMenu({"host", "luigi", "toad"}, true, from);
        game.flow.paused       = from == GameState::TWO_PLAYER_GAME;
        game.room.matchPlaying = true;
        frame(game, probe, {Action::Start});
        frame(game, probe, {Action::Confirm});
        ASSERT_TRUE(game.roomScreen.asking) << static_cast<int>(from);
        EXPECT_EQ(game.roomScreen.menu.ask, RoomMenuAsk::END);
        {
            const r::Layers layers = screenOf(game);
            const auto      want   = r::YesNoQuestion("expected", "hosting room", "end the game", "after this match?",
                                                      false, true, kAtlas, kRamp);
            const auto got      = std::get<retropp::SpriteContent>(layers[1].content).sprites;
            const auto expected = std::get<retropp::SpriteContent>(want.content).sprites;
            ASSERT_EQ(got.size(), expected.size()) << static_cast<int>(from);
            for (std::size_t i = 0; i < got.size(); ++i) {
                EXPECT_EQ(got[i].key.value, expected[i].key.value);
                EXPECT_EQ(got[i].tile, expected[i].tile);
            }
        }
        frame(game, probe, {Action::MenuRight});
        frame(game, probe, {Action::Confirm});
        EXPECT_EQ(probe.marks, (std::vector<bool>{true})) << static_cast<int>(from);
        EXPECT_EQ(probe.ends, 0);
        EXPECT_FALSE(game.roomScreen.asking);
        EXPECT_EQ(game.roomScreen.menu.view, RoomMenuView::CARDS);
    }
}

// Marked, the host's first row reads `cancel end game`; A on it takes the mark back at once - no question - and the
// menu stays where it is, the cursor on the row.
TEST(RoomMenu, CancelEndGameTakesTheMarkBack) {
    Probe       probe;
    GameContext game       = onMenu({"host", "luigi"}, true, GameState::TWO_PLAYER_GAME);
    game.flow.paused       = true;
    game.room.matchPlaying = true;
    game.room.lastGame     = true;
    frame(game, probe, {Action::Start});
    ASSERT_EQ(game.roomScreen.menu.view, RoomMenuView::HOST_MENU);
    {
        const r::Layers layers  = screenOf(game);
        const auto      content = contentOf(layers);
        EXPECT_TRUE(drawnAt(content, "cancel end game", 24, 72));
        EXPECT_FALSE(drawnAt(content, "end game", 24, 72));
    }
    frame(game, probe, {Action::Confirm});
    EXPECT_EQ(probe.marks, (std::vector<bool>{false}));
    EXPECT_FALSE(game.roomScreen.asking) << "no question";
    EXPECT_EQ(game.roomScreen.menu.view, RoomMenuView::HOST_MENU);
    EXPECT_EQ(game.roomScreen.menu.hostRow, RoomHostMenuRow::END_GAME);

    game.room.lastGame = false;  // as the transport leaves it
    const r::Layers layers = screenOf(game);
    EXPECT_TRUE(drawnAt(contentOf(layers), "end game", 24, 72)) << "the row reads end game again";

    // A click on the row acts as A.
    Probe       clicked;
    GameContext mouse       = onMenu({"host", "luigi"}, true, GameState::TWO_PLAYER_GAME);
    mouse.room.matchPlaying = true;
    mouse.room.lastGame     = true;
    frame(mouse, clicked, {Action::Start});
    frame(mouse, clicked, {}, click(40, 72 + 2));
    EXPECT_EQ(clicked.marks, (std::vector<bool>{false}));
}
