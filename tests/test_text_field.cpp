// The text field the pad and the keyboard write together: opening it, the wheel, the pick's end stops,
// what a typed character does at each place, and the value read back.

#include <gtest/gtest.h>

#include <string>
#include <string_view>

#include "systems/text_field.h"

using kirpich::systems::kTextFieldCapacity;
using kirpich::systems::kTextFieldWheel;
using kirpich::systems::moveTextFieldPlace;
using kirpich::systems::openTextField;
using kirpich::systems::TextField;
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
