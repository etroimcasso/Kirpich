// The text field the pad and the keyboard write together (src/systems/text_field.h): opening it, the
// wheel, the pick's end stops, what a typed character does at each place, the value read back, and a
// frame of input on it; and its picture (src/render/components/text_field.h).

#include <gtest/gtest.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <optional>
#include <string>
#include <string_view>

#include <kirpich/action.h>

#include "data/sfx.h"
#include "render/components/glyphs.h"
#include "render/components/text_field.h"
#include "render/tile_atlas.h"
#include "retropp/input.h"
#include "systems/game_context.h"
#include "systems/input.h"
#include "systems/text_field.h"

using kirpich::Action;
using kirpich::SquareSfxId;
using kirpich::render::TextFieldLayout;
using kirpich::render::TextFieldLook;
using kirpich::systems::GameContext;
using kirpich::systems::kTextFieldCapacity;
using kirpich::systems::kTextFieldWheel;
using kirpich::systems::moveTextFieldPlace;
using kirpich::systems::openTextField;
using kirpich::systems::TextField;
using kirpich::systems::TextFieldEntry;
using kirpich::systems::textFieldFrame;
using kirpich::systems::TextFieldResult;
using kirpich::systems::textFieldValue;
using kirpich::systems::turnTextField;
using kirpich::systems::typeIntoTextField;

namespace {

TextField opened(std::uint8_t limit) {
    TextField field;
    // Something written first, so opening is seen to clear it.
    field.text.fill('x');
    field.place = 3;
    openTextField(field, limit);
    return field;
}

// A seven-place field walked in order, on a wheel of its own that has no colon.
constexpr std::string_view kShortWheel = "ab-9 ";

TextField openedInOrder(std::string_view text = {}) {
    TextField field;
    openTextField(field, 7, kShortWheel, TextFieldEntry::IN_ORDER);
    typeIntoTextField(field, text);
    field.place = 0;
    return field;
}

retropp::ActionSet actionSet(std::initializer_list<Action> as) {
    retropp::ActionSet s;
    for (const Action a : as) s.set(retropp::actionId(a), true);
    return s;
}

// One frame on `field` with `as` newly pressed and `typed` typed.
TextFieldResult frame(GameContext& game, TextField& field, std::initializer_list<Action> as = {},
                      std::string_view typed = {}) {
    game.joypad.pressed = actionSet(as);
    game.joypad.held    = actionSet(as);
    game.joypad.typed   = {};
    for (const char c : typed) game.joypad.typed.push_back(c);
    game.audioCues = {};
    return textFieldFrame(game, field);
}

constexpr std::uint8_t kRamp = 3;

kirpich::render::TileAtlas makeAtlas() {
    kirpich::render::TileAtlas atlas{.font = static_cast<retropp::AtlasId>(11)};
    auto&                      set = atlas.palettes[kRamp];
    set.fontSprite                 = static_cast<retropp::PaletteId>(4);
    set.fontSpriteDim              = static_cast<retropp::PaletteId>(7);
    set.fontSpriteSelected         = static_cast<retropp::PaletteId>(9);
    return atlas;
}

const kirpich::render::TileAtlas kAtlas = makeAtlas();

std::optional<retropp::Sprite> named(const kirpich::render::Sprites& sprites, std::string_view key) {
    for (const retropp::Sprite& s : sprites) {
        if (s.key.value == key) return s;
    }
    return std::nullopt;
}

std::string glyphKey(int x, int y) {
    return "glyph-" + std::to_string(x) + "-" + std::to_string(y);
}

}  // namespace

TEST(TextField, OpensBlankAtTheFirstPlace) {
    const TextField field = opened(16);
    EXPECT_EQ(field.limit, 16);
    EXPECT_EQ(field.place, 0);
    EXPECT_EQ(std::string(field.text.begin(), field.text.end()), std::string(kTextFieldCapacity, ' '));
    EXPECT_TRUE(textFieldValue(field).empty());
}

TEST(TextField, ADefaultFieldIsEmpty) {
    const TextField field;
    EXPECT_TRUE(textFieldValue(field).empty());
    EXPECT_EQ(field.limit, kTextFieldCapacity);
}

TEST(TextField, TheLimitIsHeldToTheCapacityAndToOnePlace) {
    EXPECT_EQ(opened(200).limit, kTextFieldCapacity);
    EXPECT_EQ(opened(0).limit, 1);
}

TEST(TextField, TheWheelTurnsForwardRoundTheRing) {
    TextField field = opened(4);
    turnTextField(field, +1);
    EXPECT_EQ(field.text[0], 'a');
    turnTextField(field, +1);
    EXPECT_EQ(field.text[0], 'b');
    // The whole ring brings it back.
    turnTextField(field, static_cast<int>(kTextFieldWheel.size()));
    EXPECT_EQ(field.text[0], 'b');
}

TEST(TextField, TheWheelTurnsBackPastTheSpace) {
    TextField field = opened(4);
    turnTextField(field, -1);
    EXPECT_EQ(field.text[0], ':');
    turnTextField(field, +2);
    EXPECT_EQ(field.text[0], 'a');
    turnTextField(field, -1);
    EXPECT_EQ(field.text[0], ' ');
}

TEST(TextField, ACharacterTheWheelLacksTurnsAsTheSpaceDoes) {
    TextField field = opened(4);
    field.text[0] = '#';
    turnTextField(field, +1);
    EXPECT_EQ(field.text[0], 'a');
    field.text[0] = '#';
    turnTextField(field, -1);
    EXPECT_EQ(field.text[0], ':');
}

TEST(TextField, ThePickStopsAtBothEnds) {
    TextField field = opened(3);
    EXPECT_FALSE(moveTextFieldPlace(field, -1));
    EXPECT_EQ(field.place, 0);
    EXPECT_TRUE(moveTextFieldPlace(field, +1));
    EXPECT_TRUE(moveTextFieldPlace(field, +1));
    EXPECT_EQ(field.place, 2);
    EXPECT_FALSE(moveTextFieldPlace(field, +1));
    EXPECT_EQ(field.place, 2);
}

TEST(TextField, AClickPicksAPlaceUpToTheEndOfTheText) {
    TextField field = opened(6);
    kirpich::systems::pickTextFieldPlace(field, 4);
    EXPECT_EQ(field.place, 0) << "nothing is written";
    typeIntoTextField(field, "abc");
    for (const auto& [asked, picked] : {std::pair{1, 1}, std::pair{3, 3}, std::pair{5, 3}, std::pair{-1, 0}}) {
        kirpich::systems::pickTextFieldPlace(field, asked);
        EXPECT_EQ(field.place, picked) << asked;
    }
    typeIntoTextField(field, "abcdef");
    kirpich::systems::pickTextFieldPlace(field, 5);
    EXPECT_EQ(field.place, 5) << "a full field has no place past its text";
}

TEST(TextField, TypedTextLandsAtThePickAndMovesItOn) {
    TextField field = opened(16);
    typeIntoTextField(field, "10.0.0.2:4");
    EXPECT_EQ(textFieldValue(field), "10.0.0.2:4");
    EXPECT_EQ(field.place, 10);
}

TEST(TextField, CapitalsAreWrittenLowercase) {
    TextField field = opened(16);
    typeIntoTextField(field, "Host-A");
    EXPECT_EQ(textFieldValue(field), "host-a");
}

TEST(TextField, ACharacterOutsideTheWheelIsDropped) {
    TextField field = opened(16);
    typeIntoTextField(field, "a[b]_c");
    EXPECT_EQ(textFieldValue(field), "abc");
    EXPECT_EQ(field.place, 3);
}

TEST(TextField, AMultiByteSequenceIsDroppedWhole) {
    TextField field = opened(16);
    typeIntoTextField(field, "a\xC3\xA9" "b\xE2\x82\xAC" "c");  // a, e-acute, b, the euro sign, c
    EXPECT_EQ(textFieldValue(field), "abc");
}

TEST(TextField, BackspaceClearsThePlaceBeforeAndMovesBack) {
    TextField field = opened(16);
    typeIntoTextField(field, "abc\b");
    EXPECT_EQ(textFieldValue(field), "ab");
    EXPECT_EQ(field.place, 2);
    typeIntoTextField(field, "\b\bz");
    EXPECT_EQ(textFieldValue(field), "z");
    EXPECT_EQ(field.place, 1);
}

// A place the pick stands on is cleared where it is: the first place after the wheel has turned it, and
// the last place of a full field, which no Backspace could otherwise reach.
TEST(TextField, BackspaceClearsAWrittenPickInPlace) {
    TextField turned = opened(16);
    turnTextField(turned, +1);
    EXPECT_FALSE(typeIntoTextField(turned, "\b"));
    EXPECT_TRUE(textFieldValue(turned).empty());
    EXPECT_EQ(turned.place, 0);

    TextField full = opened(3);
    typeIntoTextField(full, "abc");
    EXPECT_FALSE(typeIntoTextField(full, "\b\b\b"));
    EXPECT_TRUE(textFieldValue(full).empty());
    EXPECT_EQ(full.place, 0);
}

// A Backspace with nothing to clear is answered, and what was typed after it is dropped; one that
// clears the last character is not.
TEST(TextField, BackspaceWithNothingToClearIsAnswered) {
    TextField field = opened(16);
    EXPECT_TRUE(typeIntoTextField(field, "\bx"));
    EXPECT_TRUE(textFieldValue(field).empty());
    EXPECT_FALSE(typeIntoTextField(field, "a\b"));
    EXPECT_TRUE(typeIntoTextField(field, "\b"));

    // An empty field, its pick moved along: nothing to clear there either.
    moveTextFieldPlace(field, +3);
    EXPECT_TRUE(typeIntoTextField(field, "\b"));
    EXPECT_FALSE(typeIntoTextField(field, ""));
}

TEST(TextField, TypingAtTheLastPlaceReplacesItAndStays) {
    TextField field = opened(3);
    typeIntoTextField(field, "abcd");
    EXPECT_EQ(textFieldValue(field), "abd");
    EXPECT_EQ(field.place, 2);
}

TEST(TextField, TheValueStopsAtTheLastNonSpace) {
    TextField field = opened(8);
    typeIntoTextField(field, "a b");
    EXPECT_EQ(textFieldValue(field), "a b");
}

// The pad and the keyboard on one field: the pad turns two places, the keys write three, the pad
// steps back one and turns it.
TEST(TextField, ThePadAndTheKeysWriteOneField) {
    TextField field = opened(16);
    turnTextField(field, +1);  // a
    moveTextFieldPlace(field, +1);
    turnTextField(field, +2);  // b
    moveTextFieldPlace(field, +1);
    typeIntoTextField(field, "xyz");
    EXPECT_EQ(field.place, 5);
    moveTextFieldPlace(field, -1);
    turnTextField(field, +1);  // z turns to 0
    EXPECT_EQ(textFieldValue(field), "abxy0");
}

// ── A field's own wheel ──────────────────────────────────────────────────────────────────────────

// A field opened with nothing more than its length is the connect screens': the address wheel, walked
// freely.
TEST(TextField, AFieldIsFreeOnTheAddressWheelUnlessTold) {
    const TextField field = opened(16);
    EXPECT_EQ(field.wheel, kTextFieldWheel);
    EXPECT_EQ(field.entry, TextFieldEntry::FREE);
}

// The wheel a field is opened with is the ring it turns and the characters it keeps.
TEST(TextField, AFieldTurnsAndKeepsItsOwnWheel) {
    TextField field = openedInOrder();
    turnTextField(field, -1);
    EXPECT_EQ(field.text[0], '9');
    turnTextField(field, +2);
    EXPECT_EQ(field.text[0], 'a');

    typeIntoTextField(field, "9:cb");
    EXPECT_EQ(textFieldValue(field), "9b");
    TextField address = opened(7);
    typeIntoTextField(address, "9:cb");
    EXPECT_EQ(textFieldValue(address), "9:cb");
}

// Reopening a field returns it to the defaults, so a field used in order and then freely keeps nothing.
TEST(TextField, OpeningSetsTheWheelAndTheEntryAfresh) {
    TextField field = openedInOrder("ab");
    openTextField(field, 16);
    EXPECT_EQ(field, opened(16));
}

// ── A frame on a field ───────────────────────────────────────────────────────────────────────────

// Start finishes, NextField asks for the next field and Escape backs out, from any place of either
// kind, and none of them cues or writes.
TEST(TextField, TheScreensPressesAreAnswered) {
    GameContext game;
    for (TextField field : {opened(7), openedInOrder()}) {
        typeIntoTextField(field, "ab");
        const TextField before = field;
        EXPECT_EQ(frame(game, field, {Action::Start}), TextFieldResult::FINISHED);
        EXPECT_EQ(game.audioCues.square, SquareSfxId::NONE);
        EXPECT_EQ(frame(game, field, {Action::NextField}), TextFieldResult::NEXT_FIELD);
        EXPECT_EQ(frame(game, field, {Action::LeaveField}), TextFieldResult::BACKED_OUT);
        EXPECT_EQ(game.audioCues.square, SquareSfxId::NONE);
        EXPECT_EQ(frame(game, field), TextFieldResult::EDITING);
        EXPECT_EQ(field, before);
    }
}

// A frame that carries a character and a press writes the character first.
TEST(TextField, WhatWasTypedIsWrittenBeforeThePressIsRead) {
    GameContext game;
    TextField   field = opened(7);
    EXPECT_EQ(frame(game, field, {Action::Start}, "a"), TextFieldResult::FINISHED);
    EXPECT_EQ(textFieldValue(field), "a");
    EXPECT_EQ(frame(game, field, {Action::MenuUp}, "9"), TextFieldResult::EDITING);
    EXPECT_EQ(textFieldValue(field), "a9a") << "the wheel turns the place the character moved on to";
}

// Up and Down turn the wheel with a tink, on the key repeat, in either kind of field.
TEST(TextField, TheWheelTurnsOnTheKeyRepeat) {
    for (TextField field : {opened(7), openedInOrder()}) {
        GameContext game;
        EXPECT_EQ(frame(game, field, {Action::MenuUp}), TextFieldResult::EDITING);
        EXPECT_EQ(field.text[0], 'a');
        EXPECT_EQ(game.audioCues.square, SquareSfxId::TINK);
        game.joypad.pressed = {};
        for (int i = 1; i < kirpich::systems::kKeyRepeatInitialDelay; ++i) {
            EXPECT_EQ(textFieldFrame(game, field), TextFieldResult::EDITING);
        }
        EXPECT_EQ(field.text[0], 'a');
        EXPECT_EQ(textFieldFrame(game, field), TextFieldResult::EDITING);
        EXPECT_EQ(field.text[0], 'b');
        EXPECT_EQ(frame(game, field, {Action::MenuDown}), TextFieldResult::EDITING);
        EXPECT_EQ(field.text[0], 'a');
    }
}

// A FREE field: A and Right forward, B and Left back, silently, A never finishing; B backs out on the
// first place and in an empty field.
TEST(TextField, AFreeFieldIsWalkedBothWays) {
    GameContext game;
    TextField   field = opened(3);
    typeIntoTextField(field, "ab");
    field.place = 0;
    for (const std::uint8_t place : {1, 2, 2}) {
        EXPECT_EQ(frame(game, field, {Action::Confirm}), TextFieldResult::EDITING);
        EXPECT_EQ(field.place, place);
        EXPECT_EQ(game.audioCues.square, SquareSfxId::NONE);
    }
    EXPECT_EQ(textFieldValue(field), "ab") << "a blank place reached stays blank";
    EXPECT_EQ(frame(game, field, {Action::MenuLeft}), TextFieldResult::EDITING);
    EXPECT_EQ(field.place, 1);
    EXPECT_EQ(frame(game, field, {Action::MenuRight}), TextFieldResult::EDITING);
    EXPECT_EQ(field.place, 2);
    EXPECT_EQ(frame(game, field, {Action::Back}), TextFieldResult::EDITING);
    EXPECT_EQ(frame(game, field, {Action::Back}), TextFieldResult::EDITING);
    EXPECT_EQ(field.place, 0);
    EXPECT_EQ(frame(game, field, {Action::Back}), TextFieldResult::BACKED_OUT);

    TextField empty = opened(3);
    empty.place     = 2;
    EXPECT_EQ(frame(game, empty, {Action::Back}), TextFieldResult::BACKED_OUT);
}

// An IN_ORDER field: A moves on with the screen-change cue, a blank place starting at `a`, and finishes
// on the last; Left and Right step the pick through the field in silence, stopping at either end and changing
// no place; B moves back in silence, through an empty field too, and backs out on the first place.
TEST(TextField, AnInOrderFieldIsWalkedAPlaceAtATime) {
    GameContext game;
    TextField   field = openedInOrder("9b");
    for (std::uint8_t place = 1; place < 7; ++place) {
        EXPECT_EQ(frame(game, field, {Action::Confirm}), TextFieldResult::EDITING);
        EXPECT_EQ(field.place, place);
        EXPECT_EQ(game.audioCues.square, SquareSfxId::CHANGE_SCREEN);
    }
    EXPECT_EQ(textFieldValue(field), "9baaaaa");
    EXPECT_EQ(frame(game, field, {Action::Confirm}), TextFieldResult::FINISHED);
    EXPECT_EQ(game.audioCues.square, SquareSfxId::NONE);

    const std::string_view written = "9baaaaa";
    EXPECT_EQ(frame(game, field, {Action::MenuRight}), TextFieldResult::EDITING);
    EXPECT_EQ(field.place, 6) << "the last place is an end stop";
    EXPECT_EQ(frame(game, field, {Action::MenuLeft}), TextFieldResult::EDITING);
    EXPECT_EQ(field.place, 5);
    EXPECT_EQ(game.audioCues.square, SquareSfxId::NONE);
    EXPECT_EQ(frame(game, field, {Action::Back}), TextFieldResult::EDITING);
    EXPECT_EQ(field.place, 4);
    EXPECT_EQ(game.audioCues.square, SquareSfxId::NONE);
    EXPECT_EQ(frame(game, field, {Action::MenuRight}), TextFieldResult::EDITING);
    EXPECT_EQ(field.place, 5);
    for (int i = 0; i < 6; ++i) {
        frame(game, field, {Action::MenuLeft});
    }
    EXPECT_EQ(field.place, 0) << "the first place is an end stop";
    EXPECT_EQ(textFieldValue(field), written) << "stepping changes no place";

    TextField empty = openedInOrder();
    empty.place     = 1;
    EXPECT_EQ(frame(game, empty, {Action::Back}), TextFieldResult::EDITING);
    EXPECT_EQ(frame(game, empty, {Action::Back}), TextFieldResult::BACKED_OUT);
}

// Backspace backs out of an empty field only. On a blank first place with text after it, it does nothing,
// and what was typed after it is written.
TEST(TextField, BackspaceOnABlankFirstPlace) {
    GameContext game;
    TextField   free = opened(7);
    typeIntoTextField(free, " ab");
    free.place = 0;
    for (TextField field : {free, openedInOrder(" ab")}) {
        EXPECT_EQ(frame(game, field, {}, "\b\b"), TextFieldResult::EDITING);
        EXPECT_EQ(textFieldValue(field), " ab");
        EXPECT_EQ(frame(game, field, {}, "\b9"), TextFieldResult::EDITING);
        EXPECT_EQ(textFieldValue(field), "9ab");
    }
    for (TextField empty : {opened(7), openedInOrder()}) {
        EXPECT_EQ(frame(game, empty, {}, "\b"), TextFieldResult::BACKED_OUT);
    }
}

// A field told to ignore a held Backspace drops its repeats, however long they go on, and keeps what
// else is typed; once the key has been quiet for kHeldBackspaceTicks it clears again.
TEST(TextField, AHeldBackspaceIsIgnoredUntilItIsLetGo) {
    GameContext game;
    TextField   field = opened(7);
    typeIntoTextField(field, "ab");
    field.place = 0;
    kirpich::systems::ignoreHeldBackspace(field);
    for (int i = 0; i < 200; ++i) {
        EXPECT_EQ(frame(game, field, {}, i % 6 == 0 ? "\b" : ""), TextFieldResult::EDITING);
    }
    EXPECT_EQ(textFieldValue(field), "ab");
    frame(game, field, {}, "\b9");
    EXPECT_EQ(textFieldValue(field), "9b");
    for (int i = 0; i < kirpich::systems::kHeldBackspaceTicks; ++i) frame(game, field);
    EXPECT_EQ(frame(game, field, {}, "\b"), TextFieldResult::EDITING);
    EXPECT_EQ(textFieldValue(field), "9");
}

// ── The picture ──────────────────────────────────────────────────────────────────────────────────

// Each look draws every place in its own ink; only the focused one has arrows, and only its pick
// blinks.
TEST(TextField, TheLooks) {
    TextField field = opened(4);
    typeIntoTextField(field, "ab9-");
    field.place = 2;
    const TextFieldLayout at{.x = 40, .y = 64};
    const auto&           set = kAtlas.palettes[kRamp];
    struct Case {
        TextFieldLook      look;
        retropp::PaletteId palette;
    };
    for (const Case& c : {Case{TextFieldLook::PLAIN, set.fontSprite},
                          Case{TextFieldLook::FOCUSED, set.fontSpriteSelected},
                          Case{TextFieldLook::DIMMED, set.fontSpriteDim}}) {
        for (const bool blinkOn : {false, true}) {
            const bool focused = c.look == TextFieldLook::FOCUSED;
            const auto sprites =
                kirpich::render::TextField("field", field, at, c.look, blinkOn, kAtlas, kRamp);
            for (int i = 0; i < 4; ++i) {
                const auto glyph = named(sprites, glyphKey(40 + 8 * i, 64));
                ASSERT_EQ(glyph.has_value(), !focused || i != 2 || blinkOn) << "place " << i;
                if (glyph) EXPECT_EQ(glyph->palette, c.palette);
            }
            const auto up   = named(sprites, "field-up");
            const auto down = named(sprites, "field-down");
            ASSERT_EQ(up.has_value(), focused);
            ASSERT_EQ(down.has_value(), focused);
            if (focused) {
                EXPECT_EQ(up->x, 56);
                EXPECT_EQ(up->y, 56);
                EXPECT_EQ(down->x, 56);
                EXPECT_EQ(down->y, 72);
            }
        }
    }
}

// The places break into lines of `placesPerLine`, the arrows following the pick; an empty place draws
// what the layout says, or nothing.
TEST(TextField, TheLinesAndTheEmptyPlaces) {
    TextField field = opened(6);
    typeIntoTextField(field, "abcd");
    const auto lines = kirpich::render::TextField(
        "field", field,
        {.x = 16, .y = 48, .placesPerLine = 3, .lineGap = 20, .emptyPlace = "-"},
        TextFieldLook::FOCUSED, true, kAtlas, kRamp);
    EXPECT_TRUE(named(lines, glyphKey(32, 48))) << "place 2 ends the first line";
    EXPECT_TRUE(named(lines, glyphKey(16, 68))) << "place 3 starts the second";
    const auto empty = named(lines, glyphKey(32, 68));
    ASSERT_TRUE(empty);
    EXPECT_EQ(empty->tile,
              kirpich::render::SelectedGlyphs("-", 32, 68, 8, kAtlas, kRamp).front().tile);
    const auto up = named(lines, "field-up");
    ASSERT_TRUE(up);
    EXPECT_EQ(up->x, 24);
    EXPECT_EQ(up->y, 60);

    const auto blank = kirpich::render::TextField("field", field, {.x = 16, .y = 48},
                                                  TextFieldLook::PLAIN, true, kAtlas, kRamp);
    EXPECT_EQ(blank.size(), 4u) << "a blank place takes its place and draws nothing";
}
