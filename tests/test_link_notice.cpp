// The other copy leaving the link: what peerLeft does where this copy is, the notice's presses, the
// handshake left alone while the notice is up, and the notice's screen with its warning icon. And the room's
// host removing this copy's player: what removedByHost does, and the removed notice's presses and screen.

#include <gtest/gtest.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <array>
#include <span>
#include <string_view>
#include <utility>
#include <variant>

#include <kirpich/action.h>
#include <kirpich/game_state.h>
#include <kirpich/serial_role.h>
#include <kirpich/serial_state.h>

#include "render/components/glyphs.h"
#include "render/components/warning_icon.h"
#include "render/components/warning_notice.h"
#include "render/glyph_extras.h"
#include "render/screens/link_notice/layout.h"
#include "render/screens/link_notice/link_notice.h"
#include "render/tile_atlas.h"
#include "systems/game_context.h"
#include "systems/game_state_dispatcher.h"
#include "systems/link_notice.h"
#include "systems/serial_link.h"
#include "systems/title_screens.h"
#include "two_player_test_support.h"

namespace {

using kirpich::Action;
using kirpich::GameState;
using kirpich::SerialRole;
using kirpich::systems::GameContext;
namespace sys    = kirpich::systems;
namespace render = kirpich::render;
using namespace two_player_test;

constexpr std::uint64_t kSecond = 1'000'000'000ULL;

// A copy in the middle of a two-player round, paused, with its round and its match being recorded.
GameContext midRound() {
    GameContext game;
    game.multiplayer.role          = SerialRole::MASTER;
    game.multiplayer.isMultiplayer = true;
    game.multiplayer.ourWins       = 2;
    game.multiplayer.rx            = 0x0C;
    game.multiplayer.protocolState = kirpich::SerialState::EXCHANGE;
    game.flow.gameState            = GameState::TWO_PLAYER_GAME;
    game.flow.paused               = true;
    game.link.linked               = false;
    game.link.serialEnabled        = true;
    game.link.staged               = 0x44;
    game.link.sendRules            = true;
    game.link.outgoing.push_back({kirpich::LinkByteKind::CLOCK, 9});
    game.stats.round = kirpich::RoundInProgress{
        .active      = true,
        .variant     = 2,
        .hasVariant  = true,
        .twoPlayer   = true,
        .asMaster    = true,
        .stampNanos  = 2 * kSecond,
        .bankedNanos = 2 * kSecond};  // two seconds played, then the pause
    game.stats.match = kirpich::TwoPlayerMatch{.active = true, .height = 2, .asMaster = true};
    return game;
}

render::TileAtlas standInAtlas() {
    render::TileAtlas atlas;
    atlas.glyphExtras            = static_cast<retropp::AtlasId>(55);
    atlas.palettes[0].fontSprite = static_cast<retropp::PaletteId>(7);
    return atlas;
}

bool hasKey(const render::Sprites& sprites, std::string_view key) {
    return std::any_of(sprites.begin(), sprites.end(), [key](const retropp::Sprite& s) {
        return std::string_view{s.key.value} == key;
    });
}

}  // namespace

// Mid-match, the round and the match end as abandoned, the protocol goes back to boot, and the notice
// is raised.
TEST(LinkNotice, LeavingMidMatchRaisesTheNotice) {
    GameContext game = midRound();
    sys::peerLeft(game, sys::LinkNoticeWiring{.now = [] { return 3 * kSecond; }});

    EXPECT_EQ(game.flow.gameState, GameState::LINK_DROPPED);
    EXPECT_FALSE(game.flow.paused);
    EXPECT_TRUE(game.audioCues.resetRequested);
    EXPECT_EQ(game.multiplayer, kirpich::MultiplayerState{}) << "the protocol back to boot";
    EXPECT_EQ(game.link.staged, 0);
    EXPECT_FALSE(game.link.sendRules);
    EXPECT_TRUE(game.link.outgoing.empty());
    EXPECT_TRUE(game.link.serialEnabled) << "the cable's own facts are kept";

    EXPECT_FALSE(game.stats.round.active);
    EXPECT_EQ(game.stats.twoPlayer[kirpich::twoPlayerRuleSet(false, {})][2].play.rounds, 1u);
    EXPECT_EQ(game.stats.twoPlayer[kirpich::twoPlayerRuleSet(false, {})][2].play.seconds, 2u) << "the pause is not played time";
    EXPECT_FALSE(game.stats.match.active);
    EXPECT_EQ(game.stats.twoPlayer[kirpich::twoPlayerRuleSet(false, {})][2].match.matchesAbandoned, 1u);
    EXPECT_EQ(game.stats.linkDrops, 1u);
}

// The other copy's reset leaves the link open, so who is on the other end of it is kept with it.
TEST(LinkNotice, LeavingKeepsWhoIsOnTheLink) {
    GameContext game = midRound();
    game.link.linked              = true;
    game.link.opponentProfile     = standInProfile("luigi", 64);
    game.link.opponentIconPending = true;
    sys::peerLeft(game);

    EXPECT_TRUE(game.link.linked);
    EXPECT_EQ(game.link.opponentProfile, standInProfile("luigi", 64));
    EXPECT_TRUE(game.link.opponentIconPending);
    EXPECT_FALSE(game.link.sendRules) << "the conversation is not kept";
}

// On the title screen nothing is shown: the protocol goes back to boot quietly and the cursor stays.
TEST(LinkNotice, LeavingAtTheTitleIsQuiet) {
    GameContext game;
    game.flow.gameState            = GameState::TITLE_SCREEN;
    game.multiplayer.role          = SerialRole::SLAVE;
    game.multiplayer.isMultiplayer = true;
    game.link.staged               = 0x55;
    sys::peerLeft(game);

    EXPECT_EQ(game.flow.gameState, GameState::TITLE_SCREEN);
    EXPECT_NE(game.multiplayer.role, SerialRole::SLAVE);
    EXPECT_TRUE(game.multiplayer.isMultiplayer) << "the title screen's cursor stays where it was";
    EXPECT_EQ(game.link.staged, 0);
    EXPECT_FALSE(game.audioCues.resetRequested);
    EXPECT_EQ(game.stats.linkDrops, 1u);

    GameContext solo;
    solo.flow.gameState = GameState::NORMAL_GAMEPLAY;  // a one-player round; no role was elected
    sys::peerLeft(solo);
    EXPECT_EQ(solo.flow.gameState, GameState::NORMAL_GAMEPLAY);
}

// While the notice is up, another leaving changes nothing.
TEST(LinkNotice, LeavingAgainOnTheNoticeDoesNothing) {
    GameContext game = midRound();
    sys::peerLeft(game);
    const GameContext shown = game;
    sys::peerLeft(game);
    EXPECT_EQ(game, shown);
}

// After the notice, a stray completed transfer finds no role, so the title screen stays.
TEST(LinkNotice, TheTitleAfterTheNoticeLaunchesNothing) {
    GameContext game = midRound();
    sys::peerLeft(game);
    press(game, {Action::Confirm});
    sys::linkNotice(game);
    ASSERT_EQ(game.flow.gameState, GameState::INIT_TITLE_SCREEN);

    release(game);
    sys::initTitleScreen(game);
    game.multiplayer.transferCompleted = 1;
    sys::titleScreen(game);
    EXPECT_EQ(game.flow.gameState, GameState::TITLE_SCREEN);
}

// Confirm and Start leave for the title screen; other presses do not.
TEST(LinkNotice, ConfirmOrStartGoesToTheTitle) {
    for (const Action action : {Action::Confirm, Action::Start}) {
        GameContext game;
        game.flow.gameState = GameState::LINK_DROPPED;
        press(game, {action});
        sys::linkNotice(game);
        EXPECT_EQ(game.flow.gameState, GameState::INIT_TITLE_SCREEN);
    }
    for (const Action action : {Action::MenuDown, Action::Select, Action::Back}) {
        GameContext game;
        game.flow.gameState = GameState::LINK_DROPPED;
        press(game, {action});
        sys::linkNotice(game);
        EXPECT_EQ(game.flow.gameState, GameState::LINK_DROPPED);
    }
}

// A handshake byte arriving while either notice is up does not take the copy anywhere.
TEST(LinkNotice, TheHandshakeLeavesTheNoticeAlone) {
    GameContext game = midRound();
    sys::peerLeft(game);
    sys::onClockArrived(game, static_cast<std::uint8_t>(SerialRole::MASTER));
    EXPECT_EQ(game.flow.gameState, GameState::LINK_DROPPED);

    GameContext removed = midRound();
    sys::removedByHost(removed);
    sys::onClockArrived(removed, static_cast<std::uint8_t>(SerialRole::MASTER));
    EXPECT_EQ(removed.flow.gameState, GameState::REMOVED_BY_HOST);
}

// A player the room's host removes mid-round: the round and the match end as abandoned, the protocol goes back
// to boot, the music stops, the room and its screens are forgotten, and the removed notice is raised. It is no
// dropped link.
TEST(LinkNotice, ARemovedPlayersRoundEndsAndTheNoticeIsRaised) {
    GameContext game                = midRound();
    game.room.inRoom                = true;
    game.room.roster.resize(3);
    game.roomScreen.played          = true;
    sys::removedByHost(game, sys::LinkNoticeWiring{.now = [] { return 3 * kSecond; }});

    EXPECT_EQ(game.flow.gameState, GameState::REMOVED_BY_HOST);
    EXPECT_FALSE(game.flow.paused);
    EXPECT_TRUE(game.audioCues.resetRequested);
    EXPECT_EQ(game.multiplayer, kirpich::MultiplayerState{}) << "the protocol back to boot";
    EXPECT_FALSE(game.link.sendRules);
    EXPECT_EQ(game.room, kirpich::RoomState{});
    EXPECT_EQ(game.roomScreen, kirpich::RoomScreenState{});
    EXPECT_FALSE(game.stats.round.active);
    EXPECT_FALSE(game.stats.match.active);
    EXPECT_EQ(game.stats.twoPlayer[kirpich::twoPlayerRuleSet(false, {})][2].match.matchesAbandoned, 1u);
    EXPECT_EQ(game.stats.linkDrops, 0u) << "a removal is not a dropped link";
}

// Removed from the lobby, with no round open, the copy goes to the notice all the same, and records nothing.
TEST(LinkNotice, APlayerRemovedBetweenMatchesSeesTheNotice) {
    GameContext game;
    game.flow.gameState = GameState::ROOM_LOBBY;
    game.room.inRoom    = true;
    game.room.roster.resize(2);
    const kirpich::StatsState before = game.stats;
    sys::removedByHost(game);
    EXPECT_EQ(game.flow.gameState, GameState::REMOVED_BY_HOST);
    EXPECT_EQ(game.room, kirpich::RoomState{});
    EXPECT_EQ(game.stats, before);

    sys::peerLeft(game);
    EXPECT_EQ(game.flow.gameState, GameState::REMOVED_BY_HOST) << "the host hanging up after is no drop";
    EXPECT_EQ(game.stats.linkDrops, 0u);
}

// The removed notice's presses are the dropped-link notice's, and its installer binds both.
TEST(LinkNotice, TheRemovedNoticeTakesTheSamePresses) {
    for (const Action action : {Action::Confirm, Action::Start}) {
        GameContext game;
        game.flow.gameState = GameState::REMOVED_BY_HOST;
        press(game, {action});
        sys::linkNotice(game);
        EXPECT_EQ(game.flow.gameState, GameState::INIT_TITLE_SCREEN);
    }
    for (const Action action : {Action::MenuDown, Action::Select, Action::Back}) {
        GameContext game;
        game.flow.gameState = GameState::REMOVED_BY_HOST;
        press(game, {action});
        sys::linkNotice(game);
        EXPECT_EQ(game.flow.gameState, GameState::REMOVED_BY_HOST);
    }

    sys::GameStateDispatcher dispatcher;
    sys::installLinkNotice(dispatcher);
    GameContext game;
    game.flow.gameState = GameState::REMOVED_BY_HOST;
    retropp::ActionSet start;
    start.set(retropp::actionId(Action::Start), true);
    dispatcher.tick(game, start);
    EXPECT_EQ(game.flow.gameState, GameState::INIT_TITLE_SCREEN);
}

// The removed notice: the backdrop, and the same icon in the same place with YOU HAVE BEEN, REMOVED BY and THE
// HOST beside it, the first half a line above the icon's top.
TEST(LinkNotice, TheRemovedNoticeIsTheIconAndThreeLines) {
    EXPECT_TRUE(render::removedNoticeShown(GameState::REMOVED_BY_HOST));
    EXPECT_FALSE(render::removedNoticeShown(GameState::LINK_DROPPED));
    EXPECT_FALSE(render::linkNoticeShown(GameState::REMOVED_BY_HOST));

    const render::TileAtlas atlas  = standInAtlas();
    const render::Layers    layers = render::RemovedNotice(atlas, 0);
    ASSERT_EQ(layers.size(), 2u);
    EXPECT_EQ(std::string_view{layers[0].key.value}, "removed-notice-backdrop");
    EXPECT_EQ(std::string_view{layers[1].key.value}, "removed-notice");
    EXPECT_EQ(layers[1].z, render::kLinkNoticeZ);

    const auto& content = std::get<retropp::SpriteContent>(layers[1].content);
    const render::Sprites sprites(content.sprites.begin(), content.sprites.end());
    for (const std::string_view key : {"link-warn-tl", "link-warn-tr", "link-warn-bl", "link-warn-br"}) {
        EXPECT_TRUE(hasKey(sprites, key)) << key;
    }

    // The icon at the dropped notice's place, then the three lines from x 40, at y 50, 62 and 74.
    render::Sprites expected = render::WarningIcon(16, 56, atlas, 0);
    const std::array<std::string_view, 3> words{"you have been", "removed by", "the host"};
    for (std::size_t line = 0; line < words.size(); ++line) {
        const render::Sprites run = render::Glyphs(words[line], 40, 50 + 12 * static_cast<int>(line), 8, atlas, 0);
        ASSERT_FALSE(run.empty()) << words[line];
        expected.insert(expected.end(), run.begin(), run.end());
    }
    ASSERT_EQ(sprites.size(), expected.size());
    for (std::size_t i = 0; i < expected.size(); ++i) {
        EXPECT_EQ(sprites[i].x, expected[i].x) << i;
        EXPECT_EQ(sprites[i].y, expected[i].y) << i;
        EXPECT_EQ(sprites[i].tile, expected[i].tile) << i;
    }
}

// The notice's two layers: the backdrop, and the icon with CONNECTION over DROPPED beside it.
TEST(LinkNotice, TheScreenIsTheIconAndTwoWords) {
    EXPECT_TRUE(render::linkNoticeShown(GameState::LINK_DROPPED));
    EXPECT_FALSE(render::linkNoticeShown(GameState::ACHIEVEMENT_NOTICE));

    const render::TileAtlas atlas  = standInAtlas();
    const render::Layers    layers = render::LinkNotice(atlas, 0);
    ASSERT_EQ(layers.size(), 2u);
    EXPECT_EQ(std::string_view{layers[0].key.value}, "link-notice-backdrop");
    EXPECT_EQ(std::string_view{layers[1].key.value}, "link-notice");
    EXPECT_EQ(layers[1].z, render::kLinkNoticeZ);

    const auto& content = std::get<retropp::SpriteContent>(layers[1].content);
    const render::Sprites sprites(content.sprites.begin(), content.sprites.end());
    ASSERT_EQ(sprites.size(), 4u + 10u + 7u);
    for (const std::string_view key : {"link-warn-tl", "link-warn-tr", "link-warn-bl", "link-warn-br"}) {
        EXPECT_TRUE(hasKey(sprites, key)) << key;
    }
    // The words start past the icon: CONNECTION on the icon's top line, DROPPED a line below.
    EXPECT_EQ(sprites[4].x, render::kWarningNoticeTextX);
    EXPECT_EQ(sprites[4].y, render::kWarningNoticeIconY);
    EXPECT_EQ(sprites[14].x, render::kWarningNoticeTextX);
    EXPECT_EQ(sprites[14].y, render::kWarningNoticeIconY + render::kWarningNoticeLineStep);
    EXPECT_LE(render::kWarningNoticeTextX + 10 * render::kWarningNoticeGlyphPitch, 160)
        << "CONNECTION fits on the screen";
}

// The warning notice: the icon at x 16, y 56, and the lines from x 40, two starting at the icon's top and three
// half a line above it, so the block stands centered on the icon.
TEST(LinkNotice, TheWarningNoticeCentersItsLinesOnTheIcon) {
    const render::TileAtlas atlas = standInAtlas();
    EXPECT_EQ(render::kWarningNoticeTextX, 40);
    EXPECT_EQ(render::warningNoticeFirstY(2), 56);
    EXPECT_EQ(render::warningNoticeFirstY(3), 50);
    for (const int count : {2, 3}) {
        const std::array<std::string_view, 3> words{"one", "two", "six"};
        const render::Sprites notice = render::WarningNotice(
            std::span<const std::string_view>{words.data(), static_cast<std::size_t>(count)}, atlas, 0);
        ASSERT_EQ(notice.size(), 4u + 3u * static_cast<std::size_t>(count)) << count;
        const render::Sprites icon = render::WarningIcon(16, 56, atlas, 0);
        for (std::size_t i = 0; i < icon.size(); ++i) {
            EXPECT_EQ(notice[i].x, icon[i].x) << count;
            EXPECT_EQ(notice[i].y, icon[i].y) << count;
        }
        EXPECT_EQ(notice[4].x, 40) << count;
        EXPECT_EQ(notice[4].y, count == 2 ? 56 : 50) << count;
        EXPECT_EQ(notice[7].y, (count == 2 ? 56 : 50) + 12) << count;
    }
}

// The icon is four sprites, each a quarter of the picture from the extras sheet, inked as text.
TEST(LinkNotice, TheIconIsFourQuarters) {
    const render::TileAtlas atlas  = standInAtlas();
    const render::Sprites   icon   = render::WarningIcon(16, 56, atlas, 0);
    ASSERT_EQ(icon.size(), 4u);
    const std::array<std::uint16_t, 4> cells{render::kWarningTopLeftCell, render::kWarningTopRightCell,
                                             render::kWarningBottomLeftCell,
                                             render::kWarningBottomRightCell};
    const std::array<std::pair<int, int>, 4> places{{{16, 56}, {24, 56}, {16, 64}, {24, 64}}};
    for (std::size_t i = 0; i < 4; ++i) {
        EXPECT_EQ(icon[i].tile, cells[i]);
        EXPECT_EQ(icon[i].x, places[i].first);
        EXPECT_EQ(icon[i].y, places[i].second);
        EXPECT_EQ(icon[i].atlas, atlas.glyphExtras);
        EXPECT_EQ(icon[i].palette, atlas.palettes[0].fontSprite);
    }
}

// The four cells in the sheet put back together are the icon's art, row for row.
TEST(LinkNotice, TheIconsCellsReassembleToItsArt) {
    const auto sheet = render::glyphExtraSheet();
    const auto pixel = [&sheet](std::uint16_t cell, std::size_t row, std::size_t col) {
        return sheet[row * render::kGlyphExtraSheetWidth + cell * render::kGlyphExtraSide + col];
    };
    for (std::size_t row = 0; row < 16; ++row) {
        for (std::size_t col = 0; col < 16; ++col) {
            const std::uint16_t cell = static_cast<std::uint16_t>(
                render::kWarningTopLeftCell + (row / 8) * 2 + (col / 8));
            const std::uint8_t want = render::kWarningIconArt[row][col] == '#' ? 0 : 1;
            EXPECT_EQ(pixel(cell, row % 8, col % 8), want) << row << "," << col;
        }
    }
}

// The installer binds LINK_DROPPED.
TEST(LinkNotice, TheInstallerFillsTheSlot) {
    sys::GameStateDispatcher dispatcher;
    sys::installLinkNotice(dispatcher);
    GameContext game;
    game.flow.gameState = GameState::LINK_DROPPED;
    retropp::ActionSet start;
    start.set(retropp::actionId(Action::Start), true);
    dispatcher.tick(game, start);
    EXPECT_EQ(game.flow.gameState, GameState::INIT_TITLE_SCREEN);
}

// A copy waiting in a room has no role elected, and the host going still takes it to the notice, wherever
// in the room it is; the room is forgotten.
TEST(LinkNotice, TheHostGoingTakesEveryRoomScreenToTheNotice) {
    for (const GameState screen : {GameState::ROOM_LOBBY, GameState::ROOM_RESULT, GameState::ROOM_UPDATES,
                                   GameState::ROOM_TIE_BREAK, GameState::ROOM_CHOICE, GameState::SPECTATING}) {
        GameContext game;
        game.flow.gameState = screen;
        game.room.inRoom    = true;
        game.room.roster.resize(3);
        sys::peerLeft(game);
        EXPECT_EQ(game.flow.gameState, GameState::LINK_DROPPED);
        EXPECT_EQ(game.room, kirpich::RoomState{});
    }
}

// A watcher with the settings open over the match it watches: the host going, or the host removing its player,
// closes the settings before the notice is raised, so nothing reads them as still open over the match.
TEST(LinkNotice, TheSettingsOverAWatchedMatchCloseForEitherNotice) {
    for (const bool removed : {false, true}) {
        GameContext game;
        game.flow.gameState         = GameState::PALETTE_EDITOR;
        game.screens.settingsOpen   = true;
        game.screens.settingsReturn = GameState::SPECTATING;
        game.room.inRoom            = true;
        game.room.roster.resize(3);
        if (removed) {
            sys::removedByHost(game);
        } else {
            sys::peerLeft(game);
        }
        EXPECT_FALSE(game.screens.settingsOpen) << removed;
        EXPECT_EQ(game.flow.gameState, removed ? GameState::REMOVED_BY_HOST : GameState::LINK_DROPPED);
    }
}

// The player a room's match was against leaving makes this copy the winner: the round ends, the protocol
// returns to boot, the music stops, and the room's result screen reads the winning tally.
TEST(LinkNotice, AnOpponentLeavingTheRoomHandsOverTheMatch) {
    GameContext game;
    game.flow.gameState            = GameState::TWO_PLAYER_GAME;
    game.flow.twoPlayerRules.wins  = 7;
    game.multiplayer.role          = SerialRole::MASTER;
    game.multiplayer.ourWins       = 2;
    game.multiplayer.theirWins     = 6;
    game.flow.paused               = true;
    game.room.inRoom               = true;
    sys::opponentLeftRoom(game);
    EXPECT_EQ(game.flow.gameState, GameState::ROOM_RESULT);
    EXPECT_TRUE(game.roomScreen.played);
    EXPECT_TRUE(game.roomScreen.won) << "the player left behind wins";
    EXPECT_FALSE(game.roomScreen.reportOwed) << "the host ended the match itself";
    EXPECT_EQ(game.multiplayer.role, SerialRole{}) << "the protocol back to boot, for the next match";
    EXPECT_TRUE(game.multiplayer.isMultiplayer) << "still a two-player copy";
    EXPECT_FALSE(game.flow.paused);
    EXPECT_TRUE(game.audioCues.resetRequested);
    EXPECT_TRUE(game.room.inRoom) << "the room stays";
}

// A room its host closed: the round and the match end as abandoned and the room is forgotten, as for a removed
// player, but the copy goes to the dropped-link notice reading GAME ENDED BY HOST. It is no dropped link, and the
// host's hang-up after it is read as nothing.
TEST(LinkNotice, ARoomClosedByItsHostRaisesTheNoticeAsNoDrop) {
    GameContext game       = midRound();
    game.room.inRoom       = true;
    game.room.roster.resize(3);
    game.roomScreen.played = true;
    sys::roomClosedByHost(game, sys::LinkNoticeWiring{.now = [] { return 3 * kSecond; }});

    EXPECT_EQ(game.flow.gameState, GameState::LINK_DROPPED);
    EXPECT_TRUE(game.link.roomClosedByHost);
    EXPECT_FALSE(game.flow.paused);
    EXPECT_TRUE(game.audioCues.resetRequested);
    EXPECT_EQ(game.multiplayer, kirpich::MultiplayerState{}) << "the protocol back to boot";
    EXPECT_EQ(game.room, kirpich::RoomState{});
    EXPECT_EQ(game.roomScreen, kirpich::RoomScreenState{});
    EXPECT_FALSE(game.stats.match.active);
    EXPECT_EQ(game.stats.twoPlayer[kirpich::twoPlayerRuleSet(false, {})][2].match.matchesAbandoned, 1u);
    EXPECT_EQ(game.stats.linkDrops, 0u) << "a closed room is not a dropped link";

    sys::peerLeft(game);
    EXPECT_EQ(game.stats.linkDrops, 0u) << "the host hanging up after is no drop";
    EXPECT_TRUE(game.link.roomClosedByHost);

    // A link that drops afterward is a dropped link again, and reads CONNECTION DROPPED.
    GameContext later              = midRound();
    later.link.roomClosedByHost    = true;
    sys::peerLeft(later);
    EXPECT_EQ(later.flow.gameState, GameState::LINK_DROPPED);
    EXPECT_FALSE(later.link.roomClosedByHost);
    EXPECT_EQ(later.stats.linkDrops, 1u);
}

// The closed room's notice: the dropped-link notice's icon and places, with GAME ENDED over BY HOST.
TEST(LinkNotice, TheClosedRoomsNoticeReadsGameEndedByHost) {
    const render::TileAtlas atlas  = standInAtlas();
    for (const bool closed : {false, true}) {
        const render::Layers layers = render::LinkNotice(atlas, 0, closed);
        ASSERT_EQ(layers.size(), 2u);
        const auto&           content = std::get<retropp::SpriteContent>(layers[1].content);
        const render::Sprites sprites(content.sprites.begin(), content.sprites.end());

        render::Sprites expected = render::WarningIcon(16, 56, atlas, 0);
        const std::array<std::string_view, 2> words =
            closed ? std::array<std::string_view, 2>{"game ended", "by host"}
                   : std::array<std::string_view, 2>{"connection", "dropped"};
        for (std::size_t line = 0; line < words.size(); ++line) {
            const render::Sprites run = render::Glyphs(words[line], 40, 56 + 12 * static_cast<int>(line), 8, atlas, 0);
            expected.insert(expected.end(), run.begin(), run.end());
        }
        ASSERT_EQ(sprites.size(), expected.size()) << closed;
        for (std::size_t i = 0; i < expected.size(); ++i) {
            EXPECT_EQ(sprites[i].x, expected[i].x) << closed << " " << i;
            EXPECT_EQ(sprites[i].y, expected[i].y) << closed << " " << i;
            EXPECT_EQ(sprites[i].tile, expected[i].tile) << closed << " " << i;
        }
    }
}
