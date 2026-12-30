// The achievements screen — behavioral tests over its logic (src/systems/achievements_screen.h) and
// its components (src/render/screens/achievements/).
//
// Device-free. The logic is pure state over the game aggregate, and the components are pure functions
// returning primitives, so the atlas here is a plain value with distinguishable handles rather than
// anything uploaded — the same way the background bridge is tested. The screen is the port's own, so
// every asserted value comes from its stated contract rather than from tetris.asm.

#include <gtest/gtest.h>

#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <span>
#include <string_view>
#include <variant>

#include <kirpich/action.h>
#include <kirpich/char_tile.h>
#include <kirpich/game_state.h>

#include "render/components/glyphs.h"
#include "render/components/page_arrows.h"
#include "render/screens/achievements/badge.h"
#include "render/screens/achievements/badge_grid.h"
#include "render/screens/achievements/badge_panel.h"
#include "render/screens/achievements/layout.h"
#include "render/screens/achievements/screen.h"
#include "render/screens/list/layout.h"
#include "render/screens/list/screen.h"
#include "render/screens/stats_pages/screen.h"
#include "render/screens/stats_pages/stats_pages.h"
#include "layer_test_support.h"
#include "retropp/input.h"
#include "state/settings.h"
#include "systems/achievements.h"
#include "systems/achievements_screen.h"
#include "systems/game_context.h"
#include "systems/game_state_dispatcher.h"
#include "systems/list_screen.h"
#include "systems/screen_stack.h"
#include "systems/settings_screen.h"
#include "systems/stats_screens.h"
#include "state/platform.h"

namespace {

using kirpich::Action;
using kirpich::AchievementId;
using kirpich::GameState;
using kirpich::render::TileAtlas;
using kirpich::systems::AchievementSection;
using kirpich::systems::GameContext;
using kirpich::systems::GameStateDispatcher;
using kirpich::systems::kAchievementSectionCount;

retropp::ActionSet actionSet(std::initializer_list<Action> as) {
    retropp::ActionSet s;
    for (const Action a : as) {
        s.set(retropp::actionId(a), true);
    }
    return s;
}

// A shade ramp the player might have chosen, away from the greyscale a build starts out drawing in.
constexpr std::uint8_t kPlayerRamp = 7;

// An atlas whose handles say which sheet and which ramp a resolved tile came from, so a palette
// choice is readable in a test without a device.
TileAtlas makeAtlas() {
    TileAtlas atlas{
        .font             = static_cast<retropp::AtlasId>(11),
        .copyrightTitle   = static_cast<retropp::AtlasId>(22),
        .gameplay         = static_cast<retropp::AtlasId>(33),
        .multiplayerBuran = static_cast<retropp::AtlasId>(44),
    };
    for (std::size_t ramp = 0; ramp < kirpich::render::kShadeRampCount; ++ramp) {
        const auto id = [ramp](int kind) {
            return static_cast<retropp::PaletteId>(1000 * kind + static_cast<int>(ramp));
        };
        atlas.palettes[ramp].font       = id(1);
        atlas.palettes[ramp].content    = id(2);
        atlas.palettes[ramp].fontDim    = id(3);
        atlas.palettes[ramp].fontSprite = id(4);
        atlas.palettes[ramp].sprite0    = id(5);
        atlas.palettes[ramp].sprite1    = id(6);
        atlas.palettes[ramp].fontSpriteDim = id(7);
        atlas.palettes[ramp].spriteDim     = id(8);
    }
    return atlas;
}

const TileAtlas kAtlas = makeAtlas();

// A screen sitting on its own state, ready to take a press.
GameContext openScreen(GameStateDispatcher& dispatcher) {
    GameContext game;
    kirpich::systems::openAchievementsScreen(game);
    dispatcher.tick(game, retropp::ActionSet{});
    return game;
}

void press(GameStateDispatcher& dispatcher, GameContext& game, Action action) {
    dispatcher.tick(game, retropp::ActionSet{});  // a released frame, so the next one is an edge
    dispatcher.tick(game, actionSet({action}));
}

std::span<const retropp::Sprite> spritesOf(const retropp::DrawLayer& layer) {
    return std::get<retropp::SpriteContent>(layer.content).sprites;
}

std::size_t sectionSize(AchievementSection section) {
    return kirpich::systems::achievementSectionBadgeCount(section);
}

// The last section, and its last badge - the far end of the whole walk.
AchievementSection lastSection() {
    return kirpich::systems::achievementSectionAt(
        static_cast<std::uint8_t>(kAchievementSectionCount - 1));
}

}  // namespace

// ── The logic ─────────────────────────────────────────────────────────────────────────────────────

TEST(AchievementsScreen, OpensOnTheFirstSectionAtItsFirstBadge) {
    GameStateDispatcher dispatcher;
    kirpich::systems::installAchievementsScreen(dispatcher);

    GameContext game = openScreen(dispatcher);

    EXPECT_EQ(game.flow.gameState, GameState::ACHIEVEMENTS);
    EXPECT_EQ(game.achievementScreen.section, 0);
    EXPECT_EQ(game.achievementScreen.cursor, 0);
    EXPECT_FALSE(game.achievementScreen.open) << "nothing is open until a badge is chosen";
}

TEST(AchievementsScreen, TheCursorWalksItsRowAndStopsAtBothEnds) {
    GameStateDispatcher dispatcher;
    kirpich::systems::installAchievementsScreen(dispatcher);
    GameContext game = openScreen(dispatcher);

    press(dispatcher, game, Action::MenuLeft);
    EXPECT_EQ(game.achievementScreen.cursor, 0) << "left from the first badge stays put";

    press(dispatcher, game, Action::MenuRight);
    EXPECT_EQ(game.achievementScreen.cursor, 1);
    press(dispatcher, game, Action::MenuRight);
    EXPECT_EQ(game.achievementScreen.cursor, 2);

    // The row is as wide as the grid, so the third badge is its end.
    press(dispatcher, game, Action::MenuRight);
    EXPECT_EQ(game.achievementScreen.cursor, 2) << "right stops at the row's end rather than wrapping";

    press(dispatcher, game, Action::MenuLeft);
    EXPECT_EQ(game.achievementScreen.cursor, 1);
}

TEST(AchievementsScreen, TheCursorWalksBetweenTheRowsOfASection) {
    GameStateDispatcher dispatcher;
    kirpich::systems::installAchievementsScreen(dispatcher);
    GameContext game = openScreen(dispatcher);

    ASSERT_GT(sectionSize(AchievementSection::ASCENT), kirpich::systems::kAchievementGridCols)
        << "this case needs a section with a second row";

    press(dispatcher, game, Action::MenuDown);
    EXPECT_EQ(game.achievementScreen.cursor, kirpich::systems::kAchievementGridCols);
    EXPECT_EQ(game.achievementScreen.section, 0) << "a row within the section is not a section turn";

    press(dispatcher, game, Action::MenuUp);
    EXPECT_EQ(game.achievementScreen.cursor, 0);
    EXPECT_EQ(game.achievementScreen.section, 0);
}

TEST(AchievementsScreen, WalkingOffTheBottomTurnsToTheNextSection) {
    GameStateDispatcher dispatcher;
    kirpich::systems::installAchievementsScreen(dispatcher);
    GameContext game = openScreen(dispatcher);

    // Walk down until the section changes: off the last row is the turn.
    const std::uint8_t from = game.achievementScreen.section;
    for (int step = 0; step < 8 && game.achievementScreen.section == from; ++step) {
        press(dispatcher, game, Action::MenuDown);
    }

    EXPECT_EQ(game.achievementScreen.section, from + 1) << "down off the last row turns the page";
    EXPECT_EQ(game.achievementScreen.cursor, 0) << "and lands on the first badge of the next section";
}

TEST(AchievementsScreen, WalkingOffTheTopKeepsItsColumnInTheRowAbove) {
    GameStateDispatcher dispatcher;
    kirpich::systems::installAchievementsScreen(dispatcher);
    GameContext game = openScreen(dispatcher);

    constexpr std::size_t kCols = kirpich::systems::kAchievementGridCols;

    // A column that is neither the first nor the last badge of the row it lands in. The last would
    // be indistinguishable from landing on the section's final badge, which is the behaviour this
    // case exists to rule out.
    constexpr std::size_t kColumn = 1;

    const std::size_t above   = sectionSize(AchievementSection::ASCENT);
    const std::size_t lastRow = (above - 1) / kCols;
    ASSERT_LT(lastRow * kCols + kColumn, above - 1)
        << "this case needs a column strictly inside the last row of the section above";

    // The second section's top row, one column in.
    game.achievementScreen.section = 1;
    game.achievementScreen.cursor  = static_cast<std::uint8_t>(kColumn);

    press(dispatcher, game, Action::MenuUp);

    EXPECT_EQ(game.achievementScreen.section, 0);
    EXPECT_EQ(game.achievementScreen.cursor, lastRow * kCols + kColumn)
        << "up lands in the last row of the section above, in the column it left";
}

TEST(AchievementsScreen, WalkingOffTheBottomKeepsItsColumnInTheRowBelow) {
    GameStateDispatcher dispatcher;
    kirpich::systems::installAchievementsScreen(dispatcher);
    GameContext game = openScreen(dispatcher);

    constexpr std::size_t kCols   = kirpich::systems::kAchievementGridCols;
    constexpr std::size_t kColumn = 2;

    const std::size_t here    = sectionSize(AchievementSection::ASCENT);
    const std::size_t lastRow = (here - 1) / kCols;
    ASSERT_LT(lastRow * kCols + kColumn, here)
        << "this case needs to start from that column in this section's last row";
    ASSERT_GT(sectionSize(AchievementSection::ENDURANCE), kColumn)
        << "this case needs the section below to reach that column in its first row";

    game.achievementScreen.section = 0;
    game.achievementScreen.cursor  = static_cast<std::uint8_t>(lastRow * kCols + kColumn);

    press(dispatcher, game, Action::MenuDown);

    EXPECT_EQ(game.achievementScreen.section, 1);
    EXPECT_EQ(game.achievementScreen.cursor, kColumn)
        << "down lands in the first row of the section below, in the column it left";
}

TEST(AchievementsScreen, AShorterRowClampsTheColumnToItsLastBadge) {
    GameStateDispatcher dispatcher;
    kirpich::systems::installAchievementsScreen(dispatcher);
    GameContext game = openScreen(dispatcher);

    constexpr std::size_t kCols   = kirpich::systems::kAchievementGridCols;
    constexpr std::size_t kColumn = 2;

    // A section whose last row stops short of that column: the cursor lands on the badge that is
    // there rather than past the end of the section.
    const std::size_t above   = sectionSize(AchievementSection::ENDURANCE);
    const std::size_t lastRow = (above - 1) / kCols;
    ASSERT_GE(lastRow * kCols + kColumn, above)
        << "this case needs the section above to have a short last row";
    ASSERT_GT(sectionSize(AchievementSection::THE_TETRIS), kColumn)
        << "this case needs to start from that column";

    game.achievementScreen.section = 2;
    game.achievementScreen.cursor  = static_cast<std::uint8_t>(kColumn);

    press(dispatcher, game, Action::MenuUp);

    EXPECT_EQ(game.achievementScreen.section, 1);
    EXPECT_EQ(game.achievementScreen.cursor, above - 1)
        << "the column clamps to the last badge in the row it arrives at";
}

TEST(AchievementsScreen, TheWholeWalkHasExactlyTwoEndStops) {
    GameStateDispatcher dispatcher;
    kirpich::systems::installAchievementsScreen(dispatcher);
    GameContext game = openScreen(dispatcher);

    // The very top: up from the first badge of the first section moves nothing.
    press(dispatcher, game, Action::MenuUp);
    EXPECT_EQ(game.achievementScreen.section, 0);
    EXPECT_EQ(game.achievementScreen.cursor, 0);

    // The very bottom: down from the last badge of the last section moves nothing.
    game.achievementScreen.section =
        static_cast<std::uint8_t>(kAchievementSectionCount - 1);
    game.achievementScreen.cursor =
        static_cast<std::uint8_t>(sectionSize(lastSection()) - 1);

    press(dispatcher, game, Action::MenuDown);
    EXPECT_EQ(game.achievementScreen.section, kAchievementSectionCount - 1);
    EXPECT_EQ(game.achievementScreen.cursor, sectionSize(lastSection()) - 1);
}

TEST(AchievementsScreen, ConfirmOpensTheBadgeUnderTheCursor) {
    GameStateDispatcher dispatcher;
    kirpich::systems::installAchievementsScreen(dispatcher);
    GameContext game = openScreen(dispatcher);

    press(dispatcher, game, Action::MenuRight);
    const AchievementId expected =
        kirpich::systems::achievementSectionBadge(AchievementSection::ASCENT, 1).id;

    press(dispatcher, game, Action::Confirm);

    EXPECT_TRUE(game.achievementScreen.open);
    EXPECT_EQ(game.achievementScreen.openId, expected) << "the badge opened is the one selected";
    EXPECT_EQ(game.flow.gameState, GameState::ACHIEVEMENTS) << "the panel is a gate, not a screen";
}

TEST(AchievementsScreen, BackClosesAnOpenBadgeAndLeavesTheCursorWhereItWas) {
    GameStateDispatcher dispatcher;
    kirpich::systems::installAchievementsScreen(dispatcher);
    GameContext game = openScreen(dispatcher);

    press(dispatcher, game, Action::MenuRight);
    press(dispatcher, game, Action::Confirm);
    ASSERT_TRUE(game.achievementScreen.open);

    press(dispatcher, game, Action::Back);

    EXPECT_FALSE(game.achievementScreen.open);
    EXPECT_EQ(game.achievementScreen.cursor, 1) << "it comes back to the badge just read";
    EXPECT_EQ(game.flow.gameState, GameState::ACHIEVEMENTS);
}

TEST(AchievementsScreen, TheGridIgnoresEverythingButBackWhileABadgeIsOpen) {
    GameStateDispatcher dispatcher;
    kirpich::systems::installAchievementsScreen(dispatcher);
    GameContext game = openScreen(dispatcher);

    press(dispatcher, game, Action::Confirm);
    ASSERT_TRUE(game.achievementScreen.open);

    const kirpich::AchievementScreenState before = game.achievementScreen;
    for (const Action a : {Action::MenuLeft, Action::MenuRight, Action::MenuUp, Action::MenuDown,
                           Action::Confirm}) {
        press(dispatcher, game, a);
    }
    EXPECT_EQ(game.achievementScreen, before) << "a press with a badge open moves nothing";
}

TEST(AchievementsScreen, BackOnTheGridLeavesTheScreen) {
    GameStateDispatcher dispatcher;
    kirpich::systems::installAchievementsScreen(dispatcher);

    GameContext game;
    game.flow.gameState = GameState::STATS_MENU;
    kirpich::systems::openAchievementsScreen(game);
    ASSERT_EQ(game.flow.gameState, GameState::ACHIEVEMENTS) << "entered at once";

    press(dispatcher, game, Action::Back);

    EXPECT_EQ(game.flow.gameState, GameState::STATS_MENU) << "B goes back where it came from";
}

// ── The components ────────────────────────────────────────────────────────────────────────────────

TEST(AchievementsScreen, TheScreenIsABackdropAndItsContent) {
    const kirpich::AchievementScreenState ui{};
    const kirpich::AchievementState       earned{};

    const kirpich::render::Layers layers =
        kirpich::render::AchievementsScreen(ui, earned, /*blinkOn=*/true, kAtlas, kPlayerRamp);

    ASSERT_EQ(layers.size(), 2u) << "a backdrop of tiles, and everything else over it";
    EXPECT_EQ(layers[0].z, 0);
    EXPECT_LT(layers[0].z, layers[1].z) << "the content draws over the backdrop";
    EXPECT_TRUE(std::holds_alternative<retropp::TileContent>(layers[0].content));
    EXPECT_TRUE(std::holds_alternative<retropp::SpriteContent>(layers[1].content));
}

TEST(AchievementsScreen, TheHeadingNamesTheSectionOnThePage) {
    const kirpich::AchievementState earned{};

    for (std::uint8_t section = 0; section < kAchievementSectionCount; ++section) {
        kirpich::AchievementScreenState ui{};
        ui.section = section;

        const kirpich::render::Layers layers =
            kirpich::render::AchievementsScreen(ui, earned, /*blinkOn=*/false, kAtlas, kPlayerRamp);

        const std::string_view title = kirpich::systems::achievementSectionTitle(
            kirpich::systems::achievementSectionAt(section));
        const kirpich::render::Sprites heading = kirpich::render::Glyphs(
            title, kirpich::render::kAchHeadingX, kirpich::render::kAchHeadingY,
            kirpich::render::kAchGlyphPitch, kAtlas, kPlayerRamp);

        ASSERT_FALSE(heading.empty()) << "section " << int{section} << " has no title";
        const std::span<const retropp::Sprite> content = spritesOf(layers[1]);
        ASSERT_GE(content.size(), heading.size());
        for (std::size_t i = 0; i < heading.size(); ++i) {
            EXPECT_EQ(content[i].tile, heading[i].tile) << "section " << int{section} << " glyph " << i;
            EXPECT_EQ(content[i].x, heading[i].x);
        }
    }
}

TEST(AchievementsScreen, TheGridIsTheSectionsOwnBadgesAndNoOthers) {
    const AchievementSection        section = AchievementSection::ASCENT;
    const kirpich::AchievementState earned{};

    const kirpich::render::Sprites grid =
        kirpich::render::BadgeGrid(section, earned, kAtlas, kPlayerRamp);

    kirpich::render::Sprites expected;
    for (std::size_t slot = 0; slot < sectionSize(section); ++slot) {
        const kirpich::render::Sprites badge = kirpich::render::AchievementBadge(
            kirpich::systems::achievementSectionBadge(section, slot).id,
            kirpich::render::achGridX(slot), kirpich::render::achGridY(slot),
            /*unlocked=*/false, kAtlas, kPlayerRamp);
        expected.insert(expected.end(), badge.begin(), badge.end());
    }

    ASSERT_EQ(grid.size(), expected.size());
    for (std::size_t i = 0; i < grid.size(); ++i) {
        EXPECT_EQ(grid[i].x, expected[i].x) << "sprite " << i;
        EXPECT_EQ(grid[i].y, expected[i].y) << "sprite " << i;
        EXPECT_EQ(grid[i].palette, expected[i].palette) << "sprite " << i;
    }
}

TEST(AchievementsScreen, AnOpenBadgeReplacesTheGridWithItsPanel) {
    const kirpich::AchievementState earned{};

    kirpich::AchievementScreenState grid{};
    kirpich::AchievementScreenState open{};
    open.open   = true;
    open.openId = kirpich::systems::achievementSectionBadge(AchievementSection::ASCENT, 0).id;

    const std::size_t gridSprites =
        spritesOf(kirpich::render::AchievementsScreen(grid, earned, false, kAtlas, kPlayerRamp)[1])
            .size();
    const std::size_t panelSprites =
        spritesOf(kirpich::render::AchievementsScreen(open, earned, false, kAtlas, kPlayerRamp)[1])
            .size();

    EXPECT_NE(gridSprites, panelSprites)
        << "the open badge's panel is drawn in place of the grid, not beside it";
}

TEST(AchievementsScreen, EarnedAndLockedBadgesDrawThroughDifferentPalettes) {
    const AchievementId id = kirpich::systems::achievementSectionBadge(AchievementSection::ASCENT, 0).id;

    const kirpich::render::Sprites locked =
        kirpich::render::AchievementBadge(id, 0, 0, /*unlocked=*/false, kAtlas, kPlayerRamp);
    const kirpich::render::Sprites earned =
        kirpich::render::AchievementBadge(id, 0, 0, /*unlocked=*/true, kAtlas, kPlayerRamp);

    ASSERT_FALSE(locked.empty());
    ASSERT_EQ(locked.size(), earned.size()) << "the same art either way - only the palette differs";
    EXPECT_NE(locked[0].palette, earned[0].palette);
    EXPECT_EQ(locked[0].tile, earned[0].tile) << "locking is not a different picture";
}

// A locked badge fades within the player's own ramp rather than falling back to a fixed one. Swept
// over every ramp, because the rule exists for the ramps whose darkest shade is black: on those, a
// locked badge drawn through some other ramp's black is the same black an earned one draws in, and
// the two are indistinguishable on screen. Fading cannot collide that way at any ramp.
TEST(AchievementsScreen, ALockedBadgeFadesWithinThePlayersOwnRamp) {
    const AchievementId id = kirpich::systems::achievementSectionBadge(AchievementSection::ASCENT, 0).id;

    for (std::uint8_t ramp = 0; ramp < kirpich::render::kShadeRampCount; ++ramp) {
        const kirpich::render::Sprites locked =
            kirpich::render::AchievementBadge(id, 0, 0, /*unlocked=*/false, kAtlas, ramp);
        const kirpich::render::Sprites earned =
            kirpich::render::AchievementBadge(id, 0, 0, /*unlocked=*/true, kAtlas, ramp);

        ASSERT_FALSE(locked.empty());
        EXPECT_EQ(locked[0].palette,
                  kirpich::render::resolveDimSpriteTile(0x30, kirpich::TileSheet::GAMEPLAY, kAtlas,
                                                        ramp)
                      .palette)
            << "locked draws through this ramp's own dim palette, ramp " << int{ramp};
        EXPECT_NE(locked[0].palette, earned[0].palette)
            << "and is never the palette an earned one draws in, ramp " << int{ramp};
    }

    // Two different ramps give a locked badge two different palettes - it follows the player's
    // choice rather than ignoring it.
    const kirpich::render::Sprites atTwo =
        kirpich::render::AchievementBadge(id, 0, 0, /*unlocked=*/false, kAtlas, /*ramp=*/2);
    const kirpich::render::Sprites atNine =
        kirpich::render::AchievementBadge(id, 0, 0, /*unlocked=*/false, kAtlas, /*ramp=*/9);
    EXPECT_NE(atTwo[0].palette, atNine[0].palette);
}

// The cursor is drawn around the badge, not into it: what is selected keeps its own colours, so a
// grid reads the same however it is being walked.
TEST(AchievementsScreen, TheCursorIsBracketsAroundTheBadgeAndLeavesItAlone) {
    const kirpich::AchievementState earned{};

    kirpich::AchievementScreenState first{};
    kirpich::AchievementScreenState second{};
    second.cursor = 1;

    const kirpich::render::Layers on =
        kirpich::render::AchievementsScreen(first, earned, /*blinkOn=*/true, kAtlas, kPlayerRamp);
    const kirpich::render::Layers moved =
        kirpich::render::AchievementsScreen(second, earned, /*blinkOn=*/true, kAtlas, kPlayerRamp);

    // The badges are identical wherever the cursor is - it changes none of them.
    const std::span<const retropp::Sprite> a = spritesOf(on[1]);
    const std::span<const retropp::Sprite> b = spritesOf(moved[1]);
    ASSERT_EQ(a.size(), b.size());
    for (std::size_t i = 0; i < a.size(); ++i) {
        EXPECT_EQ(a[i].palette, b[i].palette) << "sprite " << i << " changed with the cursor";
        EXPECT_EQ(a[i].tile, b[i].tile) << "sprite " << i << " changed with the cursor";
    }

    // The brackets are what moved.
    ASSERT_FALSE(on[1].regions.empty()) << "the cursor draws nothing";
    ASSERT_EQ(on[1].regions.size(), moved[1].regions.size());
    EXPECT_NE(on[1].regions.front().shape.points, moved[1].regions.front().shape.points)
        << "the brackets did not follow the cursor";
}

TEST(AchievementsScreen, TheCursorBlinksAndIsGoneWhileABadgeIsOpen) {
    const kirpich::AchievementState earned{};
    kirpich::AchievementScreenState ui{};

    EXPECT_FALSE(
        kirpich::render::AchievementsScreen(ui, earned, /*blinkOn=*/true, kAtlas, kPlayerRamp)[1]
            .regions.empty());
    EXPECT_TRUE(
        kirpich::render::AchievementsScreen(ui, earned, /*blinkOn=*/false, kAtlas, kPlayerRamp)[1]
            .regions.empty())
        << "it blinks with every other cursor in the game";

    ui.open = true;
    EXPECT_TRUE(
        kirpich::render::AchievementsScreen(ui, earned, /*blinkOn=*/true, kAtlas, kPlayerRamp)[1]
            .regions.empty())
        << "there is nothing to select while a badge is open";
}

// Every achievement has both a title and a description, and both are spellable. The font has the
// letters, the digits, a period and a hyphen and nothing else, so a comma or an apostrophe would go
// silently missing on the panel rather than failing anywhere.
TEST(AchievementsScreen, EveryAchievementHasATitleAndADescriptionTheFontCanSpell) {
    const auto spellable = [](std::string_view text) {
        for (const char c : text) {
            const bool ok = (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '.' ||
                            c == '-' || c == ' ';
            if (!ok) return false;
        }
        return true;
    };

    for (const kirpich::systems::AchievementDef& def : kirpich::systems::achievementSet()) {
        const std::size_t index = kirpich::achievementIndex(def.id);
        EXPECT_FALSE(def.title.empty()) << "achievement " << index << " has no title";
        EXPECT_FALSE(def.description.empty()) << "achievement " << index << " has no description";
        EXPECT_TRUE(spellable(def.title)) << "title of " << index << ": " << def.title;
        EXPECT_TRUE(spellable(def.description)) << "description of " << index << ": " << def.description;
    }
}

// An opened badge shows what it is called and what it asks for.
TEST(AchievementsScreen, AnOpenBadgeShowsItsTitleAndItsDescription) {
    const kirpich::systems::AchievementDef& def =
        kirpich::systems::achievementSectionBadge(AchievementSection::ASCENT, 0);
    ASSERT_FALSE(def.hidden) << "this case needs one that is readable while still locked";

    kirpich::AchievementState earned{};
    const kirpich::render::Sprites panel =
        kirpich::render::BadgePanel(def.id, earned, kAtlas, kPlayerRamp);

    const kirpich::render::Sprites title =
        kirpich::render::Glyphs(def.title, kirpich::render::kAchPanelTextX,
                                kirpich::render::kAchPanelTitleY, kirpich::render::kAchGlyphPitch,
                                kAtlas, kPlayerRamp);
    ASSERT_FALSE(title.empty());

    const auto carries = [&panel](const retropp::Sprite& glyph) {
        for (const retropp::Sprite& s : panel) {
            if (s.tile == glyph.tile && s.x == glyph.x && s.y == glyph.y) return true;
        }
        return false;
    };
    for (const retropp::Sprite& glyph : title) {
        EXPECT_TRUE(carries(glyph)) << "the panel does not draw its title";
    }

    // And the description, whose first line starts below the title.
    const kirpich::render::Sprites firstLine = kirpich::render::Glyphs(
        def.description.substr(0, std::min<std::size_t>(def.description.size(),
                                                        kirpich::render::kAchPanelTextCells)),
        kirpich::render::kAchPanelTextX, kirpich::render::kAchPanelDescY,
        kirpich::render::kAchGlyphPitch, kAtlas, kPlayerRamp);
    ASSERT_FALSE(firstLine.empty());
    EXPECT_TRUE(carries(firstLine.front())) << "the panel does not draw its description";
}

TEST(AchievementsScreen, AHiddenLockedBadgeSaysNothingUntilItIsEarned) {
    const std::span<const kirpich::systems::AchievementDef> set = kirpich::systems::achievementSet();
    const kirpich::systems::AchievementDef*                 hidden = nullptr;
    for (const kirpich::systems::AchievementDef& def : set) {
        if (def.hidden) {
            hidden = &def;
            break;
        }
    }
    ASSERT_NE(hidden, nullptr) << "the set is meant to carry hidden achievements";

    kirpich::AchievementState earned{};

    // The real title, drawn where a panel puts its title.
    const kirpich::render::Sprites realTitle = kirpich::render::Glyphs(
        hidden->title, kirpich::render::kAchPanelTextX, kirpich::render::kAchPanelTitleY,
        kirpich::render::kAchGlyphPitch, kAtlas, kPlayerRamp);
    ASSERT_FALSE(realTitle.empty());

    const auto carries = [](const kirpich::render::Sprites& panel, const retropp::Sprite& glyph) {
        for (const retropp::Sprite& s : panel) {
            if (s.tile == glyph.tile && s.x == glyph.x && s.y == glyph.y) return true;
        }
        return false;
    };

    // Still locked: it says there is something here without saying what.
    const kirpich::render::Sprites secret =
        kirpich::render::BadgePanel(hidden->id, earned, kAtlas, kPlayerRamp);
    const kirpich::render::Sprites badgeAlone = kirpich::render::AchievementBadge(
        hidden->id, kirpich::render::kAchPanelBadgeX, kirpich::render::kAchPanelBadgeY,
        /*unlocked=*/false, kAtlas, kPlayerRamp);

    EXPECT_GT(secret.size(), badgeAlone.size())
        << "a hidden badge still says something - a page with only art reads as broken";
    EXPECT_FALSE(carries(secret, realTitle.front()))
        << "but it does not give away the title it is hiding";

    // Earned: the real title appears.
    earned.unlocked[kirpich::achievementIndex(hidden->id)].unlocked = true;
    const kirpich::render::Sprites told =
        kirpich::render::BadgePanel(hidden->id, earned, kAtlas, kPlayerRamp);
    EXPECT_TRUE(carries(told, realTitle.front())) << "earning it reveals what it was";
}

// ── Where the count is shown ──────────────────────────────────────────────────────────────────────

namespace {

// Earn the first `n` of the set.
void earnFirst(GameContext& game, std::size_t n) {
    for (std::size_t i = 0; i < n; ++i) {
        game.achievements.unlocked[i].unlocked = true;
    }
}

}  // namespace

TEST(AchievementsScreen, TheChooserRowSaysHowManyHaveBeenEarned) {
    kirpich::Settings   settings;
    GameStateDispatcher dispatcher;
    kirpich::systems::installStatsScreens(dispatcher, settings, {},
                                          kirpich::systems::SettingsWiring{});

    GameContext game;
    earnFirst(game, 3);
    kirpich::systems::openStatsMenu(game);
    dispatcher.tick(game, retropp::ActionSet{});

    // The achievements row is the sixth, and the count sits one cell past the word.
    const std::size_t offset = static_cast<std::size_t>(kirpich::systems::StatsBranch::ACHIEVEMENTS);
    const auto        layers = kirpich::render::ListScreen(
        game.screens, game, kirpich::systems::listWiringFor(GameState::STATS_MENU), true, kAtlas, kPlayerRamp);
    EXPECT_TRUE(layer_test::has(layer_test::contentOf(layers),
                                kirpich::render::Glyphs("achievements 3", kirpich::render::list_screen::kTextX,
                                                        kirpich::render::list_screen::rowY(offset), 8, kAtlas,
                                                        kPlayerRamp)))
        << "the row does not carry how many are earned";
}

TEST(AchievementsScreen, TheAllTimePageSaysHowMuchOfTheSetIsEarned) {
    GameContext game;
    earnFirst(game, 3);
    game.screens.statsBranch = static_cast<std::uint8_t>(kirpich::systems::StatsBranch::ALL_TIME);
    game.screens.statsFilter = kirpich::StatFilter{};
    game.screens.statsPage   = 0;

    // The label, and the figure of two parts ending at the column every value on the page ends at.
    // The whole word, not its first letter: the label has to name what is being counted, and a page
    // of durations and rounds gives "earned" no subject.
    const std::size_t line    = kirpich::systems::kStatsModeFirstLine + 4;
    const auto        sprites = layer_test::contentOf(kirpich::render::StatsPagesScreen(
        game.screens, game.stats, kirpich::systems::achievementsUnlocked(game), kirpich::systems::achievementsTotal(),
        true, kAtlas, kPlayerRamp));
    const auto at = [&](std::string_view text, std::size_t col) {
        return layer_test::has(sprites, kirpich::render::Glyphs(text, static_cast<int>(col) * 8,
                                                                static_cast<int>(line) * 8, 8, kAtlas, kPlayerRamp));
    };
    EXPECT_TRUE(at("achieved", kirpich::systems::kStatsLabelCol)) << "the label";

    const std::string_view expected = "3-36";
    EXPECT_TRUE(at(expected, kirpich::systems::kStatsValueEndCol - expected.size() + 1))
        << "the whole set's size is the second half of the figure";
}

// Opening the screen leaves the object buffer as it found it: the screen is drawn as layers, and the title
// screen's objects under the statistics tree are the title screen's to keep.
TEST(AchievementsScreen, OpeningLeavesTheObjectBufferAlone) {
    GameStateDispatcher dispatcher;
    kirpich::systems::installAchievementsScreen(dispatcher);
    GameContext game;
    game.engine.oam[3]   = kirpich::OamEntry{.y = 0x50, .x = 0x20, .tile = 0x2C};
    const auto oamBefore = game.engine.oam;

    kirpich::systems::openAchievementsScreen(game);
    dispatcher.tick(game, retropp::ActionSet{});
    ASSERT_EQ(game.flow.gameState, GameState::ACHIEVEMENTS);
    EXPECT_EQ(game.engine.oam, oamBefore);
}

// The same achievement drawn in the grid and again on its own panel is two objects, not one moved.
// Keyed alike, the engine reconciles them and eases the grid badge across the screen into the panel
// when a badge is opened - a badge that slides into place instead of appearing there.
TEST(AchievementsScreen, AGridBadgeAndAPanelBadgeAreDifferentObjects) {
    const AchievementId id =
        kirpich::systems::achievementSectionBadge(AchievementSection::ASCENT, 0).id;

    const kirpich::render::Sprites inGrid = kirpich::render::AchievementBadge(
        id, kirpich::render::achGridX(0), kirpich::render::achGridY(0), /*unlocked=*/false, kAtlas,
        kPlayerRamp);
    const kirpich::render::Sprites onPanel = kirpich::render::AchievementBadge(
        id, kirpich::render::kAchPanelBadgeX, kirpich::render::kAchPanelBadgeY, /*unlocked=*/false,
        kAtlas, kPlayerRamp);

    ASSERT_FALSE(inGrid.empty());
    ASSERT_EQ(inGrid.size(), onPanel.size());
    for (std::size_t i = 0; i < inGrid.size(); ++i) {
        EXPECT_NE(inGrid[i].key, onPanel[i].key)
            << "part " << i << " carries the same name in both places";
    }
}

// And within one frame no two objects share a name at all, which is what the renderer requires.
TEST(AchievementsScreen, NoTwoObjectsInAFrameShareAName) {
    const kirpich::AchievementState earned{};

    for (std::uint8_t section = 0; section < kAchievementSectionCount; ++section) {
        for (const bool open : {false, true}) {
            kirpich::AchievementScreenState ui{};
            ui.section = section;
            ui.open    = open;
            ui.openId  = kirpich::systems::achievementSectionBadge(
                            kirpich::systems::achievementSectionAt(section), 0)
                            .id;

            const kirpich::render::Layers layers = kirpich::render::AchievementsScreen(
                ui, earned, /*blinkOn=*/true, kAtlas, kPlayerRamp);

            std::vector<retropp::ObjectKey> keys;
            for (const retropp::Sprite& s : spritesOf(layers[1])) {
                keys.push_back(s.key);
            }
            for (std::size_t i = 0; i < keys.size(); ++i) {
                for (std::size_t j = i + 1; j < keys.size(); ++j) {
                    EXPECT_NE(keys[i], keys[j])
                        << "section " << int{section} << (open ? " panel" : " grid")
                        << ": two objects share a name";
                }
            }
        }
    }
}

TEST(AchievementsScreen, TheScreenIsShownOnItsOwnStateAndNoOther) {
    EXPECT_TRUE(kirpich::render::achievementScreenShown(GameState::ACHIEVEMENTS));
    for (const GameState s : {GameState::STATS_MENU,
                              GameState::STATS_PAGE, GameState::NORMAL_GAMEPLAY,
                              GameState::TITLE_SCREEN, GameState::SETTINGS}) {
        EXPECT_FALSE(kirpich::render::achievementScreenShown(s)) << "state " << int(s);
    }
}

// ── The mouse ─────────────────────────────────────────────────────────────────────────────────────

namespace {

kirpich::systems::PointerState moveTo(int x, int y) {
    return {.cursor = {x, y}, .onScreen = true, .moved = true};
}

kirpich::systems::PointerState clickAt(int x, int y) {
    return {.cursor = {x, y}, .onScreen = true, .moved = true, .clicked = true};
}

// One frame of the screen with the mouse doing `mouse` and nothing pressed.
void mouseFrame(GameContext& game, kirpich::systems::PointerState mouse) {
    game.joypad.pressed = retropp::ActionSet{};
    game.joypad.held    = retropp::ActionSet{};
    game.audioCues      = kirpich::systems::AudioCues{};
    game.joypad.pointer = mouse;
    kirpich::systems::achievementsScreen(game);
}

// The screen opened from the chooser, so leaving has somewhere to go.
GameContext openFromChooser() {
    GameContext game;
    game.flow.gameState = GameState::STATS_MENU;
    kirpich::systems::openAchievementsScreen(game);
    return game;
}

kirpich::render::Sprites drawn(const kirpich::AchievementScreenState& ui) {
    return layer_test::contentOf(
        kirpich::render::AchievementsScreen(ui, kirpich::AchievementState{}, true, kAtlas, kPlayerRamp));
}

constexpr int kUpArrowX   = kirpich::render::kPageArrowX;
constexpr int kUpArrowY   = kirpich::render::kPageUpArrowY;
constexpr int kDownArrowY = kirpich::render::kPageDownArrowY;

}  // namespace

// The back arrow is drawn while the mouse is over the picture, over the grid and over an open badge alike; the screen
// finds the mouse as it opens, and from its first move after.
TEST(AchievementsScreen, TheBackArrowIsDrawnWhileTheMouseIsHere) {
    EXPECT_FALSE(layer_test::keyed(drawn({}), "back-button"));
    EXPECT_TRUE(layer_test::keyed(drawn({.mouseHere = true}), "back-button"));
    EXPECT_TRUE(layer_test::keyed(drawn({.open = true, .mouseHere = true}), "back-button"));

    GameContext opened;
    opened.joypad.pointer = {.cursor = {60, 100}, .onScreen = true};
    kirpich::systems::openAchievementsScreen(opened);
    EXPECT_TRUE(opened.achievementScreen.mouseHere);

    GameContext game = openFromChooser();
    ASSERT_EQ(game.achievementScreen.mouseHere, kirpich::kFingerIsThePointer) << "a finger is here from the opening";
    mouseFrame(game, moveTo(70, 130));
    EXPECT_TRUE(game.achievementScreen.mouseHere);
}

// The grid draws the up arrow above the heading where a section precedes and the down arrow below the grid where one
// follows; an open badge draws neither.
TEST(AchievementsScreen, ThePageArrowsStandWhereThereIsASectionThatWay) {
    const auto first = drawn({.section = 0});
    EXPECT_FALSE(layer_test::keyed(first, "ach-up"));
    EXPECT_TRUE(layer_test::keyed(first, "ach-down"));
    const auto middle = drawn({.section = 4});
    EXPECT_TRUE(layer_test::keyed(middle, "ach-up") && layer_test::keyed(middle, "ach-down"));
    const auto last = drawn({.section = static_cast<std::uint8_t>(kAchievementSectionCount - 1)});
    EXPECT_TRUE(layer_test::keyed(last, "ach-up"));
    EXPECT_FALSE(layer_test::keyed(last, "ach-down"));
    const auto open = drawn({.section = 4, .open = true});
    EXPECT_FALSE(layer_test::keyed(open, "ach-up") || layer_test::keyed(open, "ach-down"));
    EXPECT_TRUE(layer_test::anyAt(middle, kUpArrowX, kUpArrowY) && layer_test::anyAt(middle, kUpArrowX, kDownArrowY))
        << "where every screen stands its page arrows";
}

// Moving onto a badge puts the cursor on it, shown; a click on one opens it. Nothing past the section's badges moves
// the cursor.
TEST(AchievementsScreen, TheMouseMovesTheCursorOntoABadgeAndAClickOpensIt) {
    GameContext game = openFromChooser();
    const std::size_t count = sectionSize(AchievementSection::ASCENT);
    ASSERT_GE(count, 5u);
    mouseFrame(game, moveTo(kirpich::render::achGridX(4) + 4, kirpich::render::achGridY(4) + 4));
    EXPECT_EQ(game.achievementScreen.cursor, 4);
    EXPECT_TRUE(game.screens.cursorVisible);
    EXPECT_FALSE(game.achievementScreen.open);

    mouseFrame(game, clickAt(kirpich::render::achGridX(1), kirpich::render::achGridY(1)));
    EXPECT_EQ(game.achievementScreen.cursor, 1);
    EXPECT_TRUE(game.achievementScreen.open);
    EXPECT_EQ(game.achievementScreen.openId, kirpich::systems::achievementSectionBadge(AchievementSection::ASCENT, 1).id);
    EXPECT_EQ(game.audioCues.square, kirpich::SquareSfxId::CHANGE_SCREEN);
}

// A click on the down arrow turns to the next section and on the up arrow to the one before, as Down on the bottom row
// and Up on the top row do; a click on an arrow not drawn does nothing.
TEST(AchievementsScreen, AClickOnAPageArrowTurnsTheSection) {
    GameContext game = openFromChooser();
    mouseFrame(game, clickAt(kUpArrowX, kUpArrowY));
    EXPECT_EQ(game.achievementScreen.section, 0) << "nothing above the first";
    EXPECT_EQ(game.audioCues.square, kirpich::SquareSfxId::NONE);

    mouseFrame(game, clickAt(kUpArrowX + 7, kDownArrowY + 7));
    EXPECT_EQ(game.achievementScreen.section, 1);
    EXPECT_EQ(game.audioCues.square, kirpich::SquareSfxId::TINK);
    mouseFrame(game, clickAt(kUpArrowX, kUpArrowY));
    EXPECT_EQ(game.achievementScreen.section, 0);
    EXPECT_EQ(game.flow.gameState, GameState::ACHIEVEMENTS);

    game.achievementScreen.section = static_cast<std::uint8_t>(kAchievementSectionCount - 1);
    mouseFrame(game, clickAt(kUpArrowX, kDownArrowY));
    EXPECT_EQ(game.achievementScreen.section, kAchievementSectionCount - 1) << "nothing below the last";
}

// The back arrow and the right button leave for the screen that opened this one, as B does.
TEST(AchievementsScreen, TheMouseLeavesByTheBackArrowOrTheRightButton) {
    for (const kirpich::systems::PointerState mouse :
         {clickAt(6, 6), kirpich::systems::PointerState{.cursor = {100, 100}, .onScreen = true, .rightClicked = true}}) {
        GameContext game = openFromChooser();
        mouseFrame(game, mouse);
        EXPECT_EQ(game.flow.gameState, GameState::STATS_MENU) << mouse.cursor.x;
        EXPECT_EQ(game.audioCues.square, kirpich::SquareSfxId::CHANGE_SCREEN);
    }
}

// With a badge open, a click anywhere - the back arrow included - and the right button close it, the screen staying up
// and the cursor where it was.
TEST(AchievementsScreen, AClickOrTheRightButtonClosesAnOpenBadge) {
    for (const kirpich::systems::PointerState mouse :
         {clickAt(100, 100), clickAt(6, 6), kirpich::systems::PointerState{.cursor = {100, 100}, .onScreen = true,
                                                                            .rightClicked = true}}) {
        GameContext game = openFromChooser();
        mouseFrame(game, clickAt(kirpich::render::achGridX(2), kirpich::render::achGridY(2)));
        ASSERT_TRUE(game.achievementScreen.open);
        mouseFrame(game, mouse);
        EXPECT_FALSE(game.achievementScreen.open) << mouse.cursor.x;
        EXPECT_EQ(game.flow.gameState, GameState::ACHIEVEMENTS);
        EXPECT_EQ(game.achievementScreen.cursor, 2);
    }
}
