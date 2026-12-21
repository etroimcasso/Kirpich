// The DMG screen — behavioral tests over its logic (src/render/screens/dmg_screen/dmg_screen.h) and
// its components (src/render/screens/dmg_screen/, src/render/components/sliding_piece.h).
//
// Device-free. The logic is pure state over the game aggregate and the wiring's seams, and the
// components are pure functions returning primitives, so the atlas here is a plain value with
// distinguishable handles rather than anything uploaded. The screen is the port's own, so every asserted value comes from its stated contract rather than from
// tetris.asm.

#include <gtest/gtest.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <optional>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

#include <kirpich/action.h>
#include <kirpich/game_state.h>
#include <kirpich/piece_kind.h>

#include "render/components/arrow.h"
#include "render/components/glyphs.h"
#include "render/components/page_arrows.h"
#include "render/components/piece_preview.h"
#include "render/components/piece_shape.h"
#include "render/components/preview_backdrop.h"
#include "render/components/sliding_piece.h"
#include "render/palettes.h"
#include "render/screens/dmg_screen/dmg_screen.h"
#include "render/screens/dmg_screen/screen.h"
#include "retropp/input.h"
#include "state/display_settings_state.h"
#include "state/settings.h"
#include "systems/game_context.h"
#include "systems/settings_screen.h"

namespace {

using kirpich::Action;
using kirpich::DmgEnabled;
using kirpich::DmgParts;
using kirpich::DmgScreenRow;
using kirpich::GameState;
using kirpich::Settings;
using kirpich::render::TileAtlas;
using kirpich::systems::GameContext;
using kirpich::systems::SettingsWiring;

constexpr std::uint8_t kPlayerRamp = 7;

// The interval the game's own selection screens blink their cursors on (tetris.asm:3597-3608).
constexpr std::uint8_t kBlinkFrames = 16;

// The screen's own pixels, pinned here so the screen is held to them rather than to its own layout
// header: the heading at (48, 16); the seven rows from y 24, 8 apart; the label at x 24, the cursor at
// x 8, the value at x 96, the arrows at x 88 and 144; the sliding piece 16 high at y 120, its track
// 128 long from x 8.
constexpr int kHeadingX    = 48;
constexpr int kHeadingY    = 16;
constexpr int kLabelX      = 24;
constexpr int kCursorX     = 8;
constexpr int kValueX      = 96;
constexpr int kLeftArrowX  = 88;
constexpr int kRightArrowX = 144;
constexpr int kTrackX      = 8;
constexpr int kPieceY      = 120;
constexpr int kSlideSpan   = 128;

constexpr int rowY(DmgScreenRow row) {
    return 24 + 8 * static_cast<int>(row);
}

// The five part rows, top to bottom, and what each reads.
constexpr std::array kParts{DmgScreenRow::TINT, DmgScreenRow::GHOST, DmgScreenRow::GRID,
                            DmgScreenRow::SHADOW, DmgScreenRow::TEXTURE};
constexpr std::array<std::string_view, 5> kPartLabels{"tint", "ghost", "grid", "shadow", "texture"};

TileAtlas makeAtlas() {
    TileAtlas atlas{
        .font             = static_cast<retropp::AtlasId>(11),
        .copyrightTitle   = static_cast<retropp::AtlasId>(22),
        .gameplay         = static_cast<retropp::AtlasId>(33),
        .multiplayerBuran = static_cast<retropp::AtlasId>(44),
    };
    const auto fill = [](kirpich::render::RampPalettes& set, std::size_t ramp) {
        const auto id = [ramp](int kind) {
            return static_cast<retropp::PaletteId>(1000 * kind + static_cast<int>(ramp));
        };
        set.font          = id(1);
        set.content       = id(2);
        set.fontDim       = id(3);
        set.fontSprite    = id(4);
        set.sprite0       = id(5);
        set.sprite1       = id(6);
        set.fontSpriteDim = id(7);
        set.spriteDim     = id(8);
    };
    for (std::size_t ramp = 0; ramp < kirpich::render::kShadeRampCount; ++ramp) {
        fill(atlas.palettes[ramp], ramp);
    }
    // The custom set, numbered as the index that selects it.
    fill(atlas.custom, kirpich::render::kCustomRamp);
    return atlas;
}

const TileAtlas kAtlas = makeAtlas();

retropp::ActionSet actionSet(std::initializer_list<Action> as) {
    retropp::ActionSet s;
    for (const Action a : as) {
        s.set(retropp::actionId(a), true);
    }
    return s;
}

// A one-frame press: the handlers read the pressed edge, which the dispatcher normally derives.
void press(GameContext& game, std::initializer_list<Action> as) {
    game.joypad.pressed = actionSet(as);
    game.joypad.held    = actionSet(as);
    game.audioCues      = kirpich::systems::AudioCues{};
}

// The wiring plus the counts its seams record, so a test can ask what fired.
struct Probe {
    Settings settings{.shadeRamp = kPlayerRamp};
    int      applied = 0;
    int      saved   = 0;

    SettingsWiring wiring() {
        return SettingsWiring{
            .settings = &settings,
            .apply    = [this](const Settings&) { ++applied; },
            .save     = [this](const Settings&) { ++saved; },
        };
    }
};

GameContext openScreen() {
    GameContext game;
    kirpich::systems::openDmgScreen(game);
    return game;
}

// One frame of the screen with `as` pressed.
void frame(GameContext& game, const SettingsWiring& wiring, std::initializer_list<Action> as) {
    press(game, as);
    kirpich::systems::dmgScreen(game, wiring);
}

// Walk the cursor down to `row` from `enabled`.
void walkTo(GameContext& game, const SettingsWiring& wiring, DmgScreenRow row) {
    while (game.dmgScreen.row != row) {
        frame(game, wiring, {Action::MenuDown});
    }
}

kirpich::DmgMode look(DmgEnabled enabled, bool tint = true, bool ghost = true, bool grid = true,
                      bool shadow = true, bool texture = true) {
    return kirpich::DmgMode{
        .enabled = enabled,
        .custom  = {.tint = tint, .ghost = ghost, .grid = grid, .shadow = shadow, .texture = texture}};
}

Settings dmg(DmgEnabled enabled, bool tint = true, bool ghost = true, bool grid = true,
             bool shadow = true, bool texture = true) {
    Settings s{.shadeRamp = kPlayerRamp};
    s.dmg = look(enabled, tint, ghost, grid, shadow, texture);
    return s;
}

// A part's field in a set of parts.
bool& partOf(DmgParts& parts, DmgScreenRow row) {
    switch (row) {
        case DmgScreenRow::TINT:
            return parts.tint;
        case DmgScreenRow::GHOST:
            return parts.ghost;
        case DmgScreenRow::SHADOW:
            return parts.shadow;
        case DmgScreenRow::TEXTURE:
            return parts.texture;
        case DmgScreenRow::GRID:
        case DmgScreenRow::ENABLED:
        case DmgScreenRow::CONTRAST:
            break;
    }
    return parts.grid;
}

kirpich::render::Layers draw(const Settings& s, DmgScreenRow row = DmgScreenRow::ENABLED,
                             bool blinkOn = true, std::uint8_t offset = 0) {
    const kirpich::DmgScreenState ui{.row = row, .slideOffset = offset};
    return kirpich::render::DmgScreen(ui, s, blinkOn, kAtlas);
}

std::span<const retropp::Sprite> contentOf(const kirpich::render::Layers& layers) {
    return std::get<retropp::SpriteContent>(layers[1].content).sprites;
}

std::optional<retropp::Sprite> named(std::span<const retropp::Sprite> sprites,
                                     std::string_view key) {
    for (const retropp::Sprite& s : sprites) {
        if (s.key.value == key) return s;
    }
    return std::nullopt;
}

// The palette the screen draws through for these settings: the handheld's green while the tint is
// drawn, the player's ramp otherwise.
std::uint8_t inkOf(const Settings& s) {
    return kirpich::paletteIndexOf(s);
}

// Whether the content holds every sprite of `expected`, by name, with its tile, place and palette.
void expectDrawn(std::span<const retropp::Sprite> content, const kirpich::render::Sprites& expected,
                 std::string_view what) {
    ASSERT_FALSE(expected.empty()) << what;
    for (const retropp::Sprite& want : expected) {
        const auto got = named(content, want.key.value);
        ASSERT_TRUE(got.has_value()) << what << " is missing " << want.key.value;
        EXPECT_EQ(got->tile, want.tile) << what << ": " << want.key.value;
        EXPECT_EQ(got->atlas, want.atlas) << what << ": " << want.key.value;
        EXPECT_EQ(got->palette, want.palette) << what << ": " << want.key.value;
        EXPECT_EQ(got->x, want.x) << what << ": " << want.key.value;
        EXPECT_EQ(got->y, want.y) << what << ": " << want.key.value;
        EXPECT_EQ(got->flipX, want.flipX) << what << ": " << want.key.value;
        EXPECT_EQ(got->rotation, want.rotation) << what << ": " << want.key.value;
    }
}

}  // namespace

// ── The logic ─────────────────────────────────────────────────────────────────────────────────────

// (1) Opening resets the screen whatever the last visit left: the cursor on `enabled`, the sliding
// piece at the start of its track going right, the cursor shown and the blink armed.
TEST(DmgScreen, OpeningResetsTheStateAndArmsTheBlink) {
    GameContext game;
    game.dmgScreen.row            = DmgScreenRow::GRID;
    game.dmgScreen.slideOffset    = 57;
    game.dmgScreen.slideRightward = false;
    game.screens.cursorVisible    = false;

    kirpich::systems::openDmgScreen(game);

    EXPECT_EQ(game.dmgScreen.row, DmgScreenRow::ENABLED);
    EXPECT_EQ(game.dmgScreen.slideOffset, 0);
    EXPECT_TRUE(game.dmgScreen.slideRightward);
    EXPECT_TRUE(game.screens.cursorVisible);
    EXPECT_EQ(game.flow.timer1, kBlinkFrames);
    EXPECT_EQ(game.flow.gameState, GameState::DMG_SCREEN);
}

// (2) The cursor walks the seven rows down with a menu-move cue each, stops silently at the bottom, and
// walks back up to `enabled`. Walking changes no setting.
TEST(DmgScreen, TheCursorWalksTheSevenRowsAndStopsAtTheBottom) {
    Probe       probe;
    const auto  wiring = probe.wiring();
    GameContext game   = openScreen();

    for (const DmgScreenRow row : {DmgScreenRow::TINT, DmgScreenRow::GHOST, DmgScreenRow::GRID,
                                   DmgScreenRow::SHADOW, DmgScreenRow::TEXTURE, DmgScreenRow::CONTRAST}) {
        frame(game, wiring, {Action::MenuDown});
        EXPECT_EQ(game.dmgScreen.row, row);
        EXPECT_EQ(game.audioCues.square, kirpich::SquareSfxId::TINK);
    }

    frame(game, wiring, {Action::MenuDown});
    EXPECT_EQ(game.dmgScreen.row, DmgScreenRow::CONTRAST);
    EXPECT_EQ(game.audioCues.square, kirpich::SquareSfxId::NONE) << "the bottom is an end stop";
    EXPECT_EQ(game.flow.gameState, GameState::DMG_SCREEN);

    for (const DmgScreenRow row : {DmgScreenRow::TEXTURE, DmgScreenRow::SHADOW, DmgScreenRow::GRID,
                                   DmgScreenRow::GHOST, DmgScreenRow::TINT, DmgScreenRow::ENABLED}) {
        frame(game, wiring, {Action::MenuUp});
        EXPECT_EQ(game.dmgScreen.row, row);
        EXPECT_EQ(game.audioCues.square, kirpich::SquareSfxId::TINK);
    }

    EXPECT_EQ(probe.applied, 0) << "walking the rows changes no setting";
    EXPECT_EQ(probe.saved, 0);
}

// (3) Up on `enabled` leaves for the Display screen, its cursor on `aspect`, with the screen-change cue.
TEST(DmgScreen, UpOnEnabledReturnsToTheDisplayScreenOnAspect) {
    Probe       probe;
    const auto  wiring = probe.wiring();
    GameContext game   = openScreen();

    frame(game, wiring, {Action::MenuUp});

    EXPECT_EQ(game.flow.gameState, GameState::DISPLAY_SETTINGS);
    EXPECT_EQ(game.displaySettings.row, kirpich::DisplaySettingsRow::ASPECT);
    EXPECT_EQ(game.audioCues.square, kirpich::SquareSfxId::CHANGE_SCREEN);
}

// (4) B leaves the same way from every row.
TEST(DmgScreen, BackReturnsToTheDisplayScreenOnAspect) {
    Probe      probe;
    const auto wiring = probe.wiring();
    for (const DmgScreenRow row : {DmgScreenRow::ENABLED, DmgScreenRow::TINT, DmgScreenRow::GHOST,
                                   DmgScreenRow::GRID, DmgScreenRow::SHADOW, DmgScreenRow::TEXTURE,
                                   DmgScreenRow::CONTRAST}) {
        GameContext game = openScreen();
        walkTo(game, wiring, row);

        frame(game, wiring, {Action::Back});

        EXPECT_EQ(game.flow.gameState, GameState::DISPLAY_SETTINGS) << static_cast<int>(row);
        EXPECT_EQ(game.displaySettings.row, kirpich::DisplaySettingsRow::ASPECT);
        EXPECT_EQ(game.audioCues.square, kirpich::SquareSfxId::CHANGE_SCREEN);
    }
}

// (5) Right on `enabled` steps `off`, `all`, `custom`, and Left steps back, each change cued and
// reaching both seams; either end is an end stop that fires nothing. The custom parts keep their values
// throughout.
TEST(DmgScreen, EnabledStepsOffAllCustomAndFiresBothSeams) {
    Probe probe;
    probe.settings.dmg = look(DmgEnabled::OFF, true, false, true);
    const auto  wiring = probe.wiring();
    GameContext game   = openScreen();

    frame(game, wiring, {Action::MenuLeft});  // already off
    EXPECT_EQ(probe.applied, 0) << "off is the left end";
    EXPECT_EQ(game.audioCues.square, kirpich::SquareSfxId::NONE);

    int changes = 0;
    for (const DmgEnabled to : {DmgEnabled::ALL, DmgEnabled::CUSTOM}) {
        frame(game, wiring, {Action::MenuRight});
        ++changes;
        EXPECT_EQ(probe.settings.dmg.enabled, to);
        EXPECT_EQ(probe.applied, changes);
        EXPECT_EQ(probe.saved, changes);
        EXPECT_EQ(game.audioCues.square, kirpich::SquareSfxId::TINK);
    }

    frame(game, wiring, {Action::MenuRight});  // already custom
    EXPECT_EQ(probe.applied, changes) << "custom is the right end";
    EXPECT_EQ(probe.saved, changes);
    EXPECT_EQ(game.audioCues.square, kirpich::SquareSfxId::NONE);

    for (const DmgEnabled to : {DmgEnabled::ALL, DmgEnabled::OFF}) {
        frame(game, wiring, {Action::MenuLeft});
        ++changes;
        EXPECT_EQ(probe.settings.dmg.enabled, to);
        EXPECT_EQ(probe.applied, changes);
    }

    EXPECT_EQ(probe.settings.dmg.custom, (DmgParts{.tint = true, .ghost = false, .grid = true}))
        << "the selection leaves the custom parts alone";
}

// (5b) While the custom parts are every part on, `custom` is not offered: `all` is the right end.
TEST(DmgScreen, CustomIsNotOfferedWhileThePartsAreAllOn) {
    Probe probe;
    probe.settings.dmg = look(DmgEnabled::OFF);
    ASSERT_FALSE(kirpich::dmgCustomOffered(probe.settings));
    const auto  wiring = probe.wiring();
    GameContext game   = openScreen();

    frame(game, wiring, {Action::MenuRight});
    EXPECT_EQ(probe.settings.dmg.enabled, DmgEnabled::ALL);
    EXPECT_EQ(probe.applied, 1);

    frame(game, wiring, {Action::MenuRight});
    EXPECT_EQ(probe.settings.dmg.enabled, DmgEnabled::ALL) << "custom is not offered";
    EXPECT_EQ(probe.applied, 1) << "all is the right end";
    EXPECT_EQ(game.audioCues.square, kirpich::SquareSfxId::NONE);
}

// (6) At `custom`, each part's row turns that part off and on and no other, each change applied and
// saved once, the end stops silent, and the selection stays `custom` while another part is off.
TEST(DmgScreen, EachPartTogglesUnderCustom) {
    for (std::size_t i = 0; i < kParts.size(); ++i) {
        const DmgScreenRow row   = kParts[i];
        const DmgScreenRow other = kParts[(i + 1) % kParts.size()];
        DmgParts           start{};
        partOf(start, other) = false;  // another part off, so the parts stay custom

        Probe probe;
        probe.settings.dmg = kirpich::DmgMode{.enabled = DmgEnabled::CUSTOM, .custom = start};
        const auto  wiring = probe.wiring();
        GameContext game   = openScreen();
        walkTo(game, wiring, row);
        const int r = static_cast<int>(row);

        frame(game, wiring, {Action::MenuLeft});
        DmgParts expected = start;
        partOf(expected, row) = false;
        EXPECT_EQ(probe.settings.dmg.custom, expected) << "row " << r << " changed another part";
        EXPECT_EQ(probe.settings.dmg.enabled, DmgEnabled::CUSTOM);
        EXPECT_EQ(probe.applied, 1) << "row " << r;
        EXPECT_EQ(probe.saved, 1) << "row " << r;
        EXPECT_EQ(game.audioCues.square, kirpich::SquareSfxId::TINK);

        frame(game, wiring, {Action::MenuLeft});  // already off
        EXPECT_EQ(probe.applied, 1) << "row " << r << ": an end stop must not re-apply";
        EXPECT_EQ(game.audioCues.square, kirpich::SquareSfxId::NONE);

        frame(game, wiring, {Action::MenuRight});
        EXPECT_EQ(probe.settings.dmg.custom, start) << "row " << r;
        EXPECT_EQ(probe.settings.dmg.enabled, DmgEnabled::CUSTOM) << "another part is still off";
        EXPECT_EQ(probe.applied, 2) << "row " << r;
        EXPECT_EQ(probe.saved, 2) << "row " << r;
    }
}

// (6b) The whole round trip: at `all`, turning the grid off selects `custom`; stepping the selection
// back to `all` keeps the custom parts, so `custom` is offered and the walk reaches it again; turning
// the grid back on there makes the parts every part on, which selects `all` and takes `custom` away.
TEST(DmgScreen, CustomComesAndGoesWithTheParts) {
    Probe probe;
    probe.settings.dmg = look(DmgEnabled::ALL);
    const auto  wiring = probe.wiring();
    GameContext game   = openScreen();

    walkTo(game, wiring, DmgScreenRow::GRID);
    frame(game, wiring, {Action::MenuLeft});
    EXPECT_EQ(probe.settings.dmg.enabled, DmgEnabled::CUSTOM) << "turning the grid off says custom";
    EXPECT_EQ(probe.settings.dmg.custom, (DmgParts{.tint = true, .ghost = true, .grid = false}));

    // Back to `enabled`, and Left to `all`: the custom parts are kept, so Right reaches `custom`.
    while (game.dmgScreen.row != DmgScreenRow::ENABLED) {
        frame(game, wiring, {Action::MenuUp});
    }
    frame(game, wiring, {Action::MenuLeft});
    EXPECT_EQ(probe.settings.dmg.enabled, DmgEnabled::ALL);
    EXPECT_EQ(probe.settings.dmg.custom, (DmgParts{.tint = true, .ghost = true, .grid = false}))
        << "all keeps the custom parts";
    EXPECT_TRUE(kirpich::dmgCustomOffered(probe.settings));
    frame(game, wiring, {Action::MenuRight});
    EXPECT_EQ(probe.settings.dmg.enabled, DmgEnabled::CUSTOM) << "custom is offered again";

    // At `custom`, the grid back on: every part is on, so the selection is `all` and `custom` goes.
    walkTo(game, wiring, DmgScreenRow::GRID);
    frame(game, wiring, {Action::MenuRight});
    EXPECT_EQ(probe.settings.dmg.enabled, DmgEnabled::ALL) << "custom matching all is all";
    EXPECT_EQ(probe.settings.dmg.custom, DmgParts{});
    EXPECT_FALSE(kirpich::dmgCustomOffered(probe.settings));

    while (game.dmgScreen.row != DmgScreenRow::ENABLED) {
        frame(game, wiring, {Action::MenuUp});
    }
    const int applied = probe.applied;
    frame(game, wiring, {Action::MenuRight});
    EXPECT_EQ(probe.settings.dmg.enabled, DmgEnabled::ALL) << "custom is gone from the walk";
    EXPECT_EQ(probe.applied, applied);
}

// (7) At `all` every part reads on. Turning one off selects `custom`, with the custom parts taking
// what the rows read - every part on - and that one off; whatever the custom parts held before is
// replaced. Right on a part reading on is an end stop and `all` stays.
TEST(DmgScreen, ChangingAPartUnderAllSelectsCustom) {
    for (const DmgScreenRow row : kParts) {
        Probe probe;
        probe.settings.dmg = look(DmgEnabled::ALL, false, false, false);
        const auto  wiring = probe.wiring();
        GameContext game   = openScreen();
        walkTo(game, wiring, row);
        const int r = static_cast<int>(row);

        frame(game, wiring, {Action::MenuRight});  // reads on already
        EXPECT_EQ(probe.settings.dmg.enabled, DmgEnabled::ALL) << "row " << r;
        EXPECT_EQ(probe.applied, 0) << "row " << r;
        EXPECT_EQ(game.audioCues.square, kirpich::SquareSfxId::NONE);

        frame(game, wiring, {Action::MenuLeft});
        DmgParts expected{};
        partOf(expected, row) = false;
        EXPECT_EQ(probe.settings.dmg.enabled, DmgEnabled::CUSTOM) << "row " << r;
        EXPECT_EQ(probe.settings.dmg.custom, expected) << "row " << r;
        EXPECT_EQ(probe.applied, 1) << "row " << r;
        EXPECT_EQ(probe.saved, 1) << "row " << r;
        EXPECT_EQ(game.audioCues.square, kirpich::SquareSfxId::TINK);
    }
}

// (8) While the look is `off` the five parts are locked: Left and Right on their rows change nothing,
// cue nothing and fire neither seam, and the custom parts keep their values.
TEST(DmgScreen, ThePartRowsTakeNoChangeWhileTheLookIsOff) {
    Probe probe;
    probe.settings.dmg = look(DmgEnabled::OFF, true, false, true);
    ASSERT_TRUE(kirpich::dmgPartsLocked(probe.settings));
    const auto  wiring = probe.wiring();
    GameContext game   = openScreen();

    for (const DmgScreenRow row : kParts) {
        walkTo(game, wiring, row);
        for (const Action direction : {Action::MenuLeft, Action::MenuRight}) {
            frame(game, wiring, {direction});
            EXPECT_EQ(game.audioCues.square, kirpich::SquareSfxId::NONE)
                << "row " << static_cast<int>(row);
            EXPECT_EQ(probe.applied, 0) << "a locked row fires nothing";
            EXPECT_EQ(probe.saved, 0);
        }
    }
    EXPECT_EQ(probe.settings.dmg, look(DmgEnabled::OFF, true, false, true));
}

// (8b) The contrast steps by one along 0 to 10 with a menu-move cue, each change reaching both seams,
// with an end stop at either end; it leaves the selection and the parts alone, so `all` stays `all`.
// While the look is `off` it is locked and changes nothing.
TEST(DmgScreen, TheContrastStepsAndLeavesTheSelectionAlone) {
    Probe probe;
    probe.settings.dmg = look(DmgEnabled::ALL);
    const auto  wiring = probe.wiring();
    GameContext game   = openScreen();
    walkTo(game, wiring, DmgScreenRow::CONTRAST);
    ASSERT_EQ(probe.settings.dmg.contrast, kirpich::kDmgContrastNeutral);

    int changes = 0;
    for (int to = kirpich::kDmgContrastNeutral + 1; to <= kirpich::kDmgContrastMax; ++to) {
        frame(game, wiring, {Action::MenuRight});
        ++changes;
        EXPECT_EQ(probe.settings.dmg.contrast, to);
        EXPECT_EQ(probe.applied, changes);
        EXPECT_EQ(probe.saved, changes);
        EXPECT_EQ(game.audioCues.square, kirpich::SquareSfxId::TINK);
    }
    frame(game, wiring, {Action::MenuRight});
    EXPECT_EQ(probe.settings.dmg.contrast, kirpich::kDmgContrastMax) << "10 is the top";
    EXPECT_EQ(probe.applied, changes);
    EXPECT_EQ(game.audioCues.square, kirpich::SquareSfxId::NONE);

    for (int to = kirpich::kDmgContrastMax - 1; to >= kirpich::kDmgContrastMin; --to) {
        frame(game, wiring, {Action::MenuLeft});
        ++changes;
        EXPECT_EQ(probe.settings.dmg.contrast, to);
    }
    frame(game, wiring, {Action::MenuLeft});
    EXPECT_EQ(probe.settings.dmg.contrast, kirpich::kDmgContrastMin) << "0 is the bottom";
    EXPECT_EQ(probe.applied, changes);

    EXPECT_EQ(probe.settings.dmg.enabled, DmgEnabled::ALL) << "the contrast is no part of all or custom";
    EXPECT_EQ(probe.settings.dmg.custom, DmgParts{});

    probe.settings.dmg.enabled = DmgEnabled::OFF;
    for (const Action direction : {Action::MenuLeft, Action::MenuRight}) {
        frame(game, wiring, {direction});
        EXPECT_EQ(probe.settings.dmg.contrast, kirpich::kDmgContrastMin) << "locked while off";
        EXPECT_EQ(probe.applied, changes);
        EXPECT_EQ(game.audioCues.square, kirpich::SquareSfxId::NONE);
    }
}

// (9) The sliding piece moves one pixel a frame, turns at either end of its track, and moves whether
// or not anything is pressed - the slide is the frame's, not the input's.
TEST(DmgScreen, TheSlidingPieceMovesOnePixelATickAndTurnsAtTheEnds) {
    Probe       probe;
    const auto  wiring = probe.wiring();
    GameContext game   = openScreen();

    frame(game, wiring, {});
    EXPECT_EQ(game.dmgScreen.slideOffset, 1);
    EXPECT_TRUE(game.dmgScreen.slideRightward);

    frame(game, wiring, {Action::MenuDown});
    EXPECT_EQ(game.dmgScreen.slideOffset, 2) << "a press does not stop the slide";

    while (game.dmgScreen.slideOffset < kSlideSpan) {
        frame(game, wiring, {});
        ASSERT_LE(game.dmgScreen.slideOffset, kSlideSpan);
    }
    EXPECT_EQ(game.dmgScreen.slideOffset, kSlideSpan);
    EXPECT_FALSE(game.dmgScreen.slideRightward) << "it turns at the right end";

    frame(game, wiring, {});
    EXPECT_EQ(game.dmgScreen.slideOffset, kSlideSpan - 1);

    game.dmgScreen.slideOffset    = 1;
    game.dmgScreen.slideRightward = false;
    frame(game, wiring, {});
    EXPECT_EQ(game.dmgScreen.slideOffset, 0);
    EXPECT_TRUE(game.dmgScreen.slideRightward) << "it turns at the left end";
    frame(game, wiring, {});
    EXPECT_EQ(game.dmgScreen.slideOffset, 1);
}

// ── The components ────────────────────────────────────────────────────────────────────────────────

// (10) Two layers: the walls as tiles, and the content as sprites over them.
TEST(DmgScreen, TheScreenIsTheWallsAndItsContent) {
    const Settings                s      = dmg(DmgEnabled::OFF);
    const kirpich::render::Layers layers = draw(s);

    ASSERT_EQ(layers.size(), 2u);
    EXPECT_EQ(layers[0].key.value, "dmg-backdrop");
    EXPECT_EQ(layers[0].z, 0);
    EXPECT_EQ(layers[1].key.value, "dmg-content");
    EXPECT_EQ(layers[1].z, 10);
    ASSERT_TRUE(std::holds_alternative<retropp::TileContent>(layers[0].content));
    ASSERT_TRUE(std::holds_alternative<retropp::SpriteContent>(layers[1].content));

    const auto& cells    = std::get<retropp::TileContent>(layers[0].content).cells;
    const auto  expected = kirpich::render::PreviewBackdrop(kAtlas, kPlayerRamp);
    ASSERT_EQ(cells.size(), expected.size());
    for (std::size_t i = 0; i < cells.size(); ++i) {
        EXPECT_EQ(cells[i].tile, expected[i].tile) << "cell " << i;
        EXPECT_EQ(cells[i].atlas, expected[i].atlas) << "cell " << i;
        EXPECT_EQ(cells[i].palette, expected[i].palette) << "cell " << i;
    }
}

// (11) At `all`: the up arrow, the heading, `enabled` reading `all` with an arrow each side, the five
// parts each reading `on` with its left arrow and no right arrow, `contrast` reading 5 with an arrow
// each side, the cursor on `enabled`, the seven pieces, the sliding piece at the start of its track -
// and nothing else.
TEST(DmgScreen, ThePictureAtAll) {
    using namespace kirpich::render;
    const Settings     s       = dmg(DmgEnabled::ALL, false, false, false, false, false);
    const std::uint8_t ink     = inkOf(s);
    const auto         content = contentOf(draw(s));

    const Sprites up = PageArrows("dmg", true, false, kAtlas, ink);
    expectDrawn(content, up, "the up arrow");
    EXPECT_EQ(named(content, "dmg-up")->x, 80);
    EXPECT_EQ(named(content, "dmg-up")->y, 8);
    EXPECT_EQ(named(content, "dmg-up")->rotation, retropp::Rotation::Rot270);
    EXPECT_FALSE(named(content, "dmg-down"));

    const Sprites heading = Glyphs("dmg mode", kHeadingX, kHeadingY, 8, kAtlas, ink);
    expectDrawn(content, heading, "the heading");

    const int     enabledY = rowY(DmgScreenRow::ENABLED);
    const Sprites enabled  = Glyphs("enabled", kLabelX, enabledY, 8, kAtlas, ink);
    const Sprites all      = Glyphs("all", kValueX, enabledY, 8, kAtlas, ink);
    const Sprites left =
        Arrow("enabled-left", kLeftArrowX, enabledY, ArrowDirection::LEFT, 30, kAtlas, ink);
    const Sprites right =
        Arrow("enabled-right", kRightArrowX, enabledY, ArrowDirection::RIGHT, 30, kAtlas, ink);
    expectDrawn(content, enabled, "enabled");
    expectDrawn(content, all, "enabled's value");
    expectDrawn(content, left, "enabled's left arrow");
    expectDrawn(content, right, "enabled's right arrow");

    std::size_t parts = up.size() + heading.size() + enabled.size() + all.size() + left.size() +
                        right.size();
    for (std::size_t i = 0; i < kParts.size(); ++i) {
        const int         y = rowY(kParts[i]);
        const std::string label{kPartLabels[i]};
        const Sprites     text  = Glyphs(label, kLabelX, y, 8, kAtlas, ink);
        const Sprites     value = Glyphs("on", kValueX, y, 8, kAtlas, ink);
        const Sprites     arrow =
            Arrow(label + "-left", kLeftArrowX, y, ArrowDirection::LEFT, 30, kAtlas, ink);
        expectDrawn(content, text, label);
        expectDrawn(content, value, label + "'s value reads on at all");
        expectDrawn(content, arrow, label + "'s left arrow");
        EXPECT_TRUE(named(content, label + "-left")->flipX);
        EXPECT_FALSE(named(content, label + "-right")) << label << " cannot go further on";
        parts += text.size() + value.size() + arrow.size();
    }

    const int     contrastY     = rowY(DmgScreenRow::CONTRAST);
    const Sprites contrast      = Glyphs("contrast", kLabelX, contrastY, 8, kAtlas, ink);
    const Sprites contrastValue = Glyphs("5", kValueX, contrastY, 8, kAtlas, ink);
    const Sprites contrastLeft =
        Arrow("contrast-left", kLeftArrowX, contrastY, ArrowDirection::LEFT, 30, kAtlas, ink);
    const Sprites contrastRight =
        Arrow("contrast-right", kRightArrowX, contrastY, ArrowDirection::RIGHT, 30, kAtlas, ink);
    expectDrawn(content, contrast, "contrast");
    expectDrawn(content, contrastValue, "contrast's value, the wheel's middle");
    expectDrawn(content, contrastLeft, "contrast's left arrow");
    expectDrawn(content, contrastRight, "contrast's right arrow");
    parts += contrast.size() + contrastValue.size() + contrastLeft.size() + contrastRight.size();

    const Sprites cursor = Glyphs("-", kCursorX, enabledY, 8, kAtlas, ink);
    expectDrawn(content, cursor, "the cursor");

    const Sprites pieces = PiecePreview("dmg-preview", kAtlas, ink);
    expectDrawn(content, pieces, "the pieces");

    const Sprites piece = PieceShape(kirpich::PieceKind::O, kTrackX, kPieceY, kPiecePreviewZ,
                                     "dmg-sliding-piece", kAtlas, ink);
    expectDrawn(content, piece, "the sliding piece");
    expectDrawn(content,
                SlidingPiece("dmg-sliding-piece", kirpich::PieceKind::O, kTrackX, kPieceY, 0,
                             kPiecePreviewZ, kAtlas, ink),
                "the sliding piece component");

    parts += cursor.size() + pieces.size() + piece.size();
    EXPECT_EQ(content.size(), parts) << "nothing is drawn but the parts";
}

// (12) The value each selection reads, with its arrows: `off` only the right arrow, `all` with no right
// arrow while `custom` is not offered, `custom` only the left. At `custom` the parts read the custom parts, each with the arrow toward its other value.
TEST(DmgScreen, TheRowsReadTheSelectionAndTheCustomParts) {
    using namespace kirpich::render;
    const int y = rowY(DmgScreenRow::ENABLED);

    const Settings off = dmg(DmgEnabled::OFF);
    const auto     o   = contentOf(draw(off));
    expectDrawn(o, Glyphs("off", kValueX, y, 8, kAtlas, inkOf(off)), "off");
    EXPECT_FALSE(named(o, "enabled-left"));
    EXPECT_TRUE(named(o, "enabled-right"));

    const Settings all = dmg(DmgEnabled::ALL);
    const auto     l   = contentOf(draw(all));
    expectDrawn(l, Glyphs("all", kValueX, y, 8, kAtlas, inkOf(all)), "all");
    EXPECT_TRUE(named(l, "enabled-left"));
    EXPECT_FALSE(named(l, "enabled-right")) << "custom is not offered while the parts are all on";

    const Settings custom = dmg(DmgEnabled::CUSTOM, false, true, false);
    const auto     c      = contentOf(draw(custom));
    const auto     ink    = inkOf(custom);
    expectDrawn(c, Glyphs("custom", kValueX, y, 8, kAtlas, ink), "custom");
    EXPECT_TRUE(named(c, "enabled-left"));
    EXPECT_FALSE(named(c, "enabled-right"));

    expectDrawn(c, Glyphs("off", kValueX, rowY(DmgScreenRow::TINT), 8, kAtlas, ink), "tint");
    EXPECT_TRUE(named(c, "tint-right"));
    EXPECT_FALSE(named(c, "tint-left"));
    expectDrawn(c, Glyphs("on", kValueX, rowY(DmgScreenRow::GHOST), 8, kAtlas, ink), "ghost");
    EXPECT_TRUE(named(c, "ghost-left"));
    EXPECT_FALSE(named(c, "ghost-right"));
    expectDrawn(c, Glyphs("off", kValueX, rowY(DmgScreenRow::GRID), 8, kAtlas, ink), "grid");
    EXPECT_EQ(named(c, "grid-right")->x, kRightArrowX);
}

// (13) While the look is `off` the five part rows and the contrast row are dimmed - label and value
// alike, the parts reading the custom parts - with no arrow either side; `enabled` stays bright.
TEST(DmgScreen, ThePartRowsAreDimmedAndArrowlessWhileTheLookIsOff) {
    using namespace kirpich::render;
    const Settings s      = dmg(DmgEnabled::OFF, true, false, true, false, true);
    const auto     ink    = inkOf(s);
    const auto     locked = contentOf(draw(s));

    expectDrawn(locked, Glyphs("enabled", kLabelX, rowY(DmgScreenRow::ENABLED), 8, kAtlas, ink),
                "enabled");

    const std::array<std::string_view, 5> values{"on", "off", "on", "off", "on"};
    for (std::size_t i = 0; i < kParts.size(); ++i) {
        const int         y = rowY(kParts[i]);
        const std::string label{kPartLabels[i]};
        expectDrawn(locked, DimGlyphs(label, kLabelX, y, 8, kAtlas, ink), label);
        expectDrawn(locked, DimGlyphs(values[i], kValueX, y, 8, kAtlas, ink), label + "'s value");
        EXPECT_EQ(named(locked, "glyph-" + std::to_string(kLabelX) + "-" + std::to_string(y))->palette,
                  kAtlas.palettes[ink].fontSpriteDim)
            << label << " is drawn faded";
        EXPECT_FALSE(named(locked, label + "-left")) << "a locked row has no arrows";
        EXPECT_FALSE(named(locked, label + "-right")) << "a locked row has no arrows";
    }

    const int contrastY = rowY(DmgScreenRow::CONTRAST);
    expectDrawn(locked, DimGlyphs("contrast", kLabelX, contrastY, 8, kAtlas, ink), "contrast");
    expectDrawn(locked, DimGlyphs("5", kValueX, contrastY, 8, kAtlas, ink), "contrast's value");
    EXPECT_FALSE(named(locked, "contrast-left"));
    EXPECT_FALSE(named(locked, "contrast-right"));
}

// (14) The screen carries no look of its own: the frame carries the DMG look over the whole screen,
// as it does on every other screen. Whatever the selection and the parts, neither layer carries a
// region or an effect.
TEST(DmgScreen, TheScreenCarriesNoLookOfItsOwn) {
    for (const DmgEnabled enabled : {DmgEnabled::OFF, DmgEnabled::ALL, DmgEnabled::CUSTOM}) {
        for (int bits = 0; bits < 32; ++bits) {
            const Settings s = dmg(enabled, (bits & 1) != 0, (bits & 2) != 0, (bits & 4) != 0,
                                   (bits & 8) != 0, (bits & 16) != 0);
            const auto layers = draw(s);
            const int  e      = static_cast<int>(enabled);
            for (const auto& layer : layers) {
                EXPECT_TRUE(layer.regions.empty()) << "enabled " << e << " parts " << bits;
                EXPECT_TRUE(layer.effects.empty()) << "enabled " << e << " parts " << bits;
            }
        }
    }
}

// (15) The screen draws through the palette the frame draws in: the chosen ramp's or the custom set
// while the tint is not drawn, the handheld's green while it is - the walls through its content
// palette, the text through its font palettes, everything else through its first object palette.
TEST(DmgScreen, TheScreenDrawsThroughThePaletteInUse) {
    const auto check = [](const Settings& s, const kirpich::render::RampPalettes& set, const char* what) {
        const auto layers = draw(s);
        for (const retropp::TileCell& cell : std::get<retropp::TileContent>(layers[0].content).cells) {
            EXPECT_EQ(cell.palette, set.content) << what << ": the walls";
        }
        for (const retropp::Sprite& sprite : contentOf(layers)) {
            if (sprite.key.value.starts_with("glyph-")) {
                EXPECT_TRUE(sprite.palette == set.fontSprite || sprite.palette == set.fontSpriteDim)
                    << what << ": " << sprite.key.value;
            } else {
                EXPECT_EQ(sprite.palette, set.sprite0) << what << ": " << sprite.key.value;
            }
        }
    };
    const auto& green = kAtlas.palettes[kirpich::render::kDmgGreenRampIndex];

    check(dmg(DmgEnabled::OFF), kAtlas.palettes[kPlayerRamp], "the ramp, the look off");
    check(dmg(DmgEnabled::CUSTOM, /*tint=*/false), kAtlas.palettes[kPlayerRamp], "the ramp, no tint");
    check(dmg(DmgEnabled::ALL), green, "the green at all");
    check(dmg(DmgEnabled::CUSTOM, /*tint=*/true), green, "the green with the tint");

    Settings custom = dmg(DmgEnabled::OFF);
    custom.customPalette = true;
    check(custom, kAtlas.custom, "custom in use");
    custom.dmg.enabled = DmgEnabled::ALL;
    check(custom, green, "the green over a custom palette");
}

// ── The mouse ─────────────────────────────────────────────────────────────────────────────────────

namespace {

// One frame of the screen with the mouse doing `mouse` and nothing pressed.
void mouseFrame(GameContext& game, const SettingsWiring& wiring, kirpich::systems::PointerState mouse) {
    press(game, {});
    game.joypad.pointer = mouse;
    kirpich::systems::dmgScreen(game, wiring);
}

kirpich::systems::PointerState clickAt(int x, int y) {
    return {.cursor = {x, y}, .onScreen = true, .moved = true, .clicked = true};
}

}  // namespace

// Moving the mouse onto a row puts the cursor there and changes nothing.
TEST(DmgScreen, TheMouseMovesTheCursorOntoARow) {
    Probe       probe;
    const auto  w    = probe.wiring();
    GameContext game = openScreen();
    mouseFrame(game, w, {.cursor = {40, rowY(DmgScreenRow::SHADOW) + 3}, .onScreen = true, .moved = true});
    EXPECT_EQ(game.dmgScreen.row, DmgScreenRow::SHADOW);
    EXPECT_EQ(probe.applied, 0);
}

// A click on a row's words cycles it to its next option, from the last back to the first: the selection through
// off, all and - while it is offered - custom; a part off and on; the contrast round to 0. A click on an arrow
// steps that way, and on the arrow's column at the end of the range does nothing.
TEST(DmgScreen, AClickOnTheWordsCyclesTheRowAndAnArrowStepsIt) {
    Probe       probe;
    const auto  w    = probe.wiring();
    GameContext game = openScreen();
    const int   y    = rowY(DmgScreenRow::ENABLED) + 2;
    mouseFrame(game, w, clickAt(100, y));
    EXPECT_EQ(probe.settings.dmg.enabled, DmgEnabled::ALL);
    EXPECT_EQ(probe.applied, 1);
    mouseFrame(game, w, clickAt(100, y));
    EXPECT_EQ(probe.settings.dmg.enabled, DmgEnabled::OFF) << "custom is not offered while every part is on";

    probe.settings = dmg(DmgEnabled::CUSTOM, /*tint=*/false);
    mouseFrame(game, w, clickAt(100, y));
    EXPECT_EQ(probe.settings.dmg.enabled, DmgEnabled::OFF) << "from custom, the last, back to off";
    mouseFrame(game, w, clickAt(100, y));
    mouseFrame(game, w, clickAt(100, y));
    EXPECT_EQ(probe.settings.dmg.enabled, DmgEnabled::CUSTOM);

    mouseFrame(game, w, clickAt(30, rowY(DmgScreenRow::TINT)));
    EXPECT_EQ(game.dmgScreen.row, DmgScreenRow::TINT);
    EXPECT_TRUE(probe.settings.dmg.custom.tint);
    EXPECT_EQ(probe.settings.dmg.enabled, DmgEnabled::ALL) << "every part on again";

    probe.settings.dmg.contrast = kirpich::kDmgContrastMax;
    mouseFrame(game, w, clickAt(150, rowY(DmgScreenRow::CONTRAST) + 7));
    EXPECT_EQ(game.dmgScreen.row, DmgScreenRow::CONTRAST);
    EXPECT_EQ(probe.settings.dmg.contrast, kirpich::kDmgContrastMax) << "the right arrow at the last is its end stop";
    mouseFrame(game, w, clickAt(100, rowY(DmgScreenRow::CONTRAST)));
    EXPECT_EQ(probe.settings.dmg.contrast, kirpich::kDmgContrastMin) << "the words, round to the first";
    mouseFrame(game, w, clickAt(150, rowY(DmgScreenRow::CONTRAST)));
    EXPECT_EQ(probe.settings.dmg.contrast, kirpich::kDmgContrastMin + 1) << "the right arrow steps on";
    mouseFrame(game, w, clickAt(90, rowY(DmgScreenRow::CONTRAST)));
    EXPECT_EQ(probe.settings.dmg.contrast, kirpich::kDmgContrastMin) << "the left arrow steps back";
}

// A click on a locked row puts the cursor there and changes nothing.
TEST(DmgScreen, AClickOnALockedRowChangesNothing) {
    Probe probe;
    probe.settings   = dmg(DmgEnabled::OFF);
    const auto  w    = probe.wiring();
    GameContext game = openScreen();
    mouseFrame(game, w, clickAt(40, rowY(DmgScreenRow::GRID)));
    EXPECT_EQ(game.dmgScreen.row, DmgScreenRow::GRID);
    EXPECT_EQ(probe.applied, 0);
    EXPECT_EQ(probe.settings, dmg(DmgEnabled::OFF));
}

// The right button and a click on the up arrow each return to the Display screen on aspect.
TEST(DmgScreen, TheMouseLeavesByTheRightButtonOrTheUpArrow) {
    Probe      probe;
    const auto w = probe.wiring();
    for (const kirpich::systems::PointerState mouse :
         {kirpich::systems::PointerState{.cursor = {100, 100}, .onScreen = true, .rightClicked = true},
          clickAt(82, 10)}) {
        GameContext game = openScreen();
        walkTo(game, w, DmgScreenRow::GRID);
        mouseFrame(game, w, mouse);
        EXPECT_EQ(game.flow.gameState, GameState::DISPLAY_SETTINGS) << mouse.cursor.x;
        EXPECT_EQ(game.displaySettings.row, kirpich::DisplaySettingsRow::ASPECT);
    }
}

// The screen has no back arrow: none is drawn, and a click where other screens have one does nothing.
TEST(DmgScreen, TheScreenHasNoBackArrow) {
    Probe       probe;
    const auto  w    = probe.wiring();
    GameContext game = openScreen();
    mouseFrame(game, w, clickAt(6, 6));
    EXPECT_EQ(game.flow.gameState, GameState::DMG_SCREEN);
    EXPECT_EQ(probe.applied, 0);
    EXPECT_FALSE(named(contentOf(draw(dmg(DmgEnabled::ALL))), "back-button"));
}

// (16) Within one frame no two objects share a name and nothing is drawn off the screen, over every
// selection and set of custom parts, every row, and the sliding piece at either end of its track.
TEST(DmgScreen, NoTwoObjectsInAFrameShareAName) {
    for (const DmgEnabled enabled : {DmgEnabled::OFF, DmgEnabled::ALL, DmgEnabled::CUSTOM}) {
        for (int bits = 0; bits < 32; ++bits) {
            const Settings s = dmg(enabled, (bits & 1) != 0, (bits & 2) != 0, (bits & 4) != 0,
                                   (bits & 8) != 0, (bits & 16) != 0);
            for (const DmgScreenRow row : {DmgScreenRow::ENABLED, DmgScreenRow::TINT,
                                           DmgScreenRow::GHOST, DmgScreenRow::GRID,
                                           DmgScreenRow::SHADOW, DmgScreenRow::TEXTURE,
                                           DmgScreenRow::CONTRAST}) {
                for (const std::uint8_t offset : {std::uint8_t{0}, std::uint8_t{kSlideSpan}}) {
                    const auto            layers = draw(s, row, true, offset);
                    std::set<std::string> keys;
                    for (const retropp::Sprite& sprite : contentOf(layers)) {
                        EXPECT_TRUE(keys.insert(sprite.key.value).second)
                            << "two objects are named " << sprite.key.value;
                        EXPECT_GE(sprite.x, 0) << sprite.key.value;
                        EXPECT_GE(sprite.y, 0) << sprite.key.value;
                        EXPECT_LE(sprite.x + 8, 160) << sprite.key.value;
                        EXPECT_LE(sprite.y + 8, 144) << sprite.key.value;
                    }
                    for (const auto& layer : layers) {
                        for (const retropp::Region& region : layer.regions) {
                            EXPECT_TRUE(keys.insert(region.key.value).second)
                                << "two objects are named " << region.key.value;
                        }
                    }
                }
            }
        }
    }
}
