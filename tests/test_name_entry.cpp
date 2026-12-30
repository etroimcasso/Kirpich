// The shared name screen - behavioral tests over its logic (src/systems/name_entry.h), the field rows it shares with
// the connect screens (src/systems/field_row.h), and its picture (src/render/components/name_entry.h). The profile's
// username and the rotation editor's save each drive it in their own test files; here it is driven alone.

#include <gtest/gtest.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <optional>
#include <span>
#include <string_view>
#include <variant>
#include <vector>

#include <kirpich/action.h>

#include "data/sfx.h"
#include "render/components/glyphs.h"
#include "render/components/name_entry.h"
#include "render/components/text_field.h"
#include "render/glyph_extras.h"  // kUnderscoreCell
#include "render/tile_atlas.h"
#include "retropp/input.h"
#include "systems/game_context.h"
#include "systems/name_entry.h"
#include "systems/settings_screen.h"  // kScreenBlinkFrames
#include "systems/text_field.h"
#include "state/platform.h"

namespace {

namespace sys = kirpich::systems;
using kirpich::Action;
using kirpich::SquareSfxId;
using kirpich::render::Glyphs;
using sys::GameContext;
using sys::NameEntry;
using sys::NameEntryResult;
using sys::NameEntryRow;

retropp::ActionSet actionSet(std::initializer_list<Action> as) {
    retropp::ActionSet s;
    for (const Action a : as) s.set(retropp::actionId(a), true);
    return s;
}

struct Screen {
    GameContext game;
    NameEntry   entry;

    explicit Screen(std::string_view text = "ab") { sys::openNameEntry(game, entry, 8, text); }

    // One frame with `as` newly pressed (and held), `typed` typed and the mouse as given, off the picture unless it is.
    NameEntryResult frame(std::initializer_list<Action> as = {}, sys::PointerState mouse = {},
                          std::string_view typed = {}) {
        game.joypad.pointer = mouse;
        game.joypad.pressed = actionSet(as);
        game.joypad.held    = actionSet(as);
        game.joypad.typed   = {};
        for (const char c : typed) game.joypad.typed.push_back(c);
        game.audioCues = sys::AudioCues{};
        return sys::nameEntryFrame(game, entry);
    }

    NameEntryResult click(int x, int y) { return frame({}, {.cursor = {x, y}, .onScreen = true, .clicked = true}); }
    NameEntryResult hover(int x, int y) { return frame({}, {.cursor = {x, y}, .onScreen = true, .moved = true}); }
    NameEntryResult rightClick() {
        return frame({}, {.cursor = {80, 40}, .onScreen = true, .rightClicked = true});
    }
};

// The middle of a choice's words, and a point on the field's row clear of its places.
constexpr int kChoiceMidX = kirpich::render::kNameEntryChoiceX + 4;
constexpr int confirmY() { return kirpich::render::nameEntryChoiceY(NameEntryRow::CONFIRM) + 4; }
constexpr int cancelY() { return kirpich::render::nameEntryChoiceY(NameEntryRow::CANCEL) + 4; }
constexpr int kFieldRowX = 8;
constexpr int kFieldRowY = 66;

// ── The pictures' atlas ─────────────────────────────────────────────────────────────────────────

constexpr std::uint8_t kRamp = 3;

kirpich::render::TileAtlas makeAtlas() {
    kirpich::render::TileAtlas atlas{
        .font             = static_cast<retropp::AtlasId>(11),
        .copyrightTitle   = static_cast<retropp::AtlasId>(22),
        .gameplay         = static_cast<retropp::AtlasId>(33),
        .multiplayerBuran = static_cast<retropp::AtlasId>(44),
    };
    atlas.glyphExtras = static_cast<retropp::AtlasId>(55);
    for (std::size_t ramp = 0; ramp < kirpich::render::kShadeRampCount; ++ramp) {
        auto&      set = atlas.palettes[ramp];
        const auto id  = [ramp](int kind) { return static_cast<retropp::PaletteId>(1000 * kind + ramp); };
        set.font               = id(1);
        set.content            = id(2);
        set.fontSprite         = id(4);
        set.sprite0            = id(5);
        set.fontSpriteDim      = id(7);
        set.fontSpriteSelected = id(9);
    }
    return atlas;
}

const kirpich::render::TileAtlas kAtlas = makeAtlas();

std::vector<retropp::Sprite> contentOf(const NameEntry& entry, bool blinkOn = true) {
    const retropp::DrawLayer layer =
        kirpich::render::NameEntryLayer("name", "username", entry, blinkOn, kAtlas, kRamp);
    const auto sprites = std::get<retropp::SpriteContent>(layer.content).sprites;
    return {sprites.begin(), sprites.end()};
}

bool has(std::span<const retropp::Sprite> content, std::string_view key) {
    return std::any_of(content.begin(), content.end(),
                       [key](const retropp::Sprite& s) { return s.key.value == key; });
}

bool drawn(std::span<const retropp::Sprite> content, const kirpich::render::Sprites& expected) {
    return !expected.empty() &&
           std::all_of(expected.begin(), expected.end(), [&](const retropp::Sprite& want) {
               return std::any_of(content.begin(), content.end(), [&](const retropp::Sprite& got) {
                   return got.key.value == want.key.value && got.tile == want.tile &&
                          got.palette == want.palette && got.x == want.x && got.y == want.y;
               });
           });
}

}  // namespace

// ── Opening ─────────────────────────────────────────────────────────────────────────────────────

// It opens on the field's row with the field not entered: the press is what enters it.
TEST(NameEntry, ItOpensOnTheFieldsRowNotEntered) {
    GameContext game;
    game.flow.keyRepeatTimer   = 7;
    game.screens.cursorVisible = false;
    NameEntry entry{.row = NameEntryRow::CANCEL, .entered = true};
    sys::openNameEntry(game, entry, 8, "neon");
    EXPECT_EQ(entry.row, NameEntryRow::FIELD);
    EXPECT_FALSE(entry.entered);
    EXPECT_FALSE(sys::nameEntryTyping(entry)) << "no text input until the field is entered";
    EXPECT_EQ(sys::textFieldValue(entry.field), "neon");
    EXPECT_EQ(entry.field.limit, 8u);
    EXPECT_EQ(entry.field.place, 0u);
    EXPECT_EQ(entry.field.entry, sys::TextFieldEntry::IN_ORDER);
    EXPECT_EQ(entry.field.wheel, sys::kNameWheel);
    EXPECT_EQ(entry.mouseHere, kirpich::kFingerIsThePointer);
    EXPECT_EQ(game.flow.keyRepeatTimer, 0);
    EXPECT_TRUE(game.screens.cursorVisible);
    EXPECT_EQ(game.flow.timer1, sys::kScreenBlinkFrames);
    EXPECT_EQ(game.audioCues.square, SquareSfxId::NONE);
}

TEST(NameEntry, TextLongerThanTheFieldIsCut) {
    GameContext game;
    NameEntry   entry;
    sys::openNameEntry(game, entry, 3, "abcdef");
    EXPECT_EQ(sys::textFieldValue(entry.field), "abc");
}

// ── On a row ────────────────────────────────────────────────────────────────────────────────────

TEST(NameEntry, AEntersTheFieldAndOnlyThenDoesItTakeTheKeys) {
    Screen s;
    EXPECT_EQ(s.frame({}, {}, "xy"), NameEntryResult::EDITING);
    EXPECT_EQ(sys::textFieldValue(s.entry.field), "ab") << "typing on the row writes nothing";
    EXPECT_EQ(s.frame({Action::Confirm}), NameEntryResult::EDITING);
    EXPECT_TRUE(s.entry.entered);
    EXPECT_TRUE(sys::nameEntryTyping(s.entry));
    EXPECT_EQ(s.game.audioCues.square, SquareSfxId::TINK);
    s.frame({}, {}, "x");
    EXPECT_EQ(sys::textFieldValue(s.entry.field), "xb");
}

TEST(NameEntry, UpAndDownWalkTheThreeRowsAndStopAtEitherEnd) {
    Screen s;
    s.frame({Action::MenuUp});
    EXPECT_EQ(s.entry.row, NameEntryRow::FIELD) << "an end stop";
    EXPECT_EQ(s.game.audioCues.square, SquareSfxId::NONE);
    EXPECT_EQ(s.entry.field.text[0], 'a') << "Up on the row does not turn the field";
    s.frame({Action::MenuDown});
    EXPECT_EQ(s.entry.row, NameEntryRow::CONFIRM);
    EXPECT_EQ(s.game.audioCues.square, SquareSfxId::TINK);
    s.frame({Action::MenuDown});
    EXPECT_EQ(s.entry.row, NameEntryRow::CANCEL);
    s.frame({Action::MenuDown});
    EXPECT_EQ(s.entry.row, NameEntryRow::CANCEL) << "an end stop";
    EXPECT_EQ(s.game.audioCues.square, SquareSfxId::NONE);
    s.frame({Action::MenuUp});
    s.frame({Action::MenuUp});
    EXPECT_EQ(s.entry.row, NameEntryRow::FIELD);
    EXPECT_FALSE(s.entry.entered);
}

TEST(NameEntry, TabOrSelectMovesOnAroundTheRows) {
    Screen s;
    s.frame({Action::NextField});
    EXPECT_EQ(s.entry.row, NameEntryRow::CONFIRM);
    s.frame({Action::NextField});
    EXPECT_EQ(s.entry.row, NameEntryRow::CANCEL);
    s.frame({Action::NextField});
    EXPECT_EQ(s.entry.row, NameEntryRow::FIELD);
    EXPECT_FALSE(s.entry.entered);
}

TEST(NameEntry, AOnAChoiceTakesItAndStartConfirmsFromAnyRow) {
    Screen confirm;
    confirm.frame({Action::MenuDown});
    EXPECT_EQ(confirm.frame({Action::Confirm}), NameEntryResult::CONFIRMED);
    Screen cancel;
    cancel.frame({Action::MenuDown});
    cancel.frame({Action::MenuDown});
    EXPECT_EQ(cancel.frame({Action::Confirm}), NameEntryResult::CANCELLED);
    for (const int down : {0, 1, 2}) {
        Screen s;
        for (int i = 0; i < down; ++i) s.frame({Action::MenuDown});
        EXPECT_EQ(s.frame({Action::Start}), NameEntryResult::CONFIRMED) << down;
    }
}

TEST(NameEntry, BOrEscapeOnARowCancels) {
    for (const Action press : {Action::Back, Action::LeaveField}) {
        Screen s;
        EXPECT_EQ(s.frame({press}), NameEntryResult::CANCELLED);
    }
}

// ── In the field ────────────────────────────────────────────────────────────────────────────────

// The field's ways out leave the field with the cursor kept on its row; they do not cancel the screen.
TEST(NameEntry, TheFieldsWaysOutLeaveItForItsRow) {
    for (const Action press : {Action::Back, Action::LeaveField}) {
        Screen s;
        s.frame({Action::Confirm});
        EXPECT_EQ(s.frame({press}), NameEntryResult::EDITING);
        EXPECT_FALSE(s.entry.entered);
        EXPECT_EQ(s.entry.row, NameEntryRow::FIELD);
        EXPECT_EQ(s.game.audioCues.square, SquareSfxId::TINK);
    }
    Screen empty("");
    empty.frame({Action::Confirm});
    EXPECT_EQ(empty.frame({}, {}, "\b"), NameEntryResult::EDITING);
    EXPECT_FALSE(empty.entry.entered) << "Backspace in an empty field";
}

TEST(NameEntry, FinishingTheFieldConfirms) {
    Screen s;
    s.frame({Action::Confirm});
    EXPECT_EQ(s.frame({Action::Start}), NameEntryResult::CONFIRMED);
}

TEST(NameEntry, TabOrSelectInTheFieldLeavesItForConfirm) {
    Screen s;
    s.frame({Action::Confirm});
    s.frame({Action::NextField});
    EXPECT_EQ(s.entry.row, NameEntryRow::CONFIRM);
    EXPECT_FALSE(s.entry.entered);
}

TEST(NameEntry, InTheFieldThePadTurnsAndStepsThePlaces) {
    Screen s;
    s.frame({Action::Confirm});
    s.frame({Action::MenuUp});
    EXPECT_EQ(s.entry.field.text[0], 'b');
    s.frame({Action::MenuRight});
    EXPECT_EQ(s.entry.field.place, 1u);
    s.frame({Action::MenuLeft});
    EXPECT_EQ(s.entry.field.place, 0u);
}

// ── The mouse ───────────────────────────────────────────────────────────────────────────────────

// Hovering puts the cursor on a row and enters nothing; it does not take the cursor from an entered field.
TEST(NameEntry, HoveringMovesTheCursorButEntersNothing) {
    Screen s;
    s.game.screens.cursorVisible = false;
    s.hover(kChoiceMidX, cancelY());
    EXPECT_EQ(s.entry.row, NameEntryRow::CANCEL);
    EXPECT_TRUE(s.game.screens.cursorVisible);
    s.hover(kFieldRowX, kFieldRowY);
    EXPECT_EQ(s.entry.row, NameEntryRow::FIELD);
    EXPECT_FALSE(s.entry.entered) << "a hover never enters the field";

    s.frame({Action::Confirm});
    s.hover(kChoiceMidX, cancelY());
    EXPECT_EQ(s.entry.row, NameEntryRow::FIELD) << "the keys still go to the entered field";
    EXPECT_TRUE(s.entry.entered) << "moving the mouse never leaves the field";
    EXPECT_EQ(s.entry.pointed, static_cast<std::uint8_t>(NameEntryRow::CANCEL)) << "where the next click lands";
    EXPECT_TRUE(drawn(contentOf(s.entry), Glyphs("-", 36, 107, 8, kAtlas, kRamp)))
        << "the cursor is drawn there";
    s.frame({}, {}, "z");
    EXPECT_EQ(s.entry.field.text[0], 'z') << "and the field still takes what is typed";
    s.hover(kFieldRowX, kFieldRowY);
    EXPECT_FALSE(s.entry.pointed.has_value()) << "back on the field, nothing is pointed at";
    EXPECT_TRUE(s.entry.entered);
}

TEST(NameEntry, AClickOnTheFieldEntersItAndActsThere) {
    Screen s;
    s.click(48 + 8 + 2, 66);
    EXPECT_TRUE(s.entry.entered);
    EXPECT_EQ(s.entry.field.place, 1u) << "the pick under the click";
    EXPECT_EQ(s.entry.field.text[0], 'a');
    s.click(48 + 8 + 2, 58);
    EXPECT_EQ(s.entry.field.text[1], 'c') << "the up arrow, once entered";
    EXPECT_EQ(s.game.audioCues.square, SquareSfxId::TINK);
    s.click(48 + 8 + 2, 74);
    EXPECT_EQ(s.entry.field.text[1], 'b') << "the down arrow";
}

// Before the field is entered its arrows are not drawn, so a click where they would be enters it and turns nothing.
TEST(NameEntry, AClickOnTheUnenteredFieldsArrowTurnsNothing) {
    Screen s;
    s.click(50, 58);
    EXPECT_TRUE(s.entry.entered);
    EXPECT_EQ(s.entry.field.text[0], 'a');
}

TEST(NameEntry, AClickOnAChoiceTakesItEvenFromTheField) {
    Screen s;
    EXPECT_EQ(s.click(kChoiceMidX, confirmY()), NameEntryResult::CONFIRMED);
    Screen c;
    c.frame({Action::Confirm});
    EXPECT_EQ(c.click(kChoiceMidX, cancelY()), NameEntryResult::CANCELLED);
    EXPECT_FALSE(c.entry.entered);
}

// A right click in the entered field leaves it; anywhere else, and the back arrow, cancel.
TEST(NameEntry, TheRightButtonLeavesTheFieldFirstAndThenCancels) {
    Screen s;
    s.frame({Action::Confirm});
    EXPECT_EQ(s.rightClick(), NameEntryResult::EDITING);
    EXPECT_FALSE(s.entry.entered);
    EXPECT_EQ(s.rightClick(), NameEntryResult::CANCELLED);
    Screen b;
    b.frame({Action::Confirm});
    EXPECT_EQ(b.click(5, 5), NameEntryResult::CANCELLED) << "the back arrow leaves whatever is entered";
}

TEST(NameEntry, AClickOnNothingDoesNothing) {
    Screen s;
    s.frame({Action::MenuDown});
    EXPECT_EQ(s.click(150, 40), NameEntryResult::EDITING);
    EXPECT_EQ(s.entry.row, NameEntryRow::CONFIRM);
}

TEST(NameEntry, TheBackArrowShowsWhileTheMouseIsHere) {
    Screen s;
    EXPECT_EQ(s.entry.mouseHere, kirpich::kFingerIsThePointer);
    s.hover(80, 40);
    EXPECT_TRUE(s.entry.mouseHere);
}

// ── The picture ─────────────────────────────────────────────────────────────────────────────────

TEST(NameEntry, ThePictureDrawsTheTitleAndTheTwoChoices) {
    NameEntry  entry;
    const auto content = contentOf(entry);
    EXPECT_TRUE(drawn(content, Glyphs("username", 48, 16, 8, kAtlas, kRamp)));
    EXPECT_TRUE(drawn(content, Glyphs("confirm", 52, 96, 8, kAtlas, kRamp)));
    EXPECT_TRUE(drawn(content, Glyphs("cancel", 52, 107, 8, kAtlas, kRamp)));
    EXPECT_FALSE(has(content, "back-button"));
    entry.mouseHere = true;
    EXPECT_TRUE(has(contentOf(entry), "back-button"));
}

// Every name screen's field stands centered on the same line with an underscore in each empty place, whatever its
// length: the username's eight places and a rotation's seven alike.
TEST(NameEntry, EveryFieldShowsItsEmptyPlacesAsUnderscores) {
    for (const std::uint8_t limit : {std::uint8_t{8}, std::uint8_t{7}}) {
        GameContext game;
        NameEntry   entry;
        sys::openNameEntry(game, entry, limit, "ab");
        const kirpich::render::TextFieldLayout layout = kirpich::render::nameEntryFieldLayout(limit);
        EXPECT_EQ(layout.x, (160 - limit * 8) / 2);
        EXPECT_EQ(layout.y, 64);
        const auto content     = contentOf(entry);
        const auto underscores = std::count_if(content.begin(), content.end(), [&](const retropp::Sprite& s) {
            return s.y == 64 && s.tile == kirpich::render::kUnderscoreCell;
        });
        EXPECT_EQ(underscores, limit - 2) << "every place after `ab`";
    }
}

TEST(NameEntry, TheFieldHasItsArrowsOnlyWhileEntered) {
    NameEntry entry;
    EXPECT_FALSE(has(contentOf(entry), "name-field-up")) << "on its row, not entered";
    entry.entered = true;
    EXPECT_TRUE(has(contentOf(entry), "name-field-up"));
    EXPECT_TRUE(has(contentOf(entry), "name-field-down"));
}

// The cursor stands before the row it is on - the field's, left of its first place, or a choice's - while the blink is
// on, and not while the field is entered, where the field's own pick blinks.
TEST(NameEntry, TheCursorStandsBeforeItsRow) {
    GameContext game;
    NameEntry   entry;
    sys::openNameEntry(game, entry, 8, "");
    EXPECT_TRUE(drawn(contentOf(entry), Glyphs("-", 32, 64, 8, kAtlas, kRamp))) << "the field's row";
    entry.row = NameEntryRow::CANCEL;
    EXPECT_TRUE(drawn(contentOf(entry), Glyphs("-", 36, 107, 8, kAtlas, kRamp)));
    const auto off = contentOf(entry, false);
    EXPECT_FALSE(std::any_of(off.begin(), off.end(),
                             [](const retropp::Sprite& s) { return s.x == 36 && s.y == 107; }));
    entry.row     = NameEntryRow::FIELD;
    entry.entered = true;
    const auto in = contentOf(entry);
    EXPECT_FALSE(std::any_of(in.begin(), in.end(), [](const retropp::Sprite& s) { return s.x == 32; }));
}

TEST(NameEntry, EachRowIsTheScreensWidthAndTheChoicesMeet) {
    using kirpich::render::nameEntryRowAt;
    EXPECT_EQ(nameEntryRowAt(0, 56), NameEntryRow::FIELD) << "the up arrow's top";
    EXPECT_EQ(nameEntryRowAt(159, 79), NameEntryRow::FIELD) << "the down arrow's bottom";
    EXPECT_EQ(nameEntryRowAt(80, 55), std::nullopt);
    EXPECT_EQ(nameEntryRowAt(80, 80), std::nullopt);
    const int top = kirpich::render::nameEntryChoiceY(NameEntryRow::CONFIRM) - 1;
    EXPECT_EQ(nameEntryRowAt(0, top), NameEntryRow::CONFIRM);
    EXPECT_EQ(nameEntryRowAt(0, top - 1), std::nullopt);
    EXPECT_EQ(nameEntryRowAt(159, top + 11), NameEntryRow::CANCEL);
    EXPECT_EQ(nameEntryRowAt(159, top + 22), std::nullopt);
    EXPECT_EQ(nameEntryRowAt(160, top), std::nullopt);
}

// A click on no row leaves the entered field, what is written standing, and cancels nothing.
TEST(NameEntry, AClickOnNoRowLeavesTheField) {
    Screen s;
    s.frame({Action::Confirm});
    ASSERT_TRUE(s.entry.entered);
    EXPECT_EQ(s.click(80, 30), NameEntryResult::EDITING);
    EXPECT_FALSE(s.entry.entered);
    EXPECT_EQ(s.entry.field.text[0], 'a');
}
