// The countdown before every two-player round - behavioral tests over its logic
// (src/render/screens/get_ready/get_ready.h) and its picture (screen.h beside it).
//
// Device-free. The logic is driven tick by tick on a linked pair through the cable stand-in; the picture is a
// pure function over the countdown's state, read back with a plain atlas. Every asserted value comes from the
// countdown's stated behavior and its approved picture.

#include <gtest/gtest.h>

#include <cstddef>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <variant>

#include <kirpich/action.h>
#include <kirpich/game_state.h>
#include <kirpich/serial_code.h>
#include <kirpich/serial_role.h>

#include "render/components/glyphs.h"
#include "render/screens/get_ready/get_ready.h"
#include "render/screens/get_ready/layout.h"
#include "render/screens/get_ready/screen.h"
#include "render/tile_atlas.h"
#include "retropp/input.h"
#include "state/playing_field_state.h"
#include "systems/game_context.h"
#include "systems/game_state_dispatcher.h"
#include "systems/link_notice.h"
#include "systems/picture.h"
#include "systems/two_player_round.h"
#include "systems/two_player_setup.h"
#include "vm/garbage_fill.h"

#include "two_player_test_support.h"

namespace {

namespace sys    = kirpich::systems;
namespace r      = kirpich::render;
namespace layout = kirpich::render::get_ready;
using kirpich::Action;
using kirpich::GameState;
using kirpich::GetReadyState;
using sys::GameContext;
using two_player_test::linkedPair;
using two_player_test::Pair;
using two_player_test::step;
using two_player_test::wiring;

// One tick of the countdown on each copy that is on it.
void countBoth(Pair& p) {
    const auto count = [](GameContext& g) {
        if (g.flow.gameState == GameState::GET_READY) sys::getReadyFrame(g, wiring());
    };
    step(p, count, count);
}

// A linked pair on the countdown from its first tick, as the round start leaves it.
Pair counting(bool rematch) {
    Pair p = linkedPair();
    for (GameContext* g : {&p.master, &p.slave}) {
        g->multiplayer.subsequentRound = rematch;
        g->flow.gameState              = GameState::GET_READY;
        g->getReady                    = GetReadyState{};
    }
    return p;
}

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
        set.font       = id(1);
        set.content    = id(2);
        set.fontSprite = id(4);
        set.sprite0    = id(5);
    }
    return atlas;
}

const r::TileAtlas kAtlas = makeAtlas();

std::span<const retropp::Sprite> contentOf(const r::Layers& layers) {
    return std::get<retropp::SpriteContent>(layers[1].content).sprites;
}

std::optional<retropp::Sprite> find(std::span<const retropp::Sprite> sprites, std::string_view key) {
    for (const retropp::Sprite& s : sprites) {
        if (s.key.value == key) return s;
    }
    return std::nullopt;
}

r::Sprites centered(std::string_view text, int y) {
    return r::Glyphs(text, layout::centeredX(text), y, layout::kGlyph, kAtlas, kRamp);
}

// Whether the content holds exactly `expected`, sprite for sprite, by name, tile and place.
void expectExactly(std::span<const retropp::Sprite> content, const r::Sprites& expected, std::string_view what) {
    EXPECT_EQ(content.size(), expected.size()) << what;
    for (const retropp::Sprite& want : expected) {
        const auto got = find(content, want.key.value);
        ASSERT_TRUE(got.has_value()) << what << " is missing " << want.key.value;
        EXPECT_EQ(got->tile, want.tile) << what << ": " << want.key.value;
        EXPECT_EQ(got->x, want.x) << what << ": " << want.key.value;
        EXPECT_EQ(got->y, want.y) << what << ": " << want.key.value;
    }
}

}  // namespace

// ── The count ───────────────────────────────────────────────────────────────────────────────────

// 3, 2, 1 and then `go!`, half a second each, on both copies alike.
TEST(GetReady, CountsDownHalfASecondANumber) {
    Pair p = counting(false);
    struct Mark {
        int          tick;
        std::uint8_t count;
    };
    int done = 0;
    for (const Mark mark : {Mark{29, 3}, Mark{30, 2}, Mark{59, 2}, Mark{60, 1}, Mark{89, 1}, Mark{90, 0},
                            Mark{119, 0}}) {
        while (done < mark.tick) {
            countBoth(p);
            ++done;
        }
        EXPECT_EQ(p.master.getReady.count, mark.count) << "after " << mark.tick << " ticks";
        EXPECT_EQ(p.slave.getReady.count, mark.count) << "after " << mark.tick << " ticks";
        EXPECT_EQ(p.master.flow.gameState, GameState::GET_READY) << "after " << mark.tick << " ticks";
    }
    countBoth(p);
    EXPECT_EQ(p.master.flow.gameState, GameState::INIT_2P_GAME) << "the round begins at the 120th tick";
    EXPECT_EQ(p.slave.flow.gameState, GameState::INIT_2P_GAME);
}

// A first round goes on to the round init, the master's starting garbage laid as it goes and the slave's field
// left for the garbage that comes over the cable.
TEST(GetReady, AFirstRoundGoesToTheRoundInitWithTheMastersGarbage) {
    Pair p = counting(false);
    for (int tick = 0; tick < 119; ++tick) countBoth(p);
    for (std::size_t row = kirpich::vm::kMultiplayerGarbageTopRow; row < kirpich::kPlayingFieldRows; ++row) {
        EXPECT_NE(p.master.field.fieldCell(row, 0), kirpich::kGarbageBlockTileBase) << "not before it ends";
    }
    countBoth(p);
    ASSERT_EQ(p.master.flow.gameState, GameState::INIT_2P_GAME);
    for (std::size_t row = kirpich::vm::kMultiplayerGarbageTopRow; row < kirpich::kPlayingFieldRows; ++row) {
        EXPECT_EQ(p.master.field.fieldCell(row, 0), kirpich::kGarbageBlockTileBase) << row;
        EXPECT_NE(p.slave.field.fieldCell(row, 0), kirpich::kGarbageBlockTileBase) << row;
    }
}

// A rematch runs the round init the tick the countdown ends, straight into the bulk transfer.
TEST(GetReady, ARematchRunsTheRoundInitWhenItEnds) {
    Pair p = counting(true);
    for (int tick = 0; tick < 120; ++tick) countBoth(p);
    EXPECT_EQ(p.master.flow.gameState, GameState::INIT_2P_GAME_2);
    EXPECT_EQ(p.slave.flow.gameState, GameState::INIT_2P_GAME_2);
    EXPECT_EQ(p.master.flow.level, 1);
}

// No press moves the countdown on or holds it back, and nothing crosses the cable while it counts.
TEST(GetReady, NoPressActsAndNothingIsSent) {
    Pair p = counting(false);
    for (int tick = 0; tick < 100; ++tick) {
        retropp::ActionSet all;
        for (const Action a : {Action::Start, Action::Confirm, Action::Back, Action::MenuUp, Action::MenuLeft}) {
            all.set(retropp::actionId(a), true);
        }
        p.master.joypad.pressed = all;
        p.slave.joypad.pressed  = all;
        countBoth(p);
        EXPECT_EQ(p.master.multiplayer.sendPending, 0) << tick;
        EXPECT_EQ(p.master.multiplayer.transferCompleted, 0) << "no byte crossed, tick " << tick;
        EXPECT_EQ(p.slave.multiplayer.transferCompleted, 0) << "no byte crossed, tick " << tick;
        EXPECT_FALSE(p.master.flow.paused);
    }
    EXPECT_EQ(p.master.getReady, (GetReadyState{.count = 0, .ticks = 10}));
    EXPECT_EQ(p.master.flow.gameState, GameState::GET_READY);
}

// Both copies leave the height screen for the countdown on the transfer that carries the start code.
TEST(GetReady, TheHeightScreensStartLeadsHere) {
    Pair p = linkedPair();
    sys::initTwoPlayerDifficulty(p.master, wiring());
    sys::initTwoPlayerDifficulty(p.slave, wiring());
    const auto select = [](GameContext& g) {
        if (g.flow.gameState == GameState::SELECT_2P_HEIGHT) sys::selectTwoPlayerHeight(g);
    };
    step(p, select, select);
    p.master.getReady.count = 1;  // a countdown left over from an earlier round
    p.master.joypad.pressed.set(retropp::actionId(Action::Start), true);
    sys::selectTwoPlayerHeight(p.master);
    p.master.joypad.pressed = {};
    for (int i = 0; i < 4; ++i) step(p, select, select);
    for (const GameContext* g : {&p.master, &p.slave}) {
        EXPECT_EQ(g->flow.gameState, GameState::GET_READY);
        EXPECT_EQ(g->getReady, GetReadyState{}) << "every round counts from 3";
    }
}

// ── The picture ─────────────────────────────────────────────────────────────────────────────────

// `get ready` at y 60 and the digit centered on the line under it at 76, for 3, 2 and 1; `go!` alone at 68.
TEST(GetReady, ThePictureByCount) {
    for (const std::uint8_t count : {std::uint8_t{3}, std::uint8_t{2}, std::uint8_t{1}}) {
        const r::Layers layers = r::GetReadyScreen(GetReadyState{.count = count}, kAtlas, kRamp);
        ASSERT_EQ(layers.size(), 2u);
        EXPECT_EQ(layers[1].z, layout::kGetReadyContentZ);
        r::Sprites expected = centered("get ready", 60);
        const r::Sprites digit = centered(std::string(1, static_cast<char>('0' + count)), 76);
        expected.insert(expected.end(), digit.begin(), digit.end());
        expectExactly(contentOf(layers), expected, "the count");
        EXPECT_EQ(digit[0].x, 76) << "the digit centered on the screen";
    }
    const r::Layers layers = r::GetReadyScreen(GetReadyState{.count = 0}, kAtlas, kRamp);
    expectExactly(contentOf(layers), centered("go!", 68), "go!");
}

// The countdown is the screen up on GET_READY, and on INIT_2P_GAME until that handler draws the round; it is
// drawn in the two-player picture, centered, not where a round stands.
TEST(GetReady, WhereItIsDrawn) {
    EXPECT_TRUE(r::getReadyShown(GameState::GET_READY));
    EXPECT_TRUE(r::getReadyShown(GameState::INIT_2P_GAME));
    EXPECT_FALSE(r::getReadyShown(GameState::SELECT_2P_HEIGHT));
    EXPECT_FALSE(r::getReadyShown(GameState::INIT_2P_GAME_2));
    GameContext game;
    game.multiplayer.isMultiplayer = true;
    game.flow.gameState            = GameState::GET_READY;
    EXPECT_EQ(sys::pictureFor(game), sys::Picture::TWO_PLAYER);
    EXPECT_FALSE(sys::twoPlayerRoundOnScreen(game));
}

// The installer puts the countdown into GET_READY.
TEST(GetReady, TheInstallerFillsItsSlot) {
    sys::GameStateDispatcher dispatcher;
    sys::installTwoPlayerSetupHandlers(dispatcher, wiring());
    Pair p = counting(false);
    dispatcher.tick(p.master, retropp::ActionSet{});
    EXPECT_EQ(p.master.getReady.ticks, 1);
}

// The other copy going while this one counts ends it as it ends any two-player screen past the title: the match
// abandoned and the dropped-link notice up.
TEST(GetReady, ADropEndsIt) {
    Pair p = counting(false);
    countBoth(p);
    sys::peerLeft(p.slave);
    EXPECT_EQ(p.slave.flow.gameState, GameState::LINK_DROPPED);
}
