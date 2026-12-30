// The paused screen's words for the mouse - behavioral tests over the PAUSE message's and the settings hint's words
// (systems::stampPauseMessage, stampSettingsHint), the one-player paused field drawn over the map
// (src/render/mouse_pause_field.h), the two-player pause's field (src/render/two_player_pause.h), and the pause's
// mouse (systems::handleStartSelect).
//
// Device-free: the atlas has distinguishable handles, and the mouse is a plain value.

#include <gtest/gtest.h>

#include <cstddef>
#include <cstdint>
#include <string_view>
#include <variant>
#include <vector>

#include <kirpich/action.h>
#include <kirpich/char_tile.h>
#include <kirpich/game_state.h>

#include "data/charmap.h"  // encodeCharmapText
#include "render/mouse_pause_field.h"
#include "render/tile_atlas.h"
#include "render/two_player_pause.h"
#include "retropp/input.h"
#include "state/display_state.h"
#include "systems/game_context.h"
#include "systems/gameplay.h"
#include "state/platform.h"

namespace {

using kirpich::GameState;
using kirpich::systems::GameContext;
namespace render = kirpich::render;
namespace sys    = kirpich::systems;

render::TileAtlas makeAtlas() {
    render::TileAtlas atlas{
        .font           = static_cast<retropp::AtlasId>(11),
        .copyrightTitle = static_cast<retropp::AtlasId>(22),
        .gameplay       = static_cast<retropp::AtlasId>(33),
    };
    atlas.palettes[0].font    = static_cast<retropp::PaletteId>(1);
    atlas.palettes[0].content = static_cast<retropp::PaletteId>(2);
    return atlas;
}

const render::TileAtlas kAtlas = makeAtlas();

constexpr auto        kSpace     = static_cast<std::uint8_t>(kirpich::CharTile::SPACE);
constexpr std::size_t kHintRow   = 14;
constexpr std::size_t kFieldCol  = 2;   // the field's first column
constexpr std::size_t kFieldCols = 10;

// A row of the field's ten columns as tiles: `words` from column `at` of the field, spaces elsewhere.
std::vector<std::uint8_t> fieldRow(std::string_view words, std::size_t at) {
    std::vector<std::uint8_t> row(kFieldCols, kSpace);
    const auto glyphs = kirpich::encodeCharmapText(words);
    for (std::size_t i = 0; i < glyphs->size(); ++i) {
        row[at + i] = static_cast<std::uint8_t>((*glyphs)[i]);
    }
    return row;
}

std::vector<std::uint8_t> mapRow(const kirpich::BackgroundMap& map, std::size_t row) {
    return {map[row].begin() + kFieldCol, map[row].begin() + kFieldCol + kFieldCols};
}

void expectTile(const retropp::TileCell& cell, std::uint8_t tile, std::size_t index) {
    const render::ResolvedTile want = render::resolveTile(tile, kirpich::TileSheet::GAMEPLAY, kAtlas, 0);
    EXPECT_EQ(cell.atlas, want.atlas) << "cell " << index;
    EXPECT_EQ(cell.tile, want.cell) << "cell " << index;
    EXPECT_EQ(cell.palette, want.palette) << "cell " << index;
}

kirpich::BackgroundMap blankMap() {
    kirpich::BackgroundMap map{};
    for (auto& row : map) row.fill(kSpace);
    return map;
}

// A one-player round, paused on its paused screen.
GameContext pausedRound() {
    GameContext game;
    game.flow.gameState     = GameState::NORMAL_GAMEPLAY;
    game.flow.paused        = true;
    game.display.displayed  = kirpich::DisplayedMap::SECOND;
    return game;
}

sys::PointerState clickAt(int x, int y) {
    return {.cursor = {x, y}, .onScreen = true, .moved = true, .clicked = true};
}

}  // namespace

// The button's words stand where they always have, "hit a" over "settings"; the mouse's first line is "click
// here", across the field's ten columns, over the same "settings".
TEST(PauseSettingsHint, TheWordsNameTheButtonOrSayToClick) {
    kirpich::BackgroundMap button = blankMap();
    sys::stampSettingsHint(button);
    EXPECT_EQ(mapRow(button, kHintRow), fieldRow("hit a", 2));
    EXPECT_EQ(mapRow(button, kHintRow + 1), fieldRow("settings", 1));

    kirpich::BackgroundMap mouse = blankMap();
    sys::stampSettingsHint(mouse, /*mouseHere=*/true);
    EXPECT_EQ(mapRow(mouse, kHintRow), fieldRow("click here", 0));
    EXPECT_EQ(mapRow(mouse, kHintRow + 1), fieldRow("settings", 1));
}

// The two-player pause's field carries the mouse's line while the mouse is here, and the button's otherwise.
TEST(PauseSettingsHint, TheTwoPlayerPauseSaysToClickWhileTheMouseIsHere) {
    const render::Cells mouse  = render::PausedField(true, false, /*mouseHere=*/true, kAtlas, 0);
    const render::Cells button = render::PausedField(true, false, /*mouseHere=*/false, kAtlas, 0);
    const auto clickHere = fieldRow("click here", 0);
    const auto hitA      = fieldRow("hit a", 2);
    for (std::size_t col = 0; col < kFieldCols; ++col) {
        expectTile(mouse[kHintRow * kFieldCols + col], clickHere[col], col);
        expectTile(button[kHintRow * kFieldCols + col], hitA[col], col);
    }
    // The message's first word too: "click" where the button's form has "hit".
    const auto click = fieldRow("click", 2);
    const auto hit   = fieldRow("hit", 3);
    for (std::size_t col = 0; col < kFieldCols; ++col) {
        expectTile(mouse[3 * kFieldCols + col], click[col], col);
        expectTile(button[3 * kFieldCols + col], hit[col], col);
    }
}

// The one-player paused field for the mouse: the field's ten columns by eighteen rows, placed over the field, the
// two-player pause's field with the mouse's words - the message's "click" over "here", the hint's "click here".
TEST(PauseSettingsHint, TheOnePlayerFieldIsThePausedFieldWithTheMousesWords) {
    const retropp::DrawLayer layer = render::MousePauseField(kAtlas, 0);
    EXPECT_EQ(layer.key.value, "pause-field");
    EXPECT_EQ(layer.scroll.x, -16);
    EXPECT_EQ(layer.scroll.y, 0);
    const auto& content = std::get<retropp::TileContent>(layer.content);
    EXPECT_EQ(content.widthInTiles, 10);
    EXPECT_EQ(content.heightInTiles, 18);
    const render::Cells want = render::PausedField(true, false, /*mouseHere=*/true, kAtlas, 0);
    ASSERT_EQ(content.cells.size(), want.size());
    for (std::size_t i = 0; i < want.size(); ++i) {
        EXPECT_EQ(content.cells[i].tile, want[i].tile) << "cell " << i;
    }
    const auto clickHere = fieldRow("click here", 0);
    for (std::size_t col = 0; col < kFieldCols; ++col) {
        expectTile(content.cells[kHintRow * kFieldCols + col], clickHere[col], col);
    }
}

// The field is up on a paused one-player round's paused screen with the mouse here, and nowhere else.
TEST(PauseSettingsHint, TheOnePlayerFieldIsUpOnlyOnThePausedScreenWithTheMouse) {
    GameContext game = pausedRound();
    game.screens.pauseMouseHere = true;
    EXPECT_TRUE(render::mousePauseFieldShown(game));

    GameContext still = game;
    still.screens.pauseMouseHere = false;
    EXPECT_FALSE(render::mousePauseFieldShown(still)) << "no mouse";
    GameContext playing = game;
    playing.flow.paused = false;
    EXPECT_FALSE(render::mousePauseFieldShown(playing)) << "not paused";
    GameContext firstMap = game;
    firstMap.display.displayed = kirpich::DisplayedMap::FIRST;
    EXPECT_FALSE(render::mousePauseFieldShown(firstMap)) << "not the paused screen";
    GameContext settings = game;
    settings.flow.gameState = GameState::SETTINGS;
    EXPECT_FALSE(render::mousePauseFieldShown(settings)) << "the settings screen over the pause";
    GameContext twoPlayer = game;
    twoPlayer.flow.gameState            = GameState::TWO_PLAYER_GAME;
    twoPlayer.multiplayer.isMultiplayer = true;
    EXPECT_FALSE(render::mousePauseFieldShown(twoPlayer)) << "a two-player pause draws its own";
}

// The PAUSE message's words: the cartridge's "hit" and "start" over their rules, or the mouse's "click" over five
// dots and "here" over four, each centered in the message's eight columns, with "to continue game" left as it is.
TEST(PauseSettingsHint, TheMessageSaysToClickWhileTheMouseIsHere) {
    kirpich::BackgroundMap button = blankMap();
    sys::stampPauseMessage(button);
    kirpich::BackgroundMap mouse = blankMap();
    sys::stampPauseMessage(mouse, /*mouseHere=*/true);

    constexpr auto kDot   = std::uint8_t{0x29};
    const auto     dots   = [](std::size_t at, std::size_t n) {
        std::vector<std::uint8_t> row(kFieldCols, kSpace);
        for (std::size_t i = 0; i < n; ++i) row[at + i] = kDot;
        return row;
    };
    // The message's columns are the field's from its second: its eight columns are the field's 1 to 8.
    EXPECT_EQ(mapRow(mouse, 3), fieldRow("click", 2));
    EXPECT_EQ(mapRow(mouse, 4), dots(2, 5));
    EXPECT_EQ(mapRow(mouse, 5), fieldRow("here", 3));
    EXPECT_EQ(mapRow(mouse, 6), dots(3, 4));
    EXPECT_EQ(mapRow(button, 3), fieldRow("hit", 3)) << "the cartridge's own";
    EXPECT_EQ(mapRow(button, 5), fieldRow("start", 2));
    for (std::size_t row = 7; row < 13; ++row) {
        EXPECT_EQ(mapRow(mouse, row), mapRow(button, row)) << "row " << row << ": to continue game";
    }
}

// A left click on the PAUSE message, while paused, continues the round as Start does; on a two-player round only
// on the copy that paused, as Start.
TEST(PauseSettingsHint, AClickOnTheMessageContinues) {
    GameContext game = pausedRound();
    game.joypad.pointer = clickAt(50, 40);
    EXPECT_TRUE(sys::handleStartSelect(game));
    EXPECT_FALSE(game.flow.paused);
    EXPECT_EQ(game.flow.gameState, GameState::NORMAL_GAMEPLAY);

    for (const retropp::Vec2i at : {retropp::Vec2i{16, 24}, {95, 103}}) {
        GameContext edge = pausedRound();
        edge.joypad.pointer = clickAt(at.x, at.y);
        (void)sys::handleStartSelect(edge);
        EXPECT_FALSE(edge.flow.paused) << at.x << "," << at.y;
    }
    for (const retropp::Vec2i at : {retropp::Vec2i{16, 23}, {96, 40}, {50, 104}}) {
        GameContext off = pausedRound();
        off.joypad.pointer = clickAt(at.x, at.y);
        (void)sys::handleStartSelect(off);
        EXPECT_TRUE(off.flow.paused) << at.x << "," << at.y;
    }

    GameContext playing = pausedRound();
    playing.flow.paused    = false;
    playing.joypad.pointer = clickAt(50, 40);
    (void)sys::handleStartSelect(playing);
    EXPECT_FALSE(playing.flow.paused) << "a click in play does not pause: the round takes no click";

    GameContext heldThere = pausedRound();
    heldThere.flow.gameState            = GameState::TWO_PLAYER_GAME;
    heldThere.multiplayer.isMultiplayer = true;
    heldThere.link.pausedThere          = true;
    heldThere.joypad.pointer            = clickAt(50, 40);
    (void)sys::handleStartSelect(heldThere);
    EXPECT_TRUE(heldThere.flow.paused) << "the other copy's pause is not this one's to end";
    EXPECT_FALSE(heldThere.link.sendPause);

    GameContext heldHere = heldThere;
    heldHere.link.pausedThere = false;
    heldHere.link.pausedHere  = true;
    (void)sys::handleStartSelect(heldHere);
    EXPECT_FALSE(heldHere.link.pausedHere) << "the pauser's click ends its pause";
    EXPECT_TRUE(heldHere.link.sendPause);
}

// While paused, a left click on the hint's two rows opens the settings screen as A does; a click anywhere else, or
// on the hint while not paused, does not.
TEST(PauseSettingsHint, AClickOnTheHintOpensTheSettings) {
    GameContext byA = pausedRound();
    byA.joypad.pressed.set(retropp::actionId(kirpich::Action::Confirm), true);
    EXPECT_TRUE(sys::handleStartSelect(byA));
    ASSERT_NE(byA.flow.gameState, GameState::NORMAL_GAMEPLAY);

    for (const retropp::Vec2i at : {retropp::Vec2i{16, 112}, {95, 127}, {50, 120}}) {
        GameContext byClick = pausedRound();
        byClick.joypad.pointer = clickAt(at.x, at.y);
        EXPECT_TRUE(sys::handleStartSelect(byClick));
        EXPECT_EQ(byClick.flow.gameState, byA.flow.gameState) << at.x << "," << at.y;
    }
    for (const retropp::Vec2i at : {retropp::Vec2i{15, 112}, {96, 112}, {50, 111}, {50, 128}}) {
        GameContext off = pausedRound();
        off.joypad.pointer = clickAt(at.x, at.y);
        EXPECT_TRUE(sys::handleStartSelect(off));
        EXPECT_EQ(off.flow.gameState, GameState::NORMAL_GAMEPLAY) << at.x << "," << at.y;
    }
    GameContext playing = pausedRound();
    playing.flow.paused    = false;
    playing.joypad.pointer = clickAt(50, 120);
    EXPECT_TRUE(sys::handleStartSelect(playing));
    EXPECT_EQ(playing.flow.gameState, GameState::NORMAL_GAMEPLAY) << "the round takes no click";
}

// The pause keeps whether the mouse is over the picture: here once it moves over it, or as the pause finds it
// anywhere but the corner a mouse that has never moved is reported at; gone when it leaves.
TEST(PauseSettingsHint, ThePauseKeepsWhetherTheMouseIsHere) {
    GameContext game = pausedRound();
    game.joypad.pointer = {.cursor = {80, 72}, .onScreen = true, .moved = true};
    (void)sys::handleStartSelect(game);
    EXPECT_TRUE(game.screens.pauseMouseHere);
    game.joypad.pointer = {.cursor = {80, 72}, .onScreen = true};
    (void)sys::handleStartSelect(game);
    EXPECT_TRUE(game.screens.pauseMouseHere) << "lying still";
    game.joypad.pointer = {};
    (void)sys::handleStartSelect(game);
    EXPECT_EQ(game.screens.pauseMouseHere, kirpich::kFingerIsThePointer) << "off the picture";
    game.joypad.pointer = {.onScreen = true};
    (void)sys::handleStartSelect(game);
    EXPECT_EQ(game.screens.pauseMouseHere, kirpich::kFingerIsThePointer) << "a mouse never moved, at the corner";

    GameContext still = pausedRound();
    still.joypad.pointer = {.cursor = {80, 72}, .onScreen = true};
    (void)sys::handleStartSelect(still);
    EXPECT_TRUE(still.screens.pauseMouseHere) << "lying still over the picture as the pause finds it";
}
