// The players' names and icons on the two-player screens: who plays each side and the places the screens
// name them (src/systems/two_player_names.h), and what the frame draws over those screens
// (src/render/two_player_names.h).
//
// Device-free: the atlas and the icon sheets are plain values with distinguishable handles.

#include <gtest/gtest.h>

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>

#include <kirpich/char_tile.h>
#include <kirpich/game_state.h>
#include <kirpich/serial_role.h>

#include "data/tilemaps.h"
#include "render/icon_sheet.h"
#include "render/tile_atlas.h"
#include "render/two_player_names.h"
#include "state/display_state.h"
#include "state/multiplayer_state.h"
#include "systems/game_context.h"
#include "systems/menu_screens.h"  // clearOamObjects
#include "systems/screen.h"
#include "systems/two_player_names.h"
#include "systems/two_player_victory.h"
#include "two_player_test_support.h"

namespace {

using kirpich::GameState;
using kirpich::MultiplayerState;
using kirpich::SerialRole;
using kirpich::render::IconSheet;
using kirpich::render::Sprites;
using kirpich::systems::GameContext;
using kirpich::systems::TwoPlayerSide;
using kirpich::systems::TwoPlayerSides;
namespace sys    = kirpich::systems;
namespace render = kirpich::render;
using namespace two_player_test;

constexpr std::uint8_t kRamp = 2;
constexpr auto         kInk  = static_cast<retropp::PaletteId>(31);

render::TileAtlas standInAtlas() {
    render::TileAtlas atlas;
    atlas.palettes[kRamp].fontSprite = kInk;
    atlas.palettes[kRamp].content    = static_cast<retropp::PaletteId>(33);
    return atlas;
}

IconSheet uploaded(std::uint16_t id) {
    return IconSheet{.id = static_cast<retropp::AtlasId>(id), .uploaded = true};
}

// A side whose player goes by `name`, or has set none when it is empty.
TwoPlayerSide side(std::string_view name, bool ownIcon = false) {
    return TwoPlayerSide{.name = ownProfile(name, ownIcon).name, .ownIcon = ownIcon};
}

// The glyph a lowercase letter draws with.
int glyph(char c) {
    return c >= '0' && c <= '9' ? static_cast<int>(kirpich::CharTile::DIGIT_0) + (c - '0')
                                : static_cast<int>(kirpich::CharTile::LETTER_A) + (c - 'a');
}

// `sprites` from `first` on are `text`, a glyph every eight pixels from (x, y), through `palette`.
void expectRun(const Sprites& sprites, std::size_t first, std::string_view text, int x, int y,
               retropp::PaletteId palette) {
    ASSERT_GE(sprites.size(), first + text.size());
    for (std::size_t i = 0; i < text.size(); ++i) {
        const retropp::Sprite& sprite = sprites[first + i];
        EXPECT_EQ(static_cast<int>(sprite.tile), glyph(text[i])) << text << "[" << i << "]";
        EXPECT_EQ(sprite.x, x + 8 * static_cast<int>(i));
        EXPECT_EQ(sprite.y, y);
        EXPECT_EQ(sprite.palette, palette);
    }
}

GameContext heightScreen() {
    GameContext game;
    sys::loadScreenTilemap(game.display.map, kirpich::kMultiplayerDifficultyTilemap);
    return game;
}

constexpr std::uint8_t kFill = 0x2C;

}  // namespace

// ── The sides ───────────────────────────────────────────────────────────────────────────────────────

TEST(TwoPlayerNames, TheSidesComeFromThisCopysProfileAndTheLinks) {
    const kirpich::PlayerProfile own = ownProfile("eric", true);
    GameContext game;
    game.link.opponentProfile             = standInProfile("dana", 0);
    game.link.opponentProfile->iconEdited = false;

    game.multiplayer.role = SerialRole::MASTER;
    EXPECT_EQ(sys::twoPlayerSides(game, &own),
              (TwoPlayerSides{.master = side("eric", true), .slave = side("dana", false)}));
    game.multiplayer.role = SerialRole::SLAVE;
    EXPECT_EQ(sys::twoPlayerSides(game, &own),
              (TwoPlayerSides{.master = side("dana", false), .slave = side("eric", true)}));
}

TEST(TwoPlayerNames, AMissingProfileIsASideWithNeither) {
    GameContext game;
    game.multiplayer.role = SerialRole::MASTER;
    EXPECT_EQ(sys::twoPlayerSides(game, nullptr), TwoPlayerSides{});
    const kirpich::PlayerProfile own = ownProfile("", false);
    EXPECT_EQ(sys::twoPlayerSides(game, &own), TwoPlayerSides{});
}

TEST(TwoPlayerNames, ASideWithNoUsernameIsNamedByItsRole) {
    EXPECT_EQ(sys::sideName(TwoPlayerSide{}, SerialRole::MASTER), "mario");
    EXPECT_EQ(sys::sideName(TwoPlayerSide{}, SerialRole::SLAVE), "luigi");
    const TwoPlayerSide named = side("a-b 7.");
    EXPECT_EQ(sys::sideName(named, SerialRole::MASTER), "a-b 7.") << "its padding left off";
    EXPECT_EQ(sys::sideName(named, SerialRole::SLAVE), "a-b 7.");
}

// ── The height screen's places ──────────────────────────────────────────────────────────────────────

TEST(TwoPlayerNames, APlateGrowsOneToTheLeftThenTwoToTheRight) {
    for (std::size_t length = 1; length <= 5; ++length) EXPECT_EQ(sys::plateCol(length), 3u);
    for (std::size_t length = 6; length <= 8; ++length) EXPECT_EQ(sys::plateCol(length), 2u);
}

TEST(TwoPlayerNames, TheTitleIsOneLineWhileItFitsTheFrame) {
    EXPECT_EQ(sys::heightTitleText(TwoPlayerSides{}), "mario vs.luigi");
    EXPECT_TRUE(sys::heightTitleFits(TwoPlayerSides{}));
    const TwoPlayerSides eighteen{.master = side("sixsix"), .slave = side("eightish")};
    EXPECT_EQ(sys::heightTitleText(eighteen).size(), 18u);
    EXPECT_TRUE(sys::heightTitleFits(eighteen));
    const TwoPlayerSides nineteen{.master = side("sevenis"), .slave = side("eightish")};
    EXPECT_EQ(sys::heightTitleText(nineteen).size(), 19u);
    EXPECT_FALSE(sys::heightTitleFits(nineteen));
}

TEST(TwoPlayerNames, TheTitleIsCenteredWithTheOddColumnAtTheLeft) {
    EXPECT_EQ(sys::heightTitleCol(14), 3u) << "where the stored screen has MARIO VS.LUIGI";
    EXPECT_EQ(sys::heightTitleCol(15), 3u);
    EXPECT_EQ(sys::heightTitleCol(18), 1u);
    EXPECT_EQ(sys::heightTitleCol(12), 4u);
}

TEST(TwoPlayerNames, AStackedTitleIsCenteredByItsLongerName) {
    EXPECT_EQ(sys::stackedTitleColumns({.master = side("sevenis"), .slave = side("eightish")}),
              (sys::StackedTitleColumns{.vsCol = 4, .nameCol = 8}));
    EXPECT_EQ(sys::stackedTitleColumns({.master = side("sevenis"), .slave = side("sevenis")}),
              (sys::StackedTitleColumns{.vsCol = 5, .nameCol = 9}));
}

// ── The height screen's cells ───────────────────────────────────────────────────────────────────────

TEST(TwoPlayerNames, TwoSidesWithNoUsernameLeaveTheStoredScreenAsItIs) {
    GameContext                  game   = heightScreen();
    const kirpich::BackgroundMap before = game.display.map;
    sys::writeHeightScreenNames(game.display.map, TwoPlayerSides{});
    EXPECT_EQ(game.display.map, before);
}

TEST(TwoPlayerNames, APlateIsItsNamesCellsAndTheRestIsFill) {
    GameContext game = heightScreen();
    sys::writeHeightScreenNames(game.display.map, {.master = side("ab"), .slave = side("sevenis")});
    EXPECT_EQ(mapText(game, 9, 3, 2), "ab");
    for (const std::size_t col : {2, 5, 6, 7, 8, 9}) EXPECT_EQ(game.display.map[9][col], kFill) << col;
    EXPECT_EQ(mapText(game, 16, 2, 7), "sevenis");
    EXPECT_EQ(game.display.map[16][9], kFill);
    for (const std::size_t row : {9, 16}) {
        EXPECT_EQ(game.display.map[row][1], kFill);
        EXPECT_EQ(game.display.map[row][10], kirpich::kMultiplayerDifficultyTilemap[row][10])
            << "the box beside the plate";
    }
}

TEST(TwoPlayerNames, ATitleThatDoesNotFitLeavesOnlyVsOnItsRow) {
    GameContext game = heightScreen();
    sys::writeHeightScreenNames(game.display.map, {.master = side("eightish"), .slave = side("blockman")});
    EXPECT_EQ(mapText(game, 2, 4, 3), "vs.");
    for (std::size_t col = 1; col <= 18; ++col) {
        if (col < 4 || col > 6) EXPECT_EQ(game.display.map[2][col], kFill) << col;
    }
    EXPECT_EQ(game.display.map[2][0], kirpich::kMultiplayerDifficultyTilemap[2][0]);
    EXPECT_EQ(game.display.map[2][19], kirpich::kMultiplayerDifficultyTilemap[2][19]);

    sys::writeHeightScreenNames(game.display.map, {.master = side("al"), .slave = side("bo")});
    EXPECT_EQ(mapText(game, 2, 6, 8), "al vs.bo");
    EXPECT_EQ(game.display.map[2][5], kFill) << "the stacked form's word is gone";
}

// ── What is drawn on the height screen and in the round ─────────────────────────────────────────────

TEST(TwoPlayerNames, AnIconStandsInItsSidesBoxOnTheHeightScreen) {
    const render::TileAtlas atlas = standInAtlas();
    const Sprites both = render::HeightScreenIcons({.master = side("a", true), .slave = side("b", true)},
                                                   uploaded(7), uploaded(8), atlas, kRamp);
    ASSERT_EQ(both.size(), 2u);
    EXPECT_EQ(both[0].atlas, uploaded(7).id);
    EXPECT_EQ(both[0].x, 32);
    EXPECT_EQ(both[0].y, 48);
    EXPECT_EQ(both[0].size.width, 16);
    EXPECT_EQ(both[0].size.height, 16);
    EXPECT_EQ(both[1].atlas, uploaded(8).id);
    EXPECT_EQ(both[1].x, 32);
    EXPECT_EQ(both[1].y, 104);

    const Sprites slaves = render::HeightScreenIcons({.master = side("a"), .slave = side("b", true)},
                                                     uploaded(7), uploaded(8), atlas, kRamp);
    ASSERT_EQ(slaves.size(), 1u) << "a side with no icon of its own keeps its face, whatever its sheet holds";
    EXPECT_EQ(slaves[0].key.value, "2p-icon-slave");

    EXPECT_TRUE(render::HeightScreenIcons({.master = side("a", true)}, IconSheet{}, IconSheet{}, atlas, kRamp)
                    .empty());
}

TEST(TwoPlayerNames, TheRoundsBoxHoldsThisPlayersIcon) {
    const render::TileAtlas atlas = standInAtlas();
    const Sprites icon = render::RoundIcon(side("a", true), uploaded(7), atlas, kRamp);
    ASSERT_EQ(icon.size(), 1u);
    EXPECT_EQ(icon[0].x, 124);
    EXPECT_EQ(icon[0].y, 8);
    EXPECT_TRUE(render::RoundIcon(side("a", false), uploaded(7), atlas, kRamp).empty());
}

TEST(TwoPlayerNames, AStackedTitlesNamesStandOnPlatesEitherSideOfItsRow) {
    const render::TileAtlas atlas = standInAtlas();
    const TwoPlayerSides    sides{.master = side("eightish"), .slave = side("sevenis")};

    const Sprites names = render::StackedTitleNames(sides, atlas, kRamp);
    ASSERT_EQ(names.size(), 15u);
    expectRun(names, 0, "eightish", 64, 12, kInk);
    expectRun(names, 8, "sevenis", 64, 20, kInk);

    const render::Regions plates = render::StackedTitlePlates(sides, atlas, kRamp);
    ASSERT_EQ(plates.size(), 2u);
    for (std::size_t i = 0; i < 2; ++i) {
        const auto expected = retropp::ShapePoints::rectangle(
            retropp::Point{64.0F, i == 0 ? 12.0F : 20.0F}, i == 0 ? 64.0F : 56.0F, 8.0F);
        EXPECT_EQ(plates[i].shape, expected);
        ASSERT_EQ(plates[i].effects.size(), 1u);
        EXPECT_EQ(plates[i].effects[0].kind, retropp::ScreenSpaceEffectKind::ColorFill);
        EXPECT_EQ(plates[i].effects[0].fill, render::shadesOf(atlas, kRamp)[3]);
    }
}

TEST(TwoPlayerNames, ATitleOnOneLineDrawsNothing) {
    const render::TileAtlas atlas = standInAtlas();
    EXPECT_TRUE(render::StackedTitleNames(TwoPlayerSides{}, atlas, kRamp).empty());
    EXPECT_TRUE(render::StackedTitlePlates(TwoPlayerSides{}, atlas, kRamp).empty());
}

// ── What is drawn on the result screens ─────────────────────────────────────────────────────────────

// The master won the match: the other side's name at the top, this side's at the bottom and before WINS!.
TEST(TwoPlayerNames, AResultScreenNamesBothPlayersAndTheWinner) {
    const render::TileAtlas atlas = standInAtlas();
    const TwoPlayerSides    sides{.master = side("blocky"), .slave = side("dana")};
    MultiplayerState        multiplayer;
    multiplayer.role    = SerialRole::MASTER;
    multiplayer.ourWins = 5;

    const Sprites names = render::ResultNames(sides, multiplayer, kirpich::GameRules{}, atlas, kRamp);
    ASSERT_EQ(names.size(), 4u + 6u + 6u);
    expectRun(names, 0, "dana", 8, 16, kInk);
    expectRun(names, 4, "block", 8, 120, kInk);
    expectRun(names, 9, "y", 8, 128, kInk);
    expectRun(names, 10, "blocky", 40, 40, kInk);
}

// The same match on the slave's copy: the plates the other way round, and the same winner.
TEST(TwoPlayerNames, TheOtherCopyHasThePlatesTheOtherWayRound) {
    const render::TileAtlas atlas = standInAtlas();
    const TwoPlayerSides    sides{.master = side("blocky"), .slave = side("dana")};
    MultiplayerState        multiplayer;
    multiplayer.role      = SerialRole::SLAVE;
    multiplayer.theirWins = 5;

    const Sprites names = render::ResultNames(sides, multiplayer, kirpich::GameRules{}, atlas, kRamp);
    ASSERT_EQ(names.size(), 16u);
    expectRun(names, 0, "block", 8, 8, kInk);
    expectRun(names, 5, "y", 8, 16, kInk);
    expectRun(names, 6, "dana", 8, 128, kInk);
    expectRun(names, 10, "blocky", 40, 40, kInk);
}

TEST(TwoPlayerNames, AResultScreenDrawsNothingForASideWithNoUsername) {
    const render::TileAtlas atlas = standInAtlas();
    MultiplayerState        multiplayer;
    multiplayer.role    = SerialRole::MASTER;
    multiplayer.ourWins = 5;
    EXPECT_TRUE(render::ResultNames(TwoPlayerSides{}, multiplayer, kirpich::GameRules{}, atlas, kRamp).empty());

    multiplayer.ourWins = 3;
    EXPECT_EQ(render::ResultNames({.master = side("dana")}, multiplayer, kirpich::GameRules{}, atlas, kRamp).size(), 4u)
        << "no winner is named below a tally of five";
}

// A side's icon in a box for each round it has won, its own side's row on each copy; none for a side that has
// the face.
TEST(TwoPlayerNames, EachWonRoundsBoxHoldsTheWinnersIcon) {
    const render::TileAtlas atlas = standInAtlas();
    MultiplayerState        multiplayer;
    multiplayer.role      = SerialRole::MASTER;
    multiplayer.ourWins   = 5;
    multiplayer.theirWins = 2;
    const TwoPlayerSides both{.master = side("a", true), .slave = side("b", true)};

    const Sprites icons =
        render::ResultIcons(both, multiplayer, kirpich::GameRules{}, uploaded(7), uploaded(8), atlas, kRamp);
    ASSERT_EQ(icons.size(), 2u + 4u) << "a won match's five is four boxes";
    for (std::size_t i = 0; i < icons.size(); ++i) {
        const bool top = i < 2;
        EXPECT_EQ(icons[i].atlas, uploaded(top ? 8 : 7).id);
        EXPECT_EQ(icons[i].x, 56 + 24 * static_cast<int>(top ? i : i - 2));
        EXPECT_EQ(icons[i].y, top ? 8 : 120);
    }

    multiplayer.role = SerialRole::SLAVE;
    const Sprites slaves = render::ResultIcons({.master = side("a"), .slave = side("b", true)}, multiplayer,
                                               kirpich::GameRules{}, uploaded(7), uploaded(8), atlas, kRamp);
    ASSERT_EQ(slaves.size(), 4u) << "the master's two are the face stamps";
    EXPECT_EQ(slaves[0].atlas, uploaded(8).id);
    EXPECT_EQ(slaves[0].y, 120);
}

// The icon stands on the big winner's shoulders at both ends of the jump, in both poses and on either body, and
// goes with the objects.
TEST(TwoPlayerNames, TheWinnersIconIsTheirHead) {
    const render::TileAtlas atlas = standInAtlas();
    for (const SerialRole role : {SerialRole::MASTER, SerialRole::SLAVE}) {
        GameContext game;
        game.multiplayer.role          = role;
        game.multiplayer.isMultiplayer = true;
        game.flow.gameState            = GameState::INIT_2P_VICTORY;
        sys::initTwoPlayerVictory(game);
        const int drop = role == SerialRole::MASTER ? 4 : 0;

        const Sprites standing = render::WinnerIcon(game, side("a", true), uploaded(7), atlas, kRamp);
        ASSERT_EQ(standing.size(), 1u);
        EXPECT_EQ(standing[0].atlas, uploaded(7).id);
        EXPECT_EQ(standing[0].x, 89);
        EXPECT_EQ(standing[0].y, 65 + drop);
        EXPECT_EQ(standing[0].z, 41) << "over every object and over the shoulders";

        game.flow.timer1 = 0;
        game.flow.timer2 = 1;
        sys::twoPlayerVictoryScreen(game);
        const Sprites jumping = render::WinnerIcon(game, side("a", true), uploaded(7), atlas, kRamp);
        ASSERT_EQ(jumping.size(), 1u) << "the other pose";
        EXPECT_EQ(jumping[0].x, 89);
        EXPECT_EQ(jumping[0].y, 49 + drop);
        EXPECT_NE(jumping[0].key.value, standing[0].key.value) << "it arrives, as the body does";

        EXPECT_TRUE(render::WinnerIcon(game, side("a", false), uploaded(7), atlas, kRamp).empty());
        sys::clearOamObjects(game);
        EXPECT_TRUE(render::WinnerIcon(game, side("a", true), uploaded(7), atlas, kRamp).empty());

        GameContext lost;
        lost.multiplayer = game.multiplayer;
        sys::initTwoPlayerDefeat(lost);
        EXPECT_TRUE(render::WinnerIcon(lost, side("a", true), uploaded(7), atlas, kRamp).empty());
    }
}

// ── When each is drawn ──────────────────────────────────────────────────────────────────────────────

// The height screen is up from the tick its init laid it until the round is drawn over it.
TEST(TwoPlayerNames, TheHeightScreenIsUpUntilTheRoundIsDrawn) {
    GameContext game;
    game.flow.gameState = GameState::INIT_2P_DIFFICULTY;
    EXPECT_FALSE(render::twoPlayerHeightScreenShown(game));
    EXPECT_FALSE(render::twoPlayerHeightFacesShown(game));
    game.flow.gameState = GameState::SELECT_2P_HEIGHT;
    EXPECT_TRUE(render::twoPlayerHeightScreenShown(game));
    EXPECT_TRUE(render::twoPlayerHeightFacesShown(game));
    game.flow.gameState = GameState::INIT_2P_GAME;
    EXPECT_TRUE(render::twoPlayerHeightScreenShown(game));
    EXPECT_FALSE(render::twoPlayerHeightFacesShown(game)) << "the round start has cleared the faces";
    game.flow.gameState = GameState::GET_READY;
    EXPECT_FALSE(render::twoPlayerHeightScreenShown(game)) << "the round is drawn under the countdown";
    game.flow.gameState = GameState::INIT_2P_GAME_2;
    EXPECT_FALSE(render::twoPlayerHeightScreenShown(game));
}

TEST(TwoPlayerNames, AResultScreenIsTheLinkCableArtInTwoPlayerPlay) {
    GameContext game;
    game.multiplayer.isMultiplayer = true;
    game.display.sheet             = kirpich::TileSheet::MULTIPLAYER_BURAN;
    EXPECT_TRUE(render::twoPlayerResultShown(game));
    game.display.sheet = kirpich::TileSheet::GAMEPLAY;
    EXPECT_FALSE(render::twoPlayerResultShown(game));
    game.display.sheet             = kirpich::TileSheet::MULTIPLAYER_BURAN;
    game.multiplayer.isMultiplayer = false;
    EXPECT_FALSE(render::twoPlayerResultShown(game)) << "the launch scene loads it too";
}

// How many face stamps a side's row holds: a win a stamp to four wins or fewer, four at a match to four's five, and
// past four wins one face once a round is won.
TEST(TwoPlayerNames, TheStampsFollowTheRules) {
    using kirpich::GameRules;
    using kirpich::systems::resultStamps;
    EXPECT_EQ(resultStamps(5, GameRules{}), 4);
    EXPECT_EQ(resultStamps(3, GameRules{}), 3);
    EXPECT_EQ(resultStamps(1, GameRules{.wins = 1}), 1);
    EXPECT_EQ(resultStamps(3, GameRules{.wins = 3}), 3);
    EXPECT_EQ(resultStamps(0, GameRules{.wins = 7}), 0);
    EXPECT_EQ(resultStamps(1, GameRules{.wins = 7}), 1);
    EXPECT_EQ(resultStamps(7, GameRules{.wins = 7}), 1);
    EXPECT_EQ(resultStamps(255, GameRules{.wins = 255}), 1);
}

// Past four wins each side's tally stands as digits, one a box from the second box on, centered in it: this side's
// on the bottom row, the other's on top. Nothing to four wins or fewer, and nothing at a tally of zero.
TEST(TwoPlayerNames, PastFourWinsTheTallyIsDigits) {
    const render::TileAtlas atlas = standInAtlas();
    MultiplayerState        multiplayer;
    multiplayer.role      = SerialRole::MASTER;
    multiplayer.ourWins   = 3;
    multiplayer.theirWins = 12;

    const Sprites tallies = render::ResultTallies(multiplayer, kirpich::GameRules{.wins = 7}, atlas, kRamp);
    ASSERT_EQ(tallies.size(), 3u);
    expectRun(tallies, 0, "1", 84, 12, kInk);
    expectRun(tallies, 1, "2", 108, 12, kInk);
    expectRun(tallies, 2, "3", 84, 124, kInk);
    EXPECT_EQ(tallies[0].key.value, "2p-tally-top-0");
    EXPECT_EQ(tallies[1].key.value, "2p-tally-top-1");
    EXPECT_EQ(tallies[2].key.value, "2p-tally-bottom-0");

    multiplayer.ourWins   = 255;
    multiplayer.theirWins = 0;
    const Sprites most = render::ResultTallies(multiplayer, kirpich::GameRules{.wins = 255}, atlas, kRamp);
    ASSERT_EQ(most.size(), 3u) << "nothing for a tally of zero";
    expectRun(most, 0, "2", 84, 124, kInk);
    expectRun(most, 1, "5", 108, 124, kInk);
    expectRun(most, 2, "5", 132, 124, kInk);

    multiplayer.ourWins = 3;
    EXPECT_TRUE(render::ResultTallies(multiplayer, kirpich::GameRules{}, atlas, kRamp).empty());
    EXPECT_TRUE(render::ResultTallies(multiplayer, kirpich::GameRules{.wins = 3}, atlas, kRamp).empty());

    multiplayer.role = SerialRole::SLAVE;
    const Sprites slaves = render::ResultTallies(multiplayer, kirpich::GameRules{.wins = 5}, atlas, kRamp);
    ASSERT_EQ(slaves.size(), 1u);
    expectRun(slaves, 0, "3", 84, 124, kInk);
}

// Past four wins a player with an icon of their own has it in the first box alone, the tally's digits after it.
TEST(TwoPlayerNames, PastFourWinsTheIconStandsInTheFirstBox) {
    const render::TileAtlas atlas = standInAtlas();
    MultiplayerState        multiplayer;
    multiplayer.role      = SerialRole::MASTER;
    multiplayer.ourWins   = 6;
    multiplayer.theirWins = 0;
    const Sprites icons = render::ResultIcons({.master = side("a", true), .slave = side("b", true)}, multiplayer,
                                              kirpich::GameRules{.wins = 9}, uploaded(7), uploaded(8), atlas, kRamp);
    ASSERT_EQ(icons.size(), 1u) << "none for the side with no wins";
    EXPECT_EQ(icons[0].x, 56);
    EXPECT_EQ(icons[0].y, 120);
    EXPECT_EQ(icons[0].key.value, "2p-stamp-bottom-0");
}

// Past four wins the winner is named before WINS! at the rule's tally, and not at five.
TEST(TwoPlayerNames, TheWinnerIsNamedAtTheRulesTally) {
    const render::TileAtlas atlas = standInAtlas();
    MultiplayerState        multiplayer;
    multiplayer.role    = SerialRole::MASTER;
    multiplayer.ourWins = 5;
    const TwoPlayerSides sides{.master = side("dana")};
    EXPECT_EQ(render::ResultNames(sides, multiplayer, kirpich::GameRules{.wins = 7}, atlas, kRamp).size(), 4u);
    multiplayer.ourWins = 7;
    EXPECT_EQ(render::ResultNames(sides, multiplayer, kirpich::GameRules{.wins = 7}, atlas, kRamp).size(), 8u);
}
