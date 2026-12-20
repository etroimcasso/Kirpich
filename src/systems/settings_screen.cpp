#include "systems/settings_screen.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>
#include <utility>

#include <kirpich/action.h>
#include <kirpich/game_state.h>

#include "data/sfx.h"        // SquareSfxId
#include "render/screens/settings/layout.h"  // rowAt, upArrowAt, downArrowAt
#include "retropp/input.h"   // actionId
#include "state/display_state.h"
#include "state/screen_ui_state.h"
#include "systems/back_button.h"  // mouseGoesBack, mouseHereNow, mouseHereOnOpening
#include "systems/boot.h"  // softReset
#include "systems/controls_screen.h"          // openControlsSettings
#include "systems/display_settings_screen.h"  // openDisplaySettings
#include "systems/field_row.h"                // pointAtRow
#include "systems/game_state_dispatcher.h"
#include "systems/palette_settings_screen.h"  // openPaletteSettings
#include "systems/menu_screens.h"  // clearOamObjects
#include "systems/picture.h"       // settingsOverTwoPlayerRound
#include "systems/title_screens.h"  // refreshTitleScreenObjects
#include "systems/yes_no_question.h"  // twoChoiceFrame

namespace kirpich::systems {

namespace {

// Object coordinates are offset from the screen's by (8, 16).
constexpr std::uint8_t kObjectOriginX = 8;
constexpr std::uint8_t kObjectOriginY = 16;

bool pressed(const GameContext& game, Action action) {
    return game.joypad.pressed.test(retropp::actionId(action));
}

std::string_view labelFor(SettingsRow row) {
    switch (row) {
        case SettingsRow::DISPLAY:      return "display";
        case SettingsRow::PALETTE:      return "palette";
        case SettingsRow::CONTROLS:     return "controls";
        // "ghost", not "ghost piece": the labels are terse.
        case SettingsRow::GHOST_PIECE:  return "ghost";
        case SettingsRow::NEW_MODES:    return "new modes";
        case SettingsRow::FIXES:        return "fixes";
        case SettingsRow::STATS:        return "stats";
        // "name digits", not "name entry digits": a row that opens a screen runs from column 3 to
        // its right arrow at column 19, so sixteen cells is all there is, and the longer form is
        // seventeen.
        case SettingsRow::NAME_DIGITS:  return "name digits";
        case SettingsRow::RESET_SCORES: return "reset scores";
        // An action row's label runs from column 3 to the screen's edge, seventeen cells, and "reset
        // achievements" is eighteen, so the achievements row is abbreviated to fit. The three siblings
        // read as one group because they all start with the verb.
        case SettingsRow::RESET_STATS:        return "reset stats";
        case SettingsRow::RESET_ACHIEVEMENTS: return "reset achvmnts";
        case SettingsRow::RESET_ALL:          return "reset all";
        // "exit game", not "exit": on its own the word reads as leaving this screen, which is what
        // Back does, and a player reaching for it would be asked to quit instead.
        case SettingsRow::EXIT_GAME:    return "exit game";
    }
    return {};
}

// What each page is called. The name says what the page holds: the screens for the window, the
// palette and the controls are settings, and the pages after them - the screens and switches the cartridge never had - are
// enhancements. Each family counts from one, so a family's pages are numbered within it rather than
// across the whole screen. The font has no slash, so the name and the number sit a cell apart rather
// than reading "settings/1".
std::string_view pageTitle(std::uint8_t page) {
    switch (page) {
        case 0:  return "settings 1";
        case 1:  return "enhancements 1";
        case 2:  return "enhancements 2";
        case 3:  return "enhancements 3";
        default: return {};
    }
}

// What each reset costs. Three records, three documents, three rows - so each of these clears one
// kind and writes one document, and the all-in row is the three of them run together rather than a
// fourth thing that knows how to clear everything.
//
// Each leaves the round in progress alone. The settings screen opens from a paused round, so a reset
// taken mid-round would otherwise drop the latch the round records through, and the round would end
// up counted nowhere. Clearing what has been recorded and letting the current round go on to be
// recorded is the answer that does what the row says.

void eraseScores(GameContext& game, const SettingsWiring& wiring) {
    // Every table, back to the state a machine that has never been played holds - the heart tables
    // with the cartridge ones, since "erase all high scores" means all of them. A cleared name is six
    // zero bytes, which is what the top-score printer reads as no name at all. saveScores writes both
    // documents, so the cleared heart tables are persisted too.
    game.highScores.typeA      = {};
    game.highScores.typeB      = {};
    game.highScores.typeC      = {};
    game.highScores.typeAHeart = {};
    game.highScores.typeBHeart = {};
    game.highScores.typeCHeart = {};
    if (wiring.saveScores) {
        wiring.saveScores(game.highScores);
    }
}

void eraseStats(GameContext& game, const SettingsWiring& wiring) {
    // The six slice tables and the two figures that are not folds over them. The application total
    // goes back to zero with the rest: it is the count of time spent, and a player erasing what they
    // have played is erasing that too.
    //
    // The stamp is NOT cleared with it. It is the point the application clock was last banked from,
    // and a zero stamp makes the next bank read the whole monotonic clock as time just played and add
    // it to the total that was meant to be empty. Keeping it means the next bank adds only the
    // fraction of a second since the last one, which is the time the player has genuinely spent since
    // answering yes.
    const RoundInProgress round = game.stats.round;
    const std::uint64_t   stamp = game.stats.applicationStampNanos;

    game.stats                       = StatsState{};
    game.stats.round                 = round;
    game.stats.applicationStampNanos = stamp;

    if (wiring.saveStats) {
        wiring.saveStats(game.stats);
    }
}

void eraseAchievements(GameContext& game, const SettingsWiring& wiring) {
    // The unlock records only. The round's own observations are this round's bookkeeping, not a
    // record of anything earned, and the round is still being played.
    game.achievements.unlocked = {};
    if (wiring.saveAchievements) {
        wiring.saveAchievements(game.achievements);
    }
}

// Which confirm a row opens, or nothing when the row is not an action. One table rather than a chain
// of comparisons, so adding an action row is a row here and a question below.
std::optional<ConfirmAction> confirmFor(SettingsRow row) noexcept {
    switch (row) {
        case SettingsRow::RESET_SCORES:       return ConfirmAction::ERASE_SCORES;
        case SettingsRow::RESET_STATS:        return ConfirmAction::ERASE_STATS;
        case SettingsRow::RESET_ACHIEVEMENTS: return ConfirmAction::ERASE_ACHIEVEMENTS;
        case SettingsRow::RESET_ALL:          return ConfirmAction::ERASE_EVERYTHING;
        case SettingsRow::EXIT_GAME:          return ConfirmAction::EXIT_GAME;
        case SettingsRow::DISPLAY:
        case SettingsRow::PALETTE:
        case SettingsRow::CONTROLS:
        case SettingsRow::GHOST_PIECE:
        case SettingsRow::NEW_MODES:
        case SettingsRow::FIXES:
        case SettingsRow::STATS:
        case SettingsRow::NAME_DIGITS:
            break;
    }
    return std::nullopt;
}

// Whether leaving for the title screen is a thing this confirm can offer. It is not when the settings
// screen was opened from the title screen itself: there is no round to leave and nowhere to go, so the
// exit confirm asks the plain question it asks when the game is not being played.
bool offersReturnToTitle(const ScreenUiState& ui) {
    return ui.settingsReturn != GameState::TITLE_SCREEN;
}

// What the confirm asks for each action it guards. What an answer means is resetConfirmScreen's: on an erase the left
// one is a cancel, and on an exit from a round both act and going back is the only way out. An action that needs
// confirming adds an enumerator, an entry here and a branch on the answer; it needs no screen.
ConfirmContent confirmContentFor(ConfirmAction action, bool canReturnToTitle) {
    switch (action) {
        case ConfirmAction::ERASE_SCORES:
            return {.title       = "reset scores",
                    .first       = "erase all",
                    .second      = "high scores",
                    .leftChoice  = "no",
                    .rightChoice = "yes"};
        case ConfirmAction::ERASE_STATS:
            return {.title       = "reset stats",
                    .first       = "erase everything",
                    .second      = "played so far",
                    .leftChoice  = "no",
                    .rightChoice = "yes"};
        case ConfirmAction::ERASE_ACHIEVEMENTS:
            // The question says "achievements" where the row says "achvmnts". A row label starts at
            // column 3 and the word does not fit in what is left; these lines are centred across the
            // whole width, so here it does, and the screen that asks should use the real word.
            return {.title       = "reset achievements",
                    .first       = "erase every",
                    .second      = "achievement earned",
                    .leftChoice  = "no",
                    .rightChoice = "yes"};
        case ConfirmAction::ERASE_EVERYTHING:
            // Named for what it costs rather than for the row, because this is the one answer a
            // player cannot take back a piece at a time.
            return {.title       = "reset all",
                    .first       = "erase scores stats",
                    .second      = "and achievements",
                    .leftChoice  = "no",
                    .rightChoice = "yes"};
        case ConfirmAction::EXIT_GAME:
            // Mid-round there are two places to go, and both answers act - leaving without going
            // anywhere is what B is for, which is why neither answer is a "no". A screen offering
            // "no" beside two destinations would be asking two questions at once.
            if (canReturnToTitle) {
                return {.title       = "exit game",
                        .first       = "leave the game",
                        .second      = "and go to",
                        .leftChoice  = "title",
                        .rightChoice = "desktop"};
            }
            // Opened from the title screen, there is only one place to go. The question names it and
            // "no" is an answer again; the second line goes unused, which the paint allows for.
            return {.title       = "exit game",
                    .first       = "return to desktop",
                    .second      = {},
                    .leftChoice  = "no",
                    .rightChoice = "yes"};
    }
    return {};
}

// Put the caller's screen back and hand control to whichever state opened this one.
void leaveSettings(GameContext& game, const SettingsWiring& wiring) {
    closeSettings(game);
    game.audioCues.square = SquareSfxId::CHANGE_SCREEN;

    // The title screen's objects are derived from the settings rather than remembered, and the
    // snapshot just put back was taken before the player changed them. Lay them down again for the
    // settings as they now stand.
    //
    // The title screen redraws them itself every frame - but not until its next tick, and frames are
    // submitted in between. Those would carry the row the player left, with the stats item still
    // standing or still missing, and a directly-written object is named for the entry it sits in, so
    // the renderer matches the two rows and glides one word into the other's place.
    if (game.flow.gameState == GameState::TITLE_SCREEN ||
        game.flow.gameState == GameState::INIT_TITLE_SCREEN) {
        refreshTitleScreenObjects(game, wiring.current().showStats);
    }
}

// A scroller row's two arrows: the left one, mirrored, on `leftCol`, and the right one on the column
// every row shares. An arrow is placed only where the value can still move that way; the other entry
// is emptied.
void placeArrowPair(GameContext& game, std::size_t entry, std::size_t line, std::size_t leftCol,
                    bool left, bool right) {
    const auto arrow = [line](std::size_t col, bool flip) {
        return OamEntry{.y     = static_cast<std::uint8_t>(line * 8 + kObjectOriginY),
                        .x     = static_cast<std::uint8_t>(col * 8 + kObjectOriginX),
                        .tile  = kSelectorTile,
                        .xflip = flip};
    };
    game.engine.oam[entry]     = left ? arrow(leftCol, /*flip=*/true) : OamEntry{};
    game.engine.oam[entry + 1] = right ? arrow(kOptionRightArrowCol, /*flip=*/false) : OamEntry{};
}

// Move the cursor one row, across a page break when the row is on the next page. A move cues the menu
// move; an end stop moves nothing and says nothing.
void moveCursor(GameContext& game, int delta) {
    const int next = static_cast<int>(game.screens.settingsRow) + delta;
    if (next < 0 || next >= static_cast<int>(kSettingsRowCount)) {
        return;
    }
    game.screens.settingsRow = static_cast<SettingsRow>(next);
    game.audioCues.square    = SquareSfxId::TINK;
}

// Open the screen the cursor's row points into, with the screen-change cue. A locked row and an action
// row open nothing and cue nothing.
void openRowScreen(GameContext& game, const SettingsWiring& wiring) {
    const SettingsRow row = game.screens.settingsRow;
    if (settingsRowLocked(row, wiring.current(), settingsOverTwoPlayerRound(game))) {
        return;
    }
    const auto openScreen = [&game](GameState init) {
        game.audioCues.square = SquareSfxId::CHANGE_SCREEN;
        game.flow.gameState   = init;
    };
    switch (row) {
        case SettingsRow::DISPLAY:
            game.audioCues.square = SquareSfxId::CHANGE_SCREEN;
            openDisplaySettings(game);
            return;
        case SettingsRow::PALETTE:
            game.audioCues.square = SquareSfxId::CHANGE_SCREEN;
            openPaletteSettings(game);
            return;
        case SettingsRow::CONTROLS:
            game.audioCues.square = SquareSfxId::CHANGE_SCREEN;
            openControlsSettings(game);
            return;
        case SettingsRow::GHOST_PIECE:
            openScreen(GameState::INIT_GHOST_SCREEN);
            return;
        case SettingsRow::NEW_MODES:
            openScreen(GameState::INIT_MODE_SCREEN);
            return;
        case SettingsRow::FIXES:
            openScreen(GameState::INIT_FIXES_SCREEN);
            return;
        case SettingsRow::STATS:
            openScreen(GameState::INIT_STATS_SCREEN);
            return;
        case SettingsRow::NAME_DIGITS:
            openScreen(GameState::INIT_NAME_DIGITS_SCREEN);
            return;
        case SettingsRow::EXIT_GAME:
        case SettingsRow::RESET_SCORES:
        case SettingsRow::RESET_STATS:
        case SettingsRow::RESET_ACHIEVEMENTS:
        case SettingsRow::RESET_ALL:
            return;
    }
}

// What Confirm and Start do on the cursor's row, and a click on it: an action row asks first, through the
// confirm - none of them happens on a single press - and every other row opens its screen.
void chooseRow(GameContext& game, const SettingsWiring& wiring) {
    if (const std::optional<ConfirmAction> action = confirmFor(game.screens.settingsRow)) {
        openResetConfirm(game, *action);
        return;
    }
    openRowScreen(game, wiring);
}

// Turn to `page`, the cursor on its first row, with the menu move.
void turnToPage(GameContext& game, std::uint8_t page) {
    game.screens.settingsRow = kSettingsFirstRowOfPage[page];
    game.audioCues.square    = SquareSfxId::TINK;
}

// The mouse, ahead of the buttons: the right button or a click on the back arrow leaves, as B does; a click on a
// page arrow that is drawn turns to that page; moving onto a row puts the cursor there, shown at once; a click on a
// row does what Confirm does on it. Answers whether one of its buttons was the frame's.
bool pointerFrame(GameContext& game, const SettingsWiring& wiring) {
    namespace layout          = render::settings_screen;
    const PointerState& mouse = game.joypad.pointer;
    if (mouseGoesBack(mouse)) {
        leaveSettings(game, wiring);
        return true;
    }
    const std::uint8_t page = settingsPageOf(game.screens.settingsRow);
    if (mouse.onScreen && mouse.clicked && layout::upArrowAt(mouse.cursor.x, mouse.cursor.y)) {
        if (page > 0) {
            turnToPage(game, static_cast<std::uint8_t>(page - 1));
        }
        return true;
    }
    if (mouse.onScreen && mouse.clicked && layout::downArrowAt(mouse.cursor.x, mouse.cursor.y)) {
        if (page + 1 < kSettingsPageCount) {
            turnToPage(game, static_cast<std::uint8_t>(page + 1));
        }
        return true;
    }
    std::optional<std::uint8_t> pointed;  // nothing on this screen is entered
    if (!pointAtRow(game, game.screens.settingsRow, pointed, layout::rowAt(page, mouse.cursor.x, mouse.cursor.y),
                    false)) {
        return false;
    }
    chooseRow(game, wiring);
    return true;
}

using Effect = void (*)(GameContext&, const SettingsWiring&);

struct Bind {
    Action action;
    Effect effect;
};

// The first of these pressed this frame is the frame's.
constexpr std::array kBinds{
    Bind{Action::Back, [](GameContext& g, const SettingsWiring& w) { leaveSettings(g, w); }},
    Bind{Action::Confirm, [](GameContext& g, const SettingsWiring& w) { chooseRow(g, w); }},
    Bind{Action::Start, [](GameContext& g, const SettingsWiring& w) { chooseRow(g, w); }},
    // A row that opens a screen carries a right arrow rather than a value, so pressing that way opens the
    // screen; an action row has nothing to its right.
    Bind{Action::MenuRight, [](GameContext& g, const SettingsWiring& w) { openRowScreen(g, w); }},
    Bind{Action::MenuDown, [](GameContext& g, const SettingsWiring&) { moveCursor(g, +1); }},
    Bind{Action::MenuUp, [](GameContext& g, const SettingsWiring&) { moveCursor(g, -1); }},
};

void dispatch(GameContext& game, const SettingsWiring& wiring, std::span<const Bind> binds) {
    for (const Bind& bind : binds) {
        if (pressed(game, bind.action)) {
            bind.effect(game, wiring);
            return;
        }
    }
}

}  // namespace

bool settingsRowLocked(SettingsRow row, const Settings& settings, bool overTwoPlayerRound) noexcept {
    switch (row) {
        case SettingsRow::PALETTE:     return paletteLocked(settings);
        case SettingsRow::GHOST_PIECE: return overTwoPlayerRound;
        default:                       return false;
    }
}

SettingsRowReach settingsRowReach(SettingsRow row, const Settings& settings, bool overTwoPlayerRound) noexcept {
    if (settingsRowLocked(row, settings, overTwoPlayerRound)) {
        return {};
    }
    switch (row) {
        case SettingsRow::PALETTE:
        case SettingsRow::DISPLAY:
        case SettingsRow::CONTROLS:
        case SettingsRow::GHOST_PIECE:
        case SettingsRow::NEW_MODES:
        case SettingsRow::FIXES:
        case SettingsRow::STATS:
        case SettingsRow::NAME_DIGITS:
            return {.left = false, .right = true};
        case SettingsRow::EXIT_GAME:
        case SettingsRow::RESET_SCORES:
        case SettingsRow::RESET_STATS:
        case SettingsRow::RESET_ACHIEVEMENTS:
        case SettingsRow::RESET_ALL:
            return {};  // an action has nothing to scroll through
    }
    return {};
}

std::string_view settingsRowLabel(SettingsRow row) {
    return labelFor(row);
}

std::string_view settingsPageTitle(std::uint8_t page) {
    return pageTitle(page);
}

void placeScrollerArrows(GameContext& game, std::size_t entry, std::size_t line, bool left,
                         bool right) {
    placeArrowPair(game, entry, line, kOptionLeftArrowCol, left, right);
}

void placeWideScrollerArrows(GameContext& game, std::size_t entry, std::size_t line, bool left,
                             bool right) {
    placeArrowPair(game, entry, line, kWideOptionLeftArrowCol, left, right);
}

void blinkScreenCursor(GameContext& game) {
    if (game.flow.timer1 != 0) {
        return;
    }
    game.flow.timer1 = kScreenBlinkFrames;
    game.screens.cursorVisible = !game.screens.cursorVisible;
}

bool changeSettings(GameContext& game, const SettingsWiring& wiring, const Settings& next) {
    if (wiring.settings == nullptr || next == *wiring.settings) {
        return false;
    }
    *wiring.settings      = next;
    game.audioCues.square = SquareSfxId::TINK;
    if (wiring.apply) {
        wiring.apply(next);
    }
    if (wiring.save) {
        wiring.save(next);
    }
    return true;
}

void saveCallerScreen(GameContext& game) {
    ScreenUiState& ui = game.screens;

    ui.savedMap    = game.display.displayedMap();
    ui.savedOam    = game.engine.oam;
    ui.savedTimer1 = game.flow.timer1;
    ui.savedSheet  = game.display.sheet;
    clearOamObjects(game);

    // Lift the driver's demo gate for as long as a port screen is up. It is still set after an
    // attract demo has played - nothing clears it until a round starts - and while it is set the
    // driver blanks every cue before playing, so the screen would be silent for the rest of the
    // session. See the note on ScreenUiState::savedActiveDemo.
    ui.savedActiveDemo   = game.demo.activeDemo;
    game.demo.activeDemo = ActiveDemo::NONE;

    // The set the game's own selector arrow is a tile of. Selecting it is an assignment - every set
    // is already uploaded - and a screen drawn from the font reads the same either way.
    game.display.sheet = TileSheet::COPYRIGHT_TITLE;
}

void restoreCallerScreen(GameContext& game) {
    ScreenUiState& ui = game.screens;

    game.display.displayedMap() = ui.savedMap;
    game.display.sheet          = ui.savedSheet;
    game.engine.oam             = ui.savedOam;
    // The objects are back where they were, but nothing on screen has been theirs for however long
    // the screen was up, so none of them has a past for the renderer to ease them from.
    game.oamSources.reset();

    game.flow.timer1 = ui.savedTimer1;

    // The caller's demo gate, back as it was.
    game.demo.activeDemo = ui.savedActiveDemo;
}

void returnToSettings(GameContext& game, const SettingsWiring&) {
    game.screens.cursorVisible     = true;
    game.screens.settingsMouseHere = mouseHereOnOpening(game.joypad.pointer);
    game.flow.timer1               = kScreenBlinkFrames;
    game.flow.gameState            = GameState::SETTINGS;
    game.audioCues.square          = SquareSfxId::CHANGE_SCREEN;
}

void openSettings(GameContext& game) {
    ScreenUiState& ui = game.screens;

    ui.settingsReturn = game.flow.gameState;
    ui.settingsOpen   = true;
    saveCallerScreen(game);

    ui.settingsRow       = SettingsRow::DISPLAY;
    ui.cursorVisible     = true;
    ui.settingsMouseHere = mouseHereOnOpening(game.joypad.pointer);

    game.flow.timer1      = kScreenBlinkFrames;
    game.flow.gameState   = GameState::SETTINGS;
    game.audioCues.square = SquareSfxId::CHANGE_SCREEN;
}

void closeSettings(GameContext& game) {
    restoreCallerScreen(game);
    game.screens.settingsOpen = false;
    game.flow.gameState       = game.screens.settingsReturn;
}

void settingsScreen(GameContext& game, const SettingsWiring& wiring) {
    blinkScreenCursor(game);
    game.screens.settingsMouseHere = mouseHereNow(game.screens.settingsMouseHere, game.joypad.pointer);
    if (pointerFrame(game, wiring)) {
        return;
    }
    dispatch(game, wiring, kBinds);
}

ConfirmContent resetConfirmContent(const ScreenUiState& ui) {
    return confirmContentFor(ui.pendingConfirm, offersReturnToTitle(ui));
}

void openResetConfirm(GameContext& game, ConfirmAction action) {
    // It opens on the left answer every time. For the erase that is "no", so a player who arrives here
    // by accident leaves with their scores by pressing whichever button brought them; for the exit it
    // is the title, the one of the two that does not end the run.
    game.screens.pendingConfirm = action;
    game.screens.confirmRight   = false;
    game.screens.cursorVisible  = true;
    game.flow.timer1            = kScreenBlinkFrames;
    game.flow.gameState         = GameState::RESET_CONFIRM;
    game.audioCues.square       = SquareSfxId::CHANGE_SCREEN;
}

void resetConfirmScreen(GameContext& game, const SettingsWiring& wiring) {
    ScreenUiState& ui = game.screens;

    blinkScreenCursor(game);

    const TwoChoiceResult result = twoChoiceFrame(game, ui.confirmRight);
    if (result == TwoChoiceResult::ASKING) {
        return;
    }
    if (result == TwoChoiceResult::BACK) {
        returnToSettings(game, wiring);
        return;
    }
    const bool right = result == TwoChoiceResult::RIGHT;

    if (ui.pendingConfirm == ConfirmAction::EXIT_GAME) {
        // Opened from the title screen the answers are "no" and "yes", so the left one refuses
        // rather than going anywhere.
        if (!offersReturnToTitle(ui) && !right) {
            returnToSettings(game, wiring);
            return;
        }

        if (right) {
            // Out of the program. The confirm stays on screen for the frames it takes the engine
            // to resolve the request: going back to the settings screen first would show the
            // player a screen they have just left, and then quit out of it.
            if (wiring.exit) {
                wiring.exit();
            }
            return;
        }

        // Out of the round instead. The host closes out what is being left first, because the
        // reset below clears what it reads.
        if (wiring.leaveRound) {
            wiring.leaveRound();
        }

        // Then a soft reset that skips the copyright screen. The
        // machine goes back where the reset chord leaves it - the score tables kept, everything
        // else at its boot value - and then straight to the title rather than through the
        // copyright screens a reset shows first.
        //
        // Going through the reset rather than taking the screen down by hand is what makes this
        // correct rather than nearly correct. It selects the first map, which the title screen's
        // own init does not do for itself; it clears the pause flag, so a round left paused
        // cannot hand a paused frame to whatever starts next; and it asks for the sound driver's
        // whole startup rather than the plain initialisation, which is the only thing that clears
        // the driver's latched pause-tune timer. A driver left with that byte set never reaches
        // its sound routines again - the music and every effect stop for the rest of the session.
        softReset(game);
        game.flow.gameState = GameState::INIT_TITLE_SCREEN;
        return;
    }

    if (right) {
        const ConfirmAction action = ui.pendingConfirm;
        const bool everything      = action == ConfirmAction::ERASE_EVERYTHING;

        if (everything || action == ConfirmAction::ERASE_SCORES) {
            eraseScores(game, wiring);
        }
        if (everything || action == ConfirmAction::ERASE_STATS) {
            eraseStats(game, wiring);
        }
        if (everything || action == ConfirmAction::ERASE_ACHIEVEMENTS) {
            eraseAchievements(game, wiring);
        }
    }
    returnToSettings(game, wiring);
}

void installSettingsHandlers(GameStateDispatcher& dispatcher, SettingsWiring wiring) {
    dispatcher.setHandler(GameState::SETTINGS,
                          [wiring](GameContext& g) { settingsScreen(g, wiring); });
    dispatcher.setHandler(GameState::RESET_CONFIRM,
                          [wiring = std::move(wiring)](GameContext& g) {
                              resetConfirmScreen(g, wiring);
                          });
}

}  // namespace kirpich::systems
