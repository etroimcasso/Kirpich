// The shared name screen - behavioral tests over its logic (src/systems/name_entry.h) and its picture
// (src/render/components/name_entry.h). The profile's username and the rotation editor's save each drive it in their
// own test files; here it is driven alone, with a field laid out as the profile's is.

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

    // One frame with `as` newly pressed (and held) and the mouse as given, off the picture unless it is.
    NameEntryResult frame(std::initializer_list<Action> as = {}, sys::PointerState mouse = {}) {
        game.joypad.pointer = mouse;
        game.joypad.pressed = actionSet(as);
        game.joypad.held    = actionSet(as);
        game.joypad.typed   = {};
        game.audioCues      = sys::AudioCues{};
        return sys::nameEntryFrame(game, entry);
    }

    NameEntryResult click(int x, int y) {
        return frame({}, {.cursor = {x, y}, .onScreen = true, .clicked = true});
    }
};

// The middle of a choice's words.
constexpr int kChoiceMidX = kirpich::render::kNameEntryChoiceX + 4;
constexpr int confirmY() { return kirpich::render::nameEntryChoiceY(NameEntryRow::CONFIRM) + 4; }
constexpr int cancelY() { return kirpich::render::nameEntryChoiceY(NameEntryRow::CANCEL) + 4; }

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

TEST(NameEntry, ItOpensHoldingTheTextWithTheCursorOnTheField) {
    GameContext game;
    game.flow.keyRepeatTimer   = 7;
    game.screens.cursorVisible = false;
    NameEntry entry{.row = NameEntryRow::CANCEL};
    sys::openNameEntry(game, entry, 8, "neon");
    EXPECT_EQ(entry.row, NameEntryRow::FIELD);
    EXPECT_EQ(sys::textFieldValue(entry.field), "neon");
    EXPECT_EQ(entry.field.limit, 8u);
    EXPECT_EQ(entry.field.place, 0u);
    EXPECT_EQ(entry.field.entry, sys::TextFieldEntry::IN_ORDER);
    EXPECT_EQ(entry.field.wheel, sys::kNameWheel);
    EXPECT_FALSE(entry.mouseHere);
    EXPECT_EQ(game.flow.keyRepeatTimer, 0);
    EXPECT_TRUE(game.screens.cursorVisible);
    EXPECT_EQ(game.flow.timer1, sys::kScreenBlinkFrames);
    EXPECT_EQ(game.audioCues.square, SquareSfxId::NONE);
    EXPECT_TRUE(sys::nameEntryTyping(entry));
}

TEST(NameEntry, TextLongerThanTheFieldIsCut) {
    GameContext game;
    NameEntry   entry;
    sys::openNameEntry(game, entry, 3, "abcdef");
    EXPECT_EQ(sys::textFieldValue(entry.field), "abc");
}

// ── The pad and the keyboard ────────────────────────────────────────────────────────────────────

TEST(NameEntry, TabOrSelectMovesFromTheFieldToConfirmAndOnAround) {
    Screen s;
    EXPECT_EQ(s.frame({Action::NextField}), NameEntryResult::EDITING);
    EXPECT_EQ(s.entry.row, NameEntryRow::CONFIRM);
    EXPECT_EQ(s.game.audioCues.square, SquareSfxId::TINK);
    EXPECT_FALSE(sys::nameEntryTyping(s.entry)) << "no text input while a choice has the cursor";
    s.frame({Action::NextField});
    EXPECT_EQ(s.entry.row, NameEntryRow::CANCEL);
    s.frame({Action::NextField});
    EXPECT_EQ(s.entry.row, NameEntryRow::FIELD);
    EXPECT_EQ(sys::textFieldValue(s.entry.field), "ab") << "the field is as it was";
}

TEST(NameEntry, UpAndDownWalkTheChoicesUpIntoTheField) {
    Screen s;
    s.frame({Action::NextField});
    s.frame({Action::MenuDown});
    EXPECT_EQ(s.entry.row, NameEntryRow::CANCEL);
    EXPECT_EQ(s.game.audioCues.square, SquareSfxId::TINK);
    s.frame({Action::MenuDown});
    EXPECT_EQ(s.entry.row, NameEntryRow::CANCEL) << "an end stop";
    EXPECT_EQ(s.game.audioCues.square, SquareSfxId::NONE);
    s.frame({Action::MenuUp});
    EXPECT_EQ(s.entry.row, NameEntryRow::CONFIRM);
    s.frame({Action::MenuUp});
    EXPECT_EQ(s.entry.row, NameEntryRow::FIELD);
    EXPECT_EQ(s.entry.field.text[0], 'a') << "the move up does not turn the field";
}

TEST(NameEntry, BOnAChoiceReturnsToTheField) {
    Screen s;
    s.frame({Action::NextField});
    s.frame({Action::MenuDown});
    EXPECT_EQ(s.frame({Action::Back}), NameEntryResult::EDITING);
    EXPECT_EQ(s.entry.row, NameEntryRow::FIELD);
}

TEST(NameEntry, AOrStartTakesTheChoice) {
    for (const Action press : {Action::Confirm, Action::Start}) {
        Screen s;
        s.frame({Action::NextField});
        EXPECT_EQ(s.frame({press}), NameEntryResult::CONFIRMED);
        Screen c;
        c.frame({Action::NextField});
        c.frame({Action::MenuDown});
        EXPECT_EQ(c.frame({press}), NameEntryResult::CANCELLED);
    }
}

TEST(NameEntry, EscapeOnAChoiceCancels) {
    Screen s;
    s.frame({Action::NextField});
    EXPECT_EQ(s.frame({Action::LeaveField}), NameEntryResult::CANCELLED);
}

// The field keeps its own ways out: Start finishes it from any place, and B on its first place backs out.
TEST(NameEntry, TheFieldsOwnWaysOutConfirmAndCancel) {
    Screen s;
    EXPECT_EQ(s.frame({Action::Start}), NameEntryResult::CONFIRMED);
    Screen b;
    EXPECT_EQ(b.frame({Action::Back}), NameEntryResult::CANCELLED);
    Screen u;
    EXPECT_EQ(u.frame({Action::MenuUp}), NameEntryResult::EDITING);
    EXPECT_EQ(u.entry.field.text[0], 'b') << "Up turns the place";
}

// ── The mouse ───────────────────────────────────────────────────────────────────────────────────

TEST(NameEntry, MovingTheMouseOntoAChoicePutsTheCursorThere) {
    Screen s;
    s.game.screens.cursorVisible = false;
    s.frame({}, {.cursor = {kChoiceMidX, cancelY()}, .onScreen = true, .moved = true});
    EXPECT_EQ(s.entry.row, NameEntryRow::CANCEL);
    EXPECT_TRUE(s.game.screens.cursorVisible);
    s.frame({}, {.cursor = {kChoiceMidX, confirmY()}, .onScreen = true, .moved = true});
    EXPECT_EQ(s.entry.row, NameEntryRow::CONFIRM);
}

TEST(NameEntry, AClickOnAChoiceTakesIt) {
    Screen s;
    EXPECT_EQ(s.click(kChoiceMidX, confirmY()), NameEntryResult::CONFIRMED);
    Screen c;
    EXPECT_EQ(c.click(kChoiceMidX, cancelY()), NameEntryResult::CANCELLED);
}

TEST(NameEntry, TheBackArrowAndTheRightButtonCancel) {
    Screen s;
    EXPECT_EQ(s.click(5, 5), NameEntryResult::CANCELLED);
    Screen r;
    EXPECT_EQ(r.frame({}, {.cursor = {80, 40}, .onScreen = true, .rightClicked = true}),
              NameEntryResult::CANCELLED);
}

// On the field the picked place's arrows turn it and a place picks it; from a choice a click on a place brings the
// cursor back to the field, and the arrows, which are not drawn there, do nothing.
TEST(NameEntry, AClickOnTheFieldActsThereAndTakesTheCursorBack) {
    Screen s;
    EXPECT_EQ(s.click(50, 58), NameEntryResult::EDITING);
    EXPECT_EQ(s.entry.field.text[0], 'b') << "the up arrow";
    EXPECT_EQ(s.game.audioCues.square, SquareSfxId::TINK);
    s.click(50, 74);
    EXPECT_EQ(s.entry.field.text[0], 'a') << "the down arrow";

    s.frame({Action::NextField});
    s.click(50, 58);
    EXPECT_EQ(s.entry.row, NameEntryRow::CONFIRM) << "no arrow is drawn while a choice has the cursor";
    EXPECT_EQ(s.entry.field.text[0], 'a');
    s.click(48 + 8 + 2, 66);
    EXPECT_EQ(s.entry.row, NameEntryRow::FIELD);
    EXPECT_EQ(s.entry.field.place, 1u);
    EXPECT_TRUE(sys::nameEntryTyping(s.entry));
}

TEST(NameEntry, AClickOnNothingDoesNothing) {
    Screen s;
    s.frame({Action::NextField});
    EXPECT_EQ(s.click(150, 40), NameEntryResult::EDITING);
    EXPECT_EQ(s.entry.row, NameEntryRow::CONFIRM);
}

TEST(NameEntry, TheBackArrowShowsWhileTheMouseIsHere) {
    Screen s;
    EXPECT_FALSE(s.entry.mouseHere);
    s.frame({}, {.cursor = {80, 40}, .onScreen = true, .moved = true});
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

TEST(NameEntry, TheFieldHasItsArrowsOnlyWhileItHasTheCursor) {
    NameEntry entry;
    EXPECT_TRUE(has(contentOf(entry), "name-field-up"));
    EXPECT_TRUE(has(contentOf(entry), "name-field-down"));
    entry.row = NameEntryRow::CONFIRM;
    EXPECT_FALSE(has(contentOf(entry), "name-field-up"));
    EXPECT_FALSE(has(contentOf(entry), "name-field-down"));
}

TEST(NameEntry, TheCursorStandsBeforeAChoiceWhileTheBlinkIsOn) {
    NameEntry entry{.row = NameEntryRow::CANCEL};
    EXPECT_TRUE(drawn(contentOf(entry), Glyphs("-", 36, 107, 8, kAtlas, kRamp)));
    const auto off = contentOf(entry, false);
    EXPECT_FALSE(std::any_of(off.begin(), off.end(),
                             [](const retropp::Sprite& s) { return s.x == 36 && s.y == 107; }));
    entry.row = NameEntryRow::FIELD;
    const auto onField = contentOf(entry);
    EXPECT_FALSE(std::any_of(onField.begin(), onField.end(),
                             [](const retropp::Sprite& s) { return s.x == 36; }))
        << "on the field its own pick blinks instead";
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
        const auto content = contentOf(entry);
        const auto underscores = std::count_if(content.begin(), content.end(), [&](const retropp::Sprite& s) {
            return s.y == 64 && s.tile == kirpich::render::kUnderscoreCell;
        });
        EXPECT_EQ(underscores, limit - 2) << "every place after `ab`";
    }
}

TEST(NameEntry, TheChoicesAreAsHighAsTheirPitchAndMeet) {
    const int top = kirpich::render::nameEntryChoiceY(NameEntryRow::CONFIRM) - 1;
    EXPECT_EQ(kirpich::render::nameEntryChoiceAt(0, top), NameEntryRow::CONFIRM);
    EXPECT_EQ(kirpich::render::nameEntryChoiceAt(0, top - 1), std::nullopt);
    EXPECT_EQ(kirpich::render::nameEntryChoiceAt(159, top + 11), NameEntryRow::CANCEL);
    EXPECT_EQ(kirpich::render::nameEntryChoiceAt(159, top + 22), std::nullopt);
    EXPECT_EQ(kirpich::render::nameEntryChoiceAt(160, top), std::nullopt);
}
