// The number entry - behavioral tests over its logic (src/systems/number_entry.h) and its picture
// (src/render/components/number_entry.h).
//
// Device-free. The logic is pure state over the game aggregate, and the picture is a pure function
// returning sprites, so the atlas here is a plain value with distinguishable handles rather than anything
// uploaded. The entry is the port's own, so every asserted value comes from its stated contract.

#include <gtest/gtest.h>

#include <array>
#include <cstdint>
#include <initializer_list>
#include <optional>
#include <string_view>
#include <vector>

#include <kirpich/action.h>

#include "render/components/glyphs.h"
#include "render/components/number_entry.h"
#include "render/tile_atlas.h"
#include "retropp/input.h"
#include "systems/game_context.h"
#include "systems/number_entry.h"

namespace {

using kirpich::Action;
using kirpich::SquareSfxId;
using kirpich::render::NumberEntryHit;
using kirpich::render::NumberEntryLayout;
using kirpich::render::NumberEntryLook;
using kirpich::render::NumberEntryPart;
using kirpich::render::TileAtlas;
using kirpich::systems::GameContext;
using kirpich::systems::NumberEntry;
using kirpich::systems::NumberEntryResult;

constexpr std::uint8_t kRamp = 3;

TileAtlas makeAtlas() {
    TileAtlas atlas{
        .font             = static_cast<retropp::AtlasId>(11),
        .copyrightTitle   = static_cast<retropp::AtlasId>(22),
        .gameplay         = static_cast<retropp::AtlasId>(33),
        .multiplayerBuran = static_cast<retropp::AtlasId>(44),
        .glyphExtras      = static_cast<retropp::AtlasId>(55),
    };
    for (std::size_t ramp = 0; ramp < kirpich::render::kShadeRampCount; ++ramp) {
        auto&      set = atlas.palettes[ramp];
        const auto id  = [ramp](int kind) {
            return static_cast<retropp::PaletteId>(1000 * kind + static_cast<int>(ramp));
        };
        set.font               = id(1);
        set.content            = id(2);
        set.fontDim            = id(3);
        set.fontSprite         = id(4);
        set.sprite0            = id(5);
        set.sprite1            = id(6);
        set.fontSpriteDim      = id(7);
        set.spriteDim          = id(8);
        set.fontSpriteSelected = id(9);
    }
    return atlas;
}

const TileAtlas kAtlas = makeAtlas();

NumberEntry opened(std::uint32_t value, std::uint32_t low, std::uint32_t high, std::uint8_t places,
                   std::uint8_t place = 0) {
    NumberEntry entry;
    kirpich::systems::openNumberEntry(entry, value, low, high, places);
    entry.place = place;
    return entry;
}

retropp::ActionSet actionSet(std::initializer_list<Action> as) {
    retropp::ActionSet s;
    for (const Action a : as) {
        s.set(retropp::actionId(a), true);
    }
    return s;
}

void press(GameContext& game, std::initializer_list<Action> as, std::string_view typed = {}) {
    game.joypad.pressed = actionSet(as);
    game.joypad.held    = actionSet(as);
    game.joypad.typed   = {};
    for (const char c : typed) game.joypad.typed.push_back(c);
    game.audioCues = kirpich::systems::AudioCues{};
}

void hold(GameContext& game, std::initializer_list<Action> as) {
    game.joypad.pressed = retropp::ActionSet{};
    game.joypad.held    = actionSet(as);
    game.joypad.typed   = {};
    game.audioCues      = kirpich::systems::AudioCues{};
}

void click(GameContext& game, int x, int y) {
    game.joypad.pointer = kirpich::systems::PointerState{.cursor = {x, y}, .onScreen = true, .clicked = true};
    game.audioCues      = kirpich::systems::AudioCues{};
}

std::optional<retropp::Sprite> named(const kirpich::render::Sprites& sprites, std::string_view key) {
    for (const retropp::Sprite& s : sprites) {
        if (s.key.value == key) return s;
    }
    return std::nullopt;
}

}  // namespace

// ── The logic ─────────────────────────────────────────────────────────────────────────────────────

// Opening sets every field: the value held to the range and recorded as the value on entry, the places held
// to two to five, and the pick on the leftmost place, whatever the entry held before.
TEST(NumberEntry, OpeningClampsAndSetsEveryField) {
    NumberEntry entry{.value = 9, .low = 1, .high = 9, .places = 4, .place = 3, .valueOnEntry = 7};
    kirpich::systems::openNumberEntry(entry, 300, 0, 255, 3);
    EXPECT_EQ(entry, (NumberEntry{.value = 255, .low = 0, .high = 255, .places = 3, .place = 0,
                                  .valueOnEntry = 255}));

    kirpich::systems::openNumberEntry(entry, 0, 1, 255, 3);
    EXPECT_EQ(entry.value, 1u) << "below the range is held to its lowest";
    EXPECT_EQ(entry.valueOnEntry, 1u);

    kirpich::systems::openNumberEntry(entry, 4, 0, 9, 1);
    EXPECT_EQ(entry.places, kirpich::systems::kNumberEntryMinPlaces);
    kirpich::systems::openNumberEntry(entry, 4, 0, 99999, 9);
    EXPECT_EQ(entry.places, kirpich::systems::kNumberEntryMaxPlaces);
}

// The value reads in every place, zeros before it.
TEST(NumberEntry, TheTextHasEveryPlace) {
    EXPECT_EQ(kirpich::systems::numberEntryText(opened(4, 0, 255, 3)).text(), "004");
    EXPECT_EQ(kirpich::systems::numberEntryText(opened(0, 0, 65535, 5)).text(), "00000");
    EXPECT_EQ(kirpich::systems::numberEntryText(opened(65535, 0, 65535, 5)).text(), "65535");
    EXPECT_EQ(kirpich::systems::numberEntryText(opened(7, 1, 99, 2)).text(), "07");
}

// A step at a place is ten to the power of the places right of it.
TEST(NumberEntry, APlacesStep) {
    EXPECT_EQ(kirpich::systems::placeStep(opened(0, 0, 255, 3, 0)), 100u);
    EXPECT_EQ(kirpich::systems::placeStep(opened(0, 0, 255, 3, 1)), 10u);
    EXPECT_EQ(kirpich::systems::placeStep(opened(0, 0, 255, 3, 2)), 1u);
    EXPECT_EQ(kirpich::systems::placeStep(opened(0, 0, 65535, 5, 0)), 10000u);
    EXPECT_EQ(kirpich::systems::placeStep(opened(0, 0, 65535, 5, 4)), 1u);
}

// The stepping law: one value held to its range, stepped by the picked place; a step that changes nothing is
// an end stop at either bound.
TEST(NumberEntry, SteppingIsHeldToTheRange) {
    using kirpich::systems::steppedNumber;
    EXPECT_EQ(steppedNumber(opened(99, 0, 255, 3, 0), +1), 199u);
    EXPECT_EQ(steppedNumber(opened(199, 0, 255, 3, 0), +1), 255u);
    EXPECT_EQ(steppedNumber(opened(255, 0, 255, 3, 0), +1), 255u) << "an end stop at the top";
    EXPECT_EQ(steppedNumber(opened(30, 0, 255, 3, 0), -1), 0u);
    EXPECT_EQ(steppedNumber(opened(0, 0, 255, 3, 2), -1), 0u) << "an end stop at the bottom";
    EXPECT_EQ(steppedNumber(opened(250, 0, 255, 3, 1), +1), 255u);
    EXPECT_EQ(steppedNumber(opened(5, 1, 255, 3, 1), -1), 1u) << "held to a lowest above zero";
    EXPECT_EQ(steppedNumber(opened(1, 1, 255, 3, 2), -1), 1u);
    EXPECT_EQ(steppedNumber(opened(60000, 0, 65535, 5, 0), +1), 65535u);
    EXPECT_EQ(steppedNumber(opened(4, 1, 255, 3, 2), +1), 5u);
}

// The pick moves a place at a time with an end stop at the first and the last.
TEST(NumberEntry, ThePickMovesWithEndStops) {
    NumberEntry entry = opened(0, 0, 255, 3);
    EXPECT_FALSE(kirpich::systems::numberPlaceCanMove(entry, -1));
    EXPECT_FALSE(kirpich::systems::moveNumberPlace(entry, -1));
    EXPECT_EQ(entry.place, 0);
    EXPECT_TRUE(kirpich::systems::moveNumberPlace(entry, +1));
    EXPECT_TRUE(kirpich::systems::moveNumberPlace(entry, +1));
    EXPECT_EQ(entry.place, 2);
    EXPECT_FALSE(kirpich::systems::moveNumberPlace(entry, +1));
    EXPECT_EQ(entry.place, 2);
}

// A typed digit replaces the picked place's digit, is held to the range, and moves the pick right, staying on
// the last place; every other character is dropped.
TEST(NumberEntry, TypedDigitsReplaceThePickedPlace) {
    NumberEntry entry = opened(128, 0, 255, 3);
    EXPECT_TRUE(kirpich::systems::typeIntoNumberEntry(entry, "0"));
    EXPECT_EQ(entry.value, 28u);
    EXPECT_EQ(entry.place, 1);
    EXPECT_TRUE(kirpich::systems::typeIntoNumberEntry(entry, "45"));
    EXPECT_EQ(entry.value, 45u);
    EXPECT_EQ(entry.place, 2) << "the pick stays on the last place";
    EXPECT_TRUE(kirpich::systems::typeIntoNumberEntry(entry, "9"));
    EXPECT_EQ(entry.value, 49u) << "the last place is written again";
    EXPECT_EQ(entry.place, 2);

    entry = opened(128, 0, 255, 3);
    EXPECT_TRUE(kirpich::systems::typeIntoNumberEntry(entry, "9"));
    EXPECT_EQ(entry.value, 255u) << "928 is held to 255";
    EXPECT_EQ(entry.place, 1);

    entry = opened(4, 1, 255, 3, 2);
    EXPECT_TRUE(kirpich::systems::typeIntoNumberEntry(entry, "0"));
    EXPECT_EQ(entry.value, 1u) << "000 is held to the lowest";

    entry = opened(128, 0, 255, 3);
    EXPECT_FALSE(kirpich::systems::typeIntoNumberEntry(entry, "ab.-: \b\xc3\xa9"));
    EXPECT_EQ(entry, opened(128, 0, 255, 3)) << "every non-digit is dropped, Backspace included";
    EXPECT_FALSE(kirpich::systems::typeIntoNumberEntry(entry, "1"))
        << "a digit equal to the one in its place changes nothing";
    EXPECT_EQ(entry.place, 1) << "and still moves the pick";
}

// The frame: what was typed is written first, then Up or Down on the key repeat, which is the whole frame's
// input; then A and Start keep, B and Escape put the value back, Tab asks for the next field, and Left and
// Right move the pick. A change cues TINK; an end stop cues nothing.
TEST(NumberEntry, TheFrame) {
    GameContext game;
    NumberEntry entry = opened(128, 0, 255, 3);

    press(game, {Action::MenuUp});
    EXPECT_EQ(kirpich::systems::numberEntryFrame(game, entry), NumberEntryResult::EDITING);
    EXPECT_EQ(entry.value, 228u);
    EXPECT_EQ(game.audioCues.square, SquareSfxId::TINK);

    press(game, {Action::MenuUp});
    EXPECT_EQ(kirpich::systems::numberEntryFrame(game, entry), NumberEntryResult::EDITING);
    EXPECT_EQ(entry.value, 255u);
    press(game, {Action::MenuUp});
    (void)kirpich::systems::numberEntryFrame(game, entry);
    EXPECT_EQ(entry.value, 255u);
    EXPECT_EQ(game.audioCues.square, SquareSfxId::NONE) << "an end stop cues nothing";

    press(game, {Action::MenuDown, Action::Confirm});
    EXPECT_EQ(kirpich::systems::numberEntryFrame(game, entry), NumberEntryResult::EDITING)
        << "a held direction is the whole frame's input";
    EXPECT_EQ(entry.value, 155u);

    press(game, {Action::MenuDown}, "0");
    (void)kirpich::systems::numberEntryFrame(game, entry);
    EXPECT_EQ(entry.value, 45u) << "typed first: 055, then Down at the tens";
    EXPECT_EQ(entry.place, 1);

    press(game, {Action::MenuRight});
    (void)kirpich::systems::numberEntryFrame(game, entry);
    EXPECT_EQ(entry.place, 2);
    EXPECT_EQ(game.audioCues.square, SquareSfxId::TINK);
    press(game, {Action::MenuRight});
    (void)kirpich::systems::numberEntryFrame(game, entry);
    EXPECT_EQ(entry.place, 2);
    EXPECT_EQ(game.audioCues.square, SquareSfxId::NONE);
    press(game, {Action::MenuLeft});
    (void)kirpich::systems::numberEntryFrame(game, entry);
    EXPECT_EQ(entry.place, 1);

    for (const Action keep : {Action::Confirm, Action::Start}) {
        press(game, {keep});
        EXPECT_EQ(kirpich::systems::numberEntryFrame(game, entry), NumberEntryResult::KEPT);
        EXPECT_EQ(entry.value, 45u);
        EXPECT_EQ(game.audioCues.square, SquareSfxId::NONE) << "keeping is the screen's to cue";
    }

    press(game, {Action::NextField});
    EXPECT_EQ(kirpich::systems::numberEntryFrame(game, entry), NumberEntryResult::NEXT_FIELD);
    EXPECT_EQ(entry.value, 45u);

    for (const Action back : {Action::Back, Action::LeaveField}) {
        entry.value = 45;
        press(game, {back});
        EXPECT_EQ(kirpich::systems::numberEntryFrame(game, entry), NumberEntryResult::RESTORED);
        EXPECT_EQ(entry.value, 128u) << "the value on entry is put back";
        EXPECT_EQ(game.audioCues.square, SquareSfxId::NONE);
    }

    press(game, {}, "3");
    EXPECT_EQ(kirpich::systems::numberEntryFrame(game, entry), NumberEntryResult::EDITING);
    EXPECT_EQ(entry.value, 138u);
    EXPECT_EQ(game.audioCues.square, SquareSfxId::TINK) << "a typed change cues";
}

// Up held: a step on the press, the next 23 frames later, then one every 9.
TEST(NumberEntry, AHeldDirectionRepeatsOnTheGamesKeyRepeat) {
    GameContext game;
    NumberEntry entry = opened(0, 0, 255, 3, 2);
    std::vector<int> stepped;
    for (int frame = 1; frame <= 60; ++frame) {
        const std::uint32_t before = entry.value;
        if (frame == 1) {
            press(game, {Action::MenuUp});
        } else {
            hold(game, {Action::MenuUp});
        }
        (void)kirpich::systems::numberEntryFrame(game, entry);
        if (entry.value != before) stepped.push_back(frame);
    }
    EXPECT_EQ(stepped, (std::vector<int>{1, 24, 33, 42, 51, 60}));
}

// A click on an arrow steps or moves as the pad does, a click on a digit picks that place, and a click off the
// entry is not the entry's.
TEST(NumberEntry, AClickOnTheEntry) {
    GameContext             game;
    const NumberEntryLayout at{.x = 40, .y = 60};
    NumberEntry             entry = opened(128, 0, 255, 3, 1);

    click(game, 48, 52);  // over the tens
    EXPECT_TRUE(kirpich::systems::clickNumberEntry(game, entry, at));
    EXPECT_EQ(entry.value, 138u);
    EXPECT_EQ(game.audioCues.square, SquareSfxId::TINK);

    click(game, 48, 68);  // under it
    EXPECT_TRUE(kirpich::systems::clickNumberEntry(game, entry, at));
    EXPECT_EQ(entry.value, 128u);

    click(game, 32, 60);  // the left arrow
    EXPECT_TRUE(kirpich::systems::clickNumberEntry(game, entry, at));
    EXPECT_EQ(entry.place, 0);
    EXPECT_EQ(game.audioCues.square, SquareSfxId::TINK);

    click(game, 32, 60);  // where the left arrow was: nothing is there now
    EXPECT_FALSE(kirpich::systems::clickNumberEntry(game, entry, at));
    EXPECT_EQ(entry.place, 0);

    click(game, 64, 60);  // the right arrow
    EXPECT_TRUE(kirpich::systems::clickNumberEntry(game, entry, at));
    EXPECT_EQ(entry.place, 1);

    click(game, 57, 63);  // the ones' digit
    EXPECT_TRUE(kirpich::systems::clickNumberEntry(game, entry, at));
    EXPECT_EQ(entry.place, 2);
    EXPECT_EQ(game.audioCues.square, SquareSfxId::NONE) << "a pick cues nothing";

    click(game, 100, 100);
    EXPECT_FALSE(kirpich::systems::clickNumberEntry(game, entry, at));
}

// ── The picture ───────────────────────────────────────────────────────────────────────────────────

// Plain and dimmed: every place's digit a glyph apart through its look's palette, and no arrows.
TEST(NumberEntry, PlainAndDimmedDrawTheDigitsAlone) {
    const NumberEntry entry = opened(7, 0, 999, 3, 1);
    const NumberEntryLayout at{.x = 16, .y = 24};
    const auto plain = kirpich::render::NumberEntry("n", entry, at, NumberEntryLook::PLAIN, kAtlas, kRamp);
    const auto want  = kirpich::render::Glyphs("007", 16, 24, 8, kAtlas, kRamp);
    ASSERT_EQ(plain.size(), want.size());
    for (std::size_t i = 0; i < plain.size(); ++i) {
        EXPECT_EQ(plain[i].key.value, want[i].key.value);
        EXPECT_EQ(plain[i].tile, want[i].tile);
        EXPECT_EQ(plain[i].palette, kAtlas.palettes[kRamp].fontSprite);
    }
    const auto dim = kirpich::render::NumberEntry("n", entry, at, NumberEntryLook::DIMMED, kAtlas, kRamp);
    ASSERT_EQ(dim.size(), 3u);
    for (const retropp::Sprite& s : dim) EXPECT_EQ(s.palette, kAtlas.palettes[kRamp].fontSpriteDim);
}

// Focused: the digits selected, and each of the four arrows exactly where a move or a step exists, at the
// picked digit and either side of the value.
TEST(NumberEntry, FocusedDrawsItsArrowsWhereTheyAct) {
    const NumberEntryLayout at{.x = 56, .y = 88};
    const auto draw = [&at](const NumberEntry& e) {
        return kirpich::render::NumberEntry("value", e, at, NumberEntryLook::FOCUSED, kAtlas, kRamp);
    };
    const auto sprites = draw(opened(128, 0, 255, 3, 1));
    for (const std::string_view key : {"glyph-56-88", "glyph-64-88", "glyph-72-88"}) {
        const auto g = named(sprites, key);
        ASSERT_TRUE(g) << key;
        EXPECT_EQ(g->palette, kAtlas.palettes[kRamp].fontSpriteSelected) << key;
    }
    struct Want {
        std::string_view  key;
        int               x, y;
        retropp::Rotation turn;
        bool              flip;
    };
    for (const Want w : {Want{"value-left", 48, 88, retropp::Rotation::None, true},
                         Want{"value-right", 80, 88, retropp::Rotation::None, false},
                         Want{"value-up", 64, 80, retropp::Rotation::Rot270, false},
                         Want{"value-down", 64, 96, retropp::Rotation::Rot90, false}}) {
        const auto a = named(sprites, w.key);
        ASSERT_TRUE(a) << w.key;
        EXPECT_EQ(a->x, w.x) << w.key;
        EXPECT_EQ(a->y, w.y) << w.key;
        EXPECT_EQ(a->rotation, w.turn) << w.key;
        EXPECT_EQ(a->flipX, w.flip) << w.key;
        EXPECT_EQ(a->z, 30) << w.key;
    }
    EXPECT_EQ(sprites.size(), 7u) << "three digits and four arrows";

    const auto arrows = [&draw](const NumberEntry& e) {
        const auto s = draw(e);
        return std::array{named(s, "value-left").has_value(), named(s, "value-right").has_value(),
                          named(s, "value-up").has_value(), named(s, "value-down").has_value()};
    };
    EXPECT_EQ(arrows(opened(128, 0, 255, 3, 0)), (std::array{false, true, true, true}));
    EXPECT_EQ(arrows(opened(128, 0, 255, 3, 2)), (std::array{true, false, true, true}));
    EXPECT_EQ(arrows(opened(255, 0, 255, 3, 1)), (std::array{true, true, false, true}));
    EXPECT_EQ(arrows(opened(0, 0, 255, 3, 1)), (std::array{true, true, true, false}));
    EXPECT_EQ(arrows(opened(1, 1, 255, 3, 2)), (std::array{true, false, true, false}))
        << "at its lowest above zero";
}

// What the mouse is over: each arrow where the picture draws it, each digit, and nothing off them.
TEST(NumberEntry, TheHitMatchesThePicture) {
    const NumberEntryLayout at{.x = 56, .y = 88};
    const NumberEntry       entry = opened(128, 0, 255, 3, 1);
    using kirpich::render::numberEntryHit;
    EXPECT_EQ(numberEntryHit(at, entry, 64, 80), (NumberEntryHit{.part = NumberEntryPart::UP_ARROW}));
    EXPECT_EQ(numberEntryHit(at, entry, 71, 87), (NumberEntryHit{.part = NumberEntryPart::UP_ARROW}));
    EXPECT_EQ(numberEntryHit(at, entry, 64, 96), (NumberEntryHit{.part = NumberEntryPart::DOWN_ARROW}));
    EXPECT_EQ(numberEntryHit(at, entry, 48, 88), (NumberEntryHit{.part = NumberEntryPart::LEFT_ARROW}));
    EXPECT_EQ(numberEntryHit(at, entry, 80, 95), (NumberEntryHit{.part = NumberEntryPart::RIGHT_ARROW}));
    for (int place = 0; place < 3; ++place) {
        EXPECT_EQ(numberEntryHit(at, entry, 56 + 8 * place, 88),
                  (NumberEntryHit{.part = NumberEntryPart::DIGIT, .digit = place}));
    }
    EXPECT_FALSE(numberEntryHit(at, entry, 56, 80)) << "over a digit that is not picked";
    EXPECT_FALSE(numberEntryHit(at, entry, 88, 88));
    EXPECT_FALSE(numberEntryHit(at, entry, 64, 104));

    const NumberEntry top = opened(255, 0, 255, 3, 0);
    EXPECT_FALSE(numberEntryHit(at, top, 56, 80)) << "no up arrow at the top of the range";
    EXPECT_FALSE(numberEntryHit(at, top, 48, 88)) << "no left arrow on the first place";
}
