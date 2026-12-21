#include "systems/high_scores.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>

#include <kirpich/action.h>
#include <kirpich/char_tile.h>
#include <kirpich/game_state.h>
#include <kirpich/game_type.h>

#include "data/music.h"
#include "data/sfx.h"
#include "render/components/text_field.h"   // textFieldArrowAt, textFieldPlaceAt
#include "render/top_score_name_arrows.h"   // topScoreNameLayout
#include "retropp/input.h"  // actionId
#include "state/high_score_state.h"
#include "systems/back_button.h"   // mouseHereNow
#include "systems/game_context.h"
#include "systems/game_state_dispatcher.h"
#include "systems/input.h"         // keyRepeatFire, PointerState
#include "systems/menu_screens.h"  // switchMusic
#include "systems/scoring.h"       // clearScoreAndStats

namespace kirpich::systems {

namespace {

// One slice: the three ranked entries for a (level) or (level, height) group. Index 0 is the best
// score and prints on the top row.
using Slice = std::array<TopScoreEntry, kTopScoreRowCount>;

bool pressed(const GameContext& game, Action action) {
    return game.joypad.pressed.test(retropp::actionId(action));
}

bool held(const GameContext& game, Action action) {
    return game.joypad.held.test(retropp::actionId(action));
}

std::uint8_t tile(CharTile glyph) {
    return static_cast<std::uint8_t>(glyph);
}

// PrintTopScore (tetris.asm:3694-3722). Print a score's six digits into one staged row.
//
// Leading zeros are skipped rather than blanked - the destination advances over them and the cell
// keeps whatever it already held, which is the empty-cell glyph the field clear left there. The
// disassembly marks this a bug; it is what the screen shows, so it is what the port does. Once the
// first non-zero digit is reached every remaining digit prints, zeros included, and a score of zero
// prints nothing at all.
void printTopScore(GameContext& game, std::uint32_t score, std::size_t row) {
    std::array<std::uint8_t, kTopScoreDigits> digits{};
    std::uint32_t remaining = score;
    for (std::size_t i = kTopScoreDigits; i-- > 0;) {
        digits[i] = static_cast<std::uint8_t>(remaining % 10);
        remaining /= 10;
    }

    bool printing = false;
    for (std::size_t i = 0; i < kTopScoreDigits; ++i) {
        if (!printing && digits[i] == 0) {
            continue;  // skipped, not blanked
        }
        printing = true;
        game.field.board[row][kTopScoreScoreCol + i] = digits[i];
    }
}

// UpdateTopScores .printTopScores (tetris.asm:3835-3885). Stage all three ranks: each score into its
// row's digit cells, each name into its row's six name cells.
//
// The cartridge stops a name at the glyph $00, which leaves the cells of a rank nobody has reached
// empty: the table starts zeroed, and a name it never received is six $00s. The port prints a rank's
// name only when the rank holds a score, and then all six cells. The two agree on every name the
// cartridge can hold, because a score inserts only when it beats one, so a rank with a name holds a
// score above zero, and a name entered pads its unused cells with the empty-cell glyph, never $00. They
// differ where the cartridge cannot reach: $00 is also the digit `0`, which the name-digits setting puts
// on the wheel, and a name with a `0` in it is printed whole.
void printSlice(GameContext& game, const Slice& slice) {
    for (std::size_t rank = 0; rank < kTopScoreRowCount; ++rank) {
        printTopScore(game, slice[rank].score, kTopScoreTopRow + rank);
    }

    for (std::size_t rank = 0; rank < kTopScoreRowCount; ++rank) {
        if (slice[rank].score == 0) {
            continue;
        }
        const std::size_t row = kTopScoreTopRow + rank;
        for (std::size_t col = 0; col < kTopScoreNameLength; ++col) {
            game.field.board[row][kTopScoreNameCol + col] = tile(slice[rank].name[col]);
        }
    }
}

// UpdateTopScores (tetris.asm:3737-3890). Compare the round's score against the slice's three
// entries, insert it if it beat one, stage all three rows, and ask for a redraw.
//
// The comparison is strictly greater: the original walks the packed-decimal pairs high pair first
// and takes the new-top-score branch only on a borrow, so an equal score falls through every pair to
// the next rank and ultimately does not displace anything (:3748-3756).
void updateTopScores(GameContext& game, Slice& slice) {
    const std::uint32_t score = game.engine.score;

    std::size_t insertAt = kTopScoreRowCount;  // past the end - no insert
    for (std::size_t rank = 0; rank < kTopScoreRowCount; ++rank) {
        if (score > slice[rank].score) {
            insertAt = rank;
            break;
        }
    }

    if (insertAt < kTopScoreRowCount) {
        // Shift the entries this one displaces down a rank, last first, dropping the old worst
        // (:3780-3812 shifts scores and names in two passes; the port moves whole entries).
        for (std::size_t rank = kTopScoreRowCount - 1; rank > insertAt; --rank) {
            slice[rank] = slice[rank - 1];
        }

        slice[insertAt].score = score;

        // The seed name: "a" in the first cell and the empty-cell glyph in the other five
        // (:3814-3823). The first cell starts on "a" because that is where the wheel starts.
        slice[insertAt].name.fill(CharTile::ELLIPSIS);
        slice[insertAt].name[0] = CharTile::LETTER_A;

        // The rank is the original's countdown, kept verbatim: 3 while checking against the best
        // entry, so beating the best records a 3 (:3797-3798).
        game.highScores.newScoreRank =
            static_cast<std::uint8_t>(kTopScoreRowCount - insertAt);
        game.highScores.nameEntryColumn = 0;  // :3830
        game.flow.blinkCounter          = 0;  // :3829
        game.audioCues.music            = MusicId::TOP_SCORE;  // :3831-3832
        game.highScores.newTopScore     = true;                // :3833
    }

    printSlice(game, slice);
    clearScoreAndStats(game);                          // :3887
    game.highScores.topScoresRedrawRequested = true;   // :3888-3889
}

// ── Name entry ──────────────────────────────────────────────────────────────────────────────────

// The glyph the wheel jumps to the space from, going up, and lands on from the space, going down.
// Heart mode swaps the multiplication sign for a heart, which is what makes a heart typeable
// (tetris.asm:4027-4031, :4059-4063) - the last of heart mode's effects.
CharTile skipGlyph(const GameContext& game) {
    return game.flow.heartMode != 0 ? CharTile::HEART : CharTile::MULTIPLICATION_SIGN;
}

// The wheel going up (tetris.asm:4025-4049): the skip glyph jumps to the space, the space wraps back
// to "a", everything else advances one glyph. With `digits` the digits stand between the skip glyph
// and the space: the skip glyph goes to "0", "0" to "8" advance one glyph, and "9" goes to the space.
CharTile wheelUp(CharTile current, CharTile skip, bool digits) {
    if (current == skip) {
        return digits ? CharTile::DIGIT_0 : CharTile::SPACE;
    }
    if (digits && current == CharTile::DIGIT_9) {
        return CharTile::SPACE;
    }
    if (current == CharTile::SPACE) {
        return CharTile::LETTER_A;
    }
    return static_cast<CharTile>(tile(current) + 1);
}

// The wheel going down (tetris.asm:4051-4077): the exact reverse - "a" drops to the space, the space
// drops to the skip glyph, everything else retreats one glyph. With `digits` the space drops to "9"
// instead, and "0" drops to the skip glyph.
CharTile wheelDown(CharTile current, CharTile skip, bool digits) {
    if (current == CharTile::LETTER_A) {
        return CharTile::SPACE;
    }
    if (current == CharTile::SPACE) {
        return digits ? CharTile::DIGIT_9 : skip;
    }
    if (digits && current == CharTile::DIGIT_0) {
        return skip;
    }
    return static_cast<CharTile>(tile(current) - 1);
}

static_assert(static_cast<int>(CharTile::DIGIT_9) - static_cast<int>(CharTile::DIGIT_0) == 9,
              "the digits are ten consecutive glyphs, so the wheel steps through them one at a time");

// The entry being named. It is not stored anywhere: the original keeps a pointer to the name cell
// across frames, but the pointer is fully derived from the game type, the chosen level and height,
// and the rank - so the port recomputes it (:3967-3970 reads the pointer back, :4095-4099 rewrites
// it as the column moves).
//
// The rank is the inverted counter, so rank 3 is the best entry and index 0. A rank outside 1..3
// cannot occur here: this state is only entered behind the new-top-score flag, which is only ever
// set together with a rank. Returning null on one keeps a corrupt rank from indexing the table.
TopScoreEntry* namedEntry(GameContext& game) {
    const std::uint8_t rank = game.highScores.newScoreRank;
    if (rank < 1 || rank > kTopScoreRowCount) {
        return nullptr;
    }
    const std::size_t index = kTopScoreRowCount - rank;

    // Which combination the round was played at is one derivation, shared with the statistics
    // tables (src/state/game_flow_state.h): a score and the round's counts have to land on the
    // same slice, and two readings of the same flow state could drift apart. A heart round inserts
    // into the parallel heart tables, so its score stands only against other heart rounds.
    const RoundCombination at = combinationOf(game.flow);
    if (at.heart) {
        switch (at.type) {
            case GameType::TYPE_B:
                return &game.highScores.typeBHeart[at.level][at.variant][index];
            case GameType::TYPE_C:
                return &game.highScores.typeCHeart[at.level][at.variant][index];
            case GameType::TYPE_A:
                break;
        }
        return &game.highScores.typeAHeart[at.level][index];
    }
    switch (at.type) {
        case GameType::TYPE_B:
            return &game.highScores.typeB[at.level][at.variant][index];
        case GameType::TYPE_C:
            return &game.highScores.typeC[at.level][at.variant][index];
        case GameType::TYPE_A:
            break;
    }
    return &game.highScores.typeA[at.level][index];
}

// The map row the cursor sits on. The original starts at the bottom of the three staged rows and
// steps up once per rank (:3952-3960), so rank 3 - the best entry - is the top row.
std::size_t cursorRow(std::uint8_t rank) {
    return topScoreNameRow(rank);
}

// PrintCharacter (tetris.asm:4114-4122): write one glyph into the displayed map. The original waits
// for the scanline blanking interval first, which is timing, not state.
void printCharacter(GameContext& game, std::size_t row, std::size_t col, CharTile glyph) {
    game.display.map[row][col] = tile(glyph);
}

// Whether `glyph` is on the wheel the entry turns: the letters, the period, the hyphen, the
// multiplication sign, the heart in heart mode, the digits with `digits`, and the space.
bool onWheel(CharTile glyph, bool heartMode, bool digits) {
    const std::uint8_t g = tile(glyph);
    if (g >= tile(CharTile::LETTER_A) && g <= tile(CharTile::MULTIPLICATION_SIGN)) {
        return true;  // a-z, ".", "-", "×" are one run
    }
    if (glyph == CharTile::HEART) {
        return heartMode;
    }
    if (g >= tile(CharTile::DIGIT_0) && g <= tile(CharTile::DIGIT_9)) {
        return digits;
    }
    return glyph == CharTile::SPACE;
}

static_assert(static_cast<int>(CharTile::MULTIPLICATION_SIGN) - static_cast<int>(CharTile::LETTER_A) == 28,
              "a to z, the period, the hyphen and the multiplication sign are one run of glyphs");

// Turn the picked cell's letter one step, Up's way for a positive `delta`. A cell holding a glyph off
// the wheel - an empty cell - turns as the space does.
void turnCell(GameContext& game, TopScoreEntry& entry, int delta, bool digits) {
    const std::size_t col  = game.highScores.nameEntryColumn;
    const bool        hearts = game.flow.heartMode != 0;
    const CharTile    from = onWheel(entry.name[col], hearts, digits) ? entry.name[col] : CharTile::SPACE;
    entry.name[col] = delta > 0 ? wheelUp(from, skipGlyph(game), digits) : wheelDown(from, skipGlyph(game), digits);
}

// Settle the picked cell's glyph into the map, so a blink cannot leave a space behind, and pick `next`.
void pickColumn(GameContext& game, const TopScoreEntry& entry, std::size_t row, std::size_t next) {
    const std::size_t col = game.highScores.nameEntryColumn;
    printCharacter(game, row, kTopScoreNameCol + col, entry.name[col]);
    game.highScores.nameEntryColumn = static_cast<std::uint8_t>(next);
}

// The first cell after the last one something is in, held to the last cell.
std::size_t endOfName(const TopScoreEntry& entry) {
    std::size_t end = kTopScoreNameLength;
    while (end > 0 && entry.name[end - 1] == CharTile::ELLIPSIS) {
        --end;
    }
    return std::min(end, kTopScoreNameLength - 1);
}

// The glyph the next character of `typed` writes, and how many bytes the character is. A letter is
// written as its small letter, which is the glyph the font draws for both; the multiplication sign and
// the heart arrive as their UTF-8 forms. Every other character, a multi-byte one included, has no glyph.
struct TypedCharacter {
    std::optional<CharTile> glyph;
    std::size_t             length = 1;
};

constexpr std::string_view kTypedMultiplicationSign = "\xC3\x97";  // U+00D7
constexpr std::string_view kTypedHeart              = "\xE2\x99\xA5";  // U+2665

TypedCharacter nextTyped(std::string_view typed) {
    const auto lead = static_cast<unsigned char>(typed.front());
    if (lead < 0x80U) {
        const char c = static_cast<char>(lead);
        if (c >= 'a' && c <= 'z') {
            return {static_cast<CharTile>(tile(CharTile::LETTER_A) + (c - 'a'))};
        }
        if (c >= 'A' && c <= 'Z') {
            return {static_cast<CharTile>(tile(CharTile::LETTER_A) + (c - 'A'))};
        }
        if (c >= '0' && c <= '9') {
            return {static_cast<CharTile>(tile(CharTile::DIGIT_0) + (c - '0'))};
        }
        switch (c) {
            case '.': return {CharTile::PERIOD};
            case '-': return {CharTile::HYPHEN};
            case ' ': return {CharTile::SPACE};
            default:  return {};
        }
    }
    if (typed.starts_with(kTypedMultiplicationSign)) {
        return {CharTile::MULTIPLICATION_SIGN, kTypedMultiplicationSign.size()};
    }
    if (typed.starts_with(kTypedHeart)) {
        return {CharTile::HEART, kTypedHeart.size()};
    }
    // Any other byte of a multi-byte character. Each is read and dropped on its own, so the whole
    // character goes: none of its bytes is below 0x80, and none starts either sequence above.
    return {};
}

// What the keyboard typed this frame, written into the name as a text field writes it.
void typeIntoName(GameContext& game, TopScoreEntry& entry, std::size_t row, bool digits) {
    const bool       hearts = game.flow.heartMode != 0;
    std::string_view typed{game.joypad.typed.begin(), game.joypad.typed.size()};
    while (!typed.empty()) {
        if (typed.front() == '\b') {
            typed.remove_prefix(1);
            const std::size_t col = game.highScores.nameEntryColumn;
            if (entry.name[col] == CharTile::ELLIPSIS) {
                if (col == 0) {
                    continue;
                }
                pickColumn(game, entry, row, col - 1);
            }
            entry.name[game.highScores.nameEntryColumn] = CharTile::ELLIPSIS;
            continue;
        }
        const TypedCharacter next = nextTyped(typed);
        typed.remove_prefix(next.length);
        if (!next.glyph || !onWheel(*next.glyph, hearts, digits)) {
            continue;
        }
        const std::size_t col = game.highScores.nameEntryColumn;
        entry.name[col]       = *next.glyph;
        if (col + 1 < kTopScoreNameLength) {
            pickColumn(game, entry, row, col + 1);
        }
    }
}

// .submitName (tetris.asm:4004-4017): print the glyph the cursor is on so a blink cannot leave a
// space behind, restore the menu music, clear the flag that routed here, persist the table, and
// return to the level picker for the game type just played.
void submitName(GameContext& game, TopScoreEntry& entry, std::size_t row, std::size_t col,
                const TopScoreSaved& saved) {
    printCharacter(game, row, kTopScoreNameCol + col, entry.name[col]);
    switchMusic(game);
    game.highScores.newTopScore = false;

    if (saved) {
        saved(game.highScores);
    }

    // Back to the level picker for the mode just played - each mode has its own.
    switch (game.flow.gameType) {
        case GameType::TYPE_B:
            game.flow.gameState = GameState::TYPE_B_LEVEL_SELECTION;
            break;
        case GameType::TYPE_C:
            game.flow.gameState = GameState::TYPE_C_LEVEL_SELECTION;
            break;
        default:
            game.flow.gameState = GameState::TYPE_A_LEVEL_SELECTION;
            break;
    }
}

// .pressedA (:4079-4100): settle the current glyph, then step right. Stepping off the last column
// submits instead - and the original leaves the column where it was when it does.
void forward(GameContext& game, TopScoreEntry& entry, std::size_t row, const TopScoreSaved& saved) {
    const std::size_t col = game.highScores.nameEntryColumn;
    printCharacter(game, row, kTopScoreNameCol + col, entry.name[col]);
    game.audioCues.square = SquareSfxId::CHANGE_SCREEN;

    const std::size_t next = col + 1;
    if (next == kTopScoreNameLength) {
        submitName(game, entry, row, col, saved);
        return;
    }

    game.highScores.nameEntryColumn = static_cast<std::uint8_t>(next);
    if (entry.name[next] == CharTile::ELLIPSIS) {
        entry.name[next] = CharTile::LETTER_A;  // nothing entered here yet - start at "a"
    }
}

// .pressedB (:4102-4112): settle the current glyph and step left. The first column is the left edge;
// there is no sound on this one and no seeding.
void back(GameContext& game, const TopScoreEntry& entry, std::size_t row) {
    const std::size_t col = game.highScores.nameEntryColumn;
    if (col == 0) {
        return;
    }
    pickColumn(game, entry, row, col - 1);
}

// The mouse's part of the frame. Keeps whether the mouse is over the picture, which is when the arrows
// are drawn, and acts on a click. Returns whether a click acted, which makes it the frame's input.
bool pointerFrame(GameContext& game, TopScoreEntry& entry, std::size_t row, const TopScoreSaved& saved,
                  bool digits) {
    const PointerState& mouse = game.joypad.pointer;
    bool&               here  = game.selectionScreens.mouseHere;
    here                      = mouseHereNow(here, mouse);
    if (!mouse.onScreen) {
        return false;
    }
    if (mouse.rightClicked) {
        back(game, entry, row);
        return true;
    }
    if (!mouse.clicked) {
        return false;
    }

    const render::TextFieldLayout layout = render::topScoreNameLayout(game.highScores.newScoreRank);
    const std::size_t             col    = game.highScores.nameEntryColumn;
    const int                     x      = mouse.cursor.x;
    const int                     y      = mouse.cursor.y;
    if (const int turn = here ? render::textFieldArrowAt(layout, static_cast<int>(col), x, y) : 0; turn != 0) {
        turnCell(game, entry, turn, digits);
        game.audioCues.square = SquareSfxId::TINK;
        return true;
    }
    const auto place = render::textFieldPlaceAt(layout, static_cast<int>(kTopScoreNameLength), x, y);
    if (!place) {
        return false;
    }
    if (static_cast<std::size_t>(*place) == col) {
        forward(game, entry, row, saved);
        return true;
    }
    const std::size_t target = std::min(static_cast<std::size_t>(*place), endOfName(entry));
    if (target != col) {
        pickColumn(game, entry, row, target);
        if (entry.name[target] == CharTile::ELLIPSIS) {
            entry.name[target] = CharTile::LETTER_A;  // as A starts a cell nothing is in
        }
    }
    return true;
}

}  // namespace

void clearTopScoreFields(GameContext& game) {
    // ClearTopScoreFields (tetris.asm:3934-3950): fourteen empty cells on each of the three rows -
    // the name field, the gap, and the score field together.
    for (std::size_t rank = 0; rank < kTopScoreRowCount; ++rank) {
        for (std::size_t col = 0; col < kTopScoreFieldWidth; ++col) {
            game.field.board[kTopScoreTopRow + rank][kTopScoreNameCol + col] =
                tile(CharTile::ELLIPSIS);
        }
    }
}

// The difficulty screens show the leaderboard a score will actually land in, so each reads the heart
// or the cartridge table by the mode that is on right now. A screen is only reached with the mode
// already chosen, so this leaderboard is always shown - it is the statistics screens, reachable
// without heart mode on, that keep heart content hidden until a heart round has been recorded.
void updateTypeATopScores(GameContext& game) {
    // UpdateTypeATopScores (tetris.asm:3641-3659): one slice of three entries per level.
    clearTopScoreFields(game);
    auto& table = game.flow.heartMode != 0 ? game.highScores.typeAHeart : game.highScores.typeA;
    updateTopScores(game, table[game.flow.typeALevel]);
}

void updateTypeCTopScores(GameContext& game) {
    // Type C's own slice, one per level and rise - the shape Type B's table has, for the same reason:
    // the round is picked as a pair, so a score only stands against others played at that pair.
    clearTopScoreFields(game);
    auto& table = game.flow.heartMode != 0 ? game.highScores.typeCHeart : game.highScores.typeC;
    updateTopScores(game, table[game.flow.typeCLevel][game.flow.typeCRise]);
}

void updateTypeBTopScores(GameContext& game) {
    // UpdateTypeBTopScores (tetris.asm:3661-3689): one slice per level and starting height.
    clearTopScoreFields(game);
    auto& table = game.flow.heartMode != 0 ? game.highScores.typeBHeart : game.highScores.typeB;
    updateTopScores(game, table[game.flow.typeBLevel][game.flow.typeBStartHeight]);
}

void drawTopScoresToVram(GameContext& game) {
    // DrawTopScoresToVRAM (tetris.asm:3893-3932), run from the frame's last beat (:235). The staged
    // rows live in the board and the displayed rows in the map, at the same coordinates.
    if (!game.highScores.topScoresRedrawRequested) {
        return;
    }

    // Two fields per row, six cells each, and the two-cell gap between them is stepped over rather
    // than copied (:3910-3913 advances both pointers twice without a write). The gap keeps whatever
    // the screen's backdrop put there; only the name and the score come from the board.
    for (std::size_t rank = 0; rank < kTopScoreRowCount; ++rank) {
        const std::size_t row = kTopScoreTopRow + rank;
        for (const std::size_t start : {kTopScoreNameCol, kTopScoreScoreCol}) {
            for (std::size_t col = start; col < start + kTopScoreNameLength; ++col) {
                game.display.map[row][col] = game.field.board[row][col];
            }
        }
    }

    game.highScores.topScoresRedrawRequested = false;
}

void enterTopScore(GameContext& game, const TopScoreSaved& saved, const Settings* settings) {
    // GameState_15 (tetris.asm:3952-4112).
    TopScoreEntry* entry = namedEntry(game);
    if (entry == nullptr) {
        return;
    }
    const bool digits = settings != nullptr && settings->nameDigits;

    const std::uint8_t rank = game.highScores.newScoreRank;
    const std::size_t  row  = cursorRow(rank);
    const std::size_t  col  = game.highScores.nameEntryColumn;

    // The cursor blink (:3971-3983). On the frames the frame timer reaches zero the phase flips and
    // the cell shows the glyph or a space, whichever the new phase selects; the timer reloads seven.
    if (game.flow.timer1 == 0) {
        game.flow.timer1 = kNameEntryBlinkInterval;
        game.flow.blinkCounter ^= 1;
        printCharacter(game, row, kTopScoreNameCol + col,
                       game.flow.blinkCounter == 0 ? entry->name[col] : CharTile::SPACE);
    }

    // What the keyboard typed is written first, then the mouse's click is read, then the buttons.
    typeIntoName(game, *entry, row, digits);
    if (pointerFrame(game, *entry, row, saved, digits)) {
        return;
    }

    // The input walk (:3984-4003) tests up before down and both before the buttons, and every branch
    // returns - so a held direction is the whole frame's input. Right and Left, which the cartridge
    // does not read here, follow Up and Down as they do in a text field.
    struct Repeated {
        Action action;
        int    turn;
        int    move;
    };
    constexpr std::array kRepeated{
        Repeated{Action::MenuUp, +1, 0},
        Repeated{Action::MenuDown, -1, 0},
        Repeated{Action::MenuRight, 0, +1},
        Repeated{Action::MenuLeft, 0, -1},
    };
    for (const Repeated& direction : kRepeated) {
        const bool isPressed = pressed(game, direction.action);
        const bool isHeld    = held(game, direction.action);
        if (!isPressed && !isHeld) {
            continue;
        }
        if (keyRepeatFire(game.flow.keyRepeatTimer, isPressed, isHeld)) {
            const std::size_t col = game.highScores.nameEntryColumn;
            if (direction.turn != 0) {
                turnCell(game, *entry, direction.turn, digits);
                game.audioCues.square = SquareSfxId::TINK;
            } else if (const auto next = static_cast<std::ptrdiff_t>(col) + direction.move;
                       next >= 0 && next < static_cast<std::ptrdiff_t>(kTopScoreNameLength)) {
                pickColumn(game, *entry, row, static_cast<std::size_t>(next));
            }
        }
        return;
    }

    if (pressed(game, Action::Confirm)) {
        forward(game, *entry, row, saved);
        return;
    }

    if (pressed(game, Action::Back)) {
        back(game, *entry, row);
        return;
    }

    if (pressed(game, Action::Start)) {
        submitName(game, *entry, row, game.highScores.nameEntryColumn, saved);
    }
}

bool topScoreNaming(const GameContext& game) noexcept {
    return game.flow.gameState == GameState::ENTER_TOP_SCORE;
}

void installHighScoreHandlers(GameStateDispatcher& dispatcher, const TopScoreSaved& saved,
                              const Settings* settings) {
    dispatcher.setHandler(GameState::ENTER_TOP_SCORE, [saved, settings](GameContext& g) {
        enterTopScore(g, saved, settings);
    });
}

}  // namespace kirpich::systems
