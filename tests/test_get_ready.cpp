// The countdown before every two-player round - behavioral tests over its logic
// (src/render/screens/get_ready/get_ready.h) and its picture inside a field (screen.h beside it).
//
// Device-free. The logic is driven tick by tick on a linked pair through the cable stand-in, from the round
// init that starts it; the picture is a pure function of a field and a count, read back with a plain atlas.
// Every asserted value comes from the countdown's stated behavior and its approved picture: the words stacked
// inside each field as the pause message stacks its own, each over a dotted rule, the count under them.

#include <gtest/gtest.h>

#include <algorithm>
#include <cstddef>
#include <initializer_list>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include <kirpich/action.h>
#include <kirpich/game_state.h>
#include <kirpich/serial_code.h>
#include <kirpich/serial_role.h>

#include "data/tilemaps.h"  // kMultiplayerGameplayTilemap
#include "render/components/glyphs.h"
#include "render/screens/get_ready/get_ready.h"
#include "render/screens/get_ready/screen.h"
#include "render/tile_atlas.h"
#include "retropp/input.h"
#include "state/display_state.h"  // TileSheet
#include "systems/game_context.h"
#include "systems/game_state_dispatcher.h"
#include "systems/link_notice.h"
#include "systems/opponent_field.h"
#include "systems/picture.h"
#include "systems/two_player_setup.h"

#include "two_player_test_support.h"

namespace {

namespace sys = kirpich::systems;
namespace r   = kirpich::render;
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
        if (g.flow.gameState == GameState::GET_READY) sys::getReadyFrame(g);
    };
    step(p, count, count);
}

// A linked pair on the countdown from its first tick, as the round init leaves it.
Pair counting() {
    Pair p = linkedPair();
    for (GameContext* g : {&p.master, &p.slave}) {
        g->getReady = GetReadyState{.count = 1, .ticks = 12};  // a countdown left over from an earlier round
        sys::initTwoPlayerRound(*g);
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

std::optional<retropp::Sprite> find(std::span<const retropp::Sprite> sprites, std::string_view key) {
    for (const retropp::Sprite& s : sprites) {
        if (s.key.value == key) return s;
    }
    return std::nullopt;
}

// The pause message's dotted rule, one tile under each glyph of a word: `count` tiles from (x, y), keyed
// from `first` in the field whose first pixel is `fieldX`.
r::Sprites rule(int fieldX, int x, int y, std::size_t count, std::size_t first) {
    const r::ResolvedTile art = r::resolveSpriteTile(0x29, kirpich::TileSheet::GAMEPLAY, false, kAtlas, kRamp);
    r::Sprites out;
    for (std::size_t i = 0; i < count; ++i) {
        out.push_back(retropp::Sprite{
            .key     = retropp::ObjectKey{"countdown-" + std::to_string(fieldX) + "-rule-" +
                                          std::to_string(first + i)},
            .x       = x + 8 * static_cast<int>(i),
            .y       = y,
            .atlas   = art.atlas,
            .tile    = art.cell,
            .palette = art.palette,
        });
    }
    return out;
}

r::Sprites words(std::string_view text, int x, int y) { return r::Glyphs(text, x, y, 8, kAtlas, kRamp); }

r::Sprites joined(std::initializer_list<r::Sprites> parts) {
    r::Sprites out;
    for (const r::Sprites& part : parts) out.insert(out.end(), part.begin(), part.end());
    return out;
}

// Whether `content` holds exactly `expected`, sprite for sprite, by name, art and place.
void expectExactly(std::span<const retropp::Sprite> content, const r::Sprites& expected, std::string_view what) {
    EXPECT_EQ(content.size(), expected.size()) << what;
    for (const retropp::Sprite& want : expected) {
        const auto got = find(content, want.key.value);
        ASSERT_TRUE(got.has_value()) << what << " is missing " << want.key.value;
        EXPECT_EQ(got->atlas, want.atlas) << what << ": " << want.key.value;
        EXPECT_EQ(got->tile, want.tile) << what << ": " << want.key.value;
        EXPECT_EQ(got->palette, want.palette) << what << ": " << want.key.value;
        EXPECT_EQ(got->x, want.x) << what << ": " << want.key.value;
        EXPECT_EQ(got->y, want.y) << what << ": " << want.key.value;
    }
}

}  // namespace

// ── The count ───────────────────────────────────────────────────────────────────────────────────

// The round init lays the round and starts the countdown from 3, over the round's screen: the backdrop is in
// the map, the round's level and lines are set, and the master's rules are asked to go out before the count.
TEST(GetReady, TheRoundIsLaidBeforeTheCount) {
    Pair p = counting();
    for (const GameContext* g : {&p.master, &p.slave}) {
        EXPECT_EQ(g->flow.gameState, GameState::GET_READY);
        EXPECT_EQ(g->getReady, GetReadyState{}) << "every round counts from 3";
        EXPECT_EQ(g->display.map[0][0], kirpich::kMultiplayerGameplayTilemap[0][0]);
        EXPECT_EQ(g->flow.level, 1);
        EXPECT_EQ(g->flow.lines, 30);
    }
    EXPECT_TRUE(p.master.link.sendRules) << "the rules go out on the tick the round is laid";
    EXPECT_FALSE(p.slave.link.sendRules);
}

// 3, 2 and 1, half a second each, on both copies alike; then the bulk transfer straight after the 1, the
// countdown reset behind it.
TEST(GetReady, CountsDownHalfASecondANumberThenTheBulkTransfer) {
    Pair p = counting();
    struct Mark {
        int          tick;
        std::uint8_t count;
    };
    int done = 0;
    for (const Mark mark : {Mark{29, 3}, Mark{30, 2}, Mark{59, 2}, Mark{60, 1}, Mark{89, 1}}) {
        while (done < mark.tick) {
            countBoth(p);
            ++done;
        }
        EXPECT_EQ(p.master.getReady.count, mark.count) << "after " << mark.tick << " ticks";
        EXPECT_EQ(p.slave.getReady.count, mark.count) << "after " << mark.tick << " ticks";
        EXPECT_EQ(p.master.flow.gameState, GameState::GET_READY) << "after " << mark.tick << " ticks";
    }
    countBoth(p);
    for (const GameContext* g : {&p.master, &p.slave}) {
        EXPECT_EQ(g->flow.gameState, GameState::INIT_2P_GAME_2) << "the bulk transfer at the 90th tick";
        EXPECT_EQ(g->getReady, GetReadyState{});
    }
}

// No press moves the countdown on or holds it back, the pause cannot be taken, and no byte crosses the cable
// while it counts.
TEST(GetReady, NoPressActsAndNothingIsSent) {
    Pair p = counting();
    for (int tick = 0; tick < 80; ++tick) {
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
        EXPECT_FALSE(p.slave.flow.paused);
    }
    EXPECT_EQ(p.master.getReady, (GetReadyState{.count = 1, .ticks = 20}));
    EXPECT_EQ(p.master.flow.gameState, GameState::GET_READY);
}

// The round's screen is up while it counts: the screen stands at the left with the other field beside it, and
// each copy's field crosses as in play.
TEST(GetReady, TheRoundIsOnScreenAndTheFieldCrosses) {
    Pair p = counting();
    EXPECT_EQ(sys::pictureFor(p.master), sys::Picture::TWO_PLAYER);
    EXPECT_TRUE(sys::twoPlayerRoundOnScreen(p.master));
    EXPECT_TRUE(sys::fieldCrossesThisTick(p.master));
    EXPECT_TRUE(sys::fieldCrossesThisTick(p.slave));
}

// ── The picture ─────────────────────────────────────────────────────────────────────────────────

// Inside the round's own field, from x 16, for 3, 2 and 1: `get` at (44, 24) over its rule at 32, `ready` at
// (36, 40) over its rule at 48, and the count at (52, 72) - each centered across the field's eighty pixels.
TEST(GetReady, TheCountInTheOwnField) {
    for (const std::uint8_t count : {std::uint8_t{3}, std::uint8_t{2}, std::uint8_t{1}}) {
        const r::Sprites shown = r::FieldCountdown(16, count, kAtlas, kRamp);
        expectExactly(shown,
                      joined({words("get", 44, 24), rule(16, 44, 32, 3, 0), words("ready", 36, 40),
                              rule(16, 36, 48, 5, 3),
                              words(std::string(1, static_cast<char>('0' + count)), 52, 72)}),
                      "the count");
    }
}

// The other player's field, from x 168, holds the same words at the same rows, 152 pixels further right.
TEST(GetReady, TheOtherField) {
    expectExactly(r::FieldCountdown(168, 2, kAtlas, kRamp),
                  joined({words("get", 196, 24), rule(168, 196, 32, 3, 0), words("ready", 188, 40),
                          rule(168, 188, 48, 5, 3), words("2", 204, 72)}),
                  "the other field's count");
}

// No sprite in one field shares a name with one in the other, so the two never ease into each other.
TEST(GetReady, EveryNameIsItsOwn) {
    std::vector<std::string> names;
    for (const int field : {16, 168}) {
        for (const retropp::Sprite& s : r::FieldCountdown(field, 1, kAtlas, kRamp)) names.push_back(s.key.value);
    }
    std::sort(names.begin(), names.end());
    EXPECT_EQ(std::adjacent_find(names.begin(), names.end()), names.end());
}

// The countdown is drawn on GET_READY alone: the height screen is still up on INIT_2P_GAME, and the round
// goes on without it from INIT_2P_GAME_2.
TEST(GetReady, WhereItIsDrawn) {
    EXPECT_TRUE(r::countdownShown(GameState::GET_READY));
    EXPECT_FALSE(r::countdownShown(GameState::SELECT_2P_HEIGHT));
    EXPECT_FALSE(r::countdownShown(GameState::INIT_2P_GAME));
    EXPECT_FALSE(r::countdownShown(GameState::INIT_2P_GAME_2));
}

// ── Around it ───────────────────────────────────────────────────────────────────────────────────

// The installer puts the countdown into GET_READY.
TEST(GetReady, TheInstallerFillsItsSlot) {
    sys::GameStateDispatcher dispatcher;
    sys::installTwoPlayerSetupHandlers(dispatcher, wiring());
    Pair p = counting();
    dispatcher.tick(p.master, retropp::ActionSet{});
    EXPECT_EQ(p.master.getReady.ticks, 1);
}

// The other copy going while this one counts ends it as it ends any two-player screen past the title: the match
// abandoned and the dropped-link notice up.
TEST(GetReady, ADropEndsIt) {
    Pair p = counting();
    countBoth(p);
    sys::peerLeft(p.slave);
    EXPECT_EQ(p.slave.flow.gameState, GameState::LINK_DROPPED);
}
