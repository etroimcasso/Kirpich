#pragma once

// The gameplay session: the states a round passes through from setup to game over. Each is one game
// state — the frame dispatcher runs its handler once per frame — so these are free functions on
// GameContext, the same shape as the piece, line-clear, scoring, and screen systems; they own no state
// of their own.
//
// The flow: initGame sets a round up and enters normalGameplay, which runs one frame of play — the
// piece, line-clear, and scoring systems in a fixed order — until the stack tops out. Topping out
// enters initGameOver, which starts the curtain; gameOverCurtain paints the game-over screen and picks
// the ending (a high enough Type A score earns a rocket); gameOverScreen waits for the player and
// returns to the menu the round came from. initTypeBScoreboard drives the Type B results count-up.
//
// One init serves every mode. A Type A round, a Type B round, and an attract demo all run initGame and
// normalGameplay, forking internally on the game type; only a two-player round runs its own gameplay
// state. The pause routines below are shared with that two-player round.
//
// The exact per-state effects, the frame's step order, the pause and unpause laws, the ending
// thresholds, and the transitions — with source line anchors — are in docs/contracts/gameplay.md.
//
// What these do NOT do: draw anything. Turning the screen on, loading tilemaps, printing the level and
// pause text, and compiling the piece sprites into the display are the renderer's job; the handlers
// mutate the board, the sprite-object slots, the object buffer, the audio cue mailbox, and the
// game-flow timers, counters, and state. Demo playback and recording, garbage filling, and the whole
// reset are seams other systems fill (see the hooks below and the contract).

#include <cstddef>
#include <cstdint>
#include <functional>
#include <string_view>

#include "data/scene_sprites.h"  // SceneSprite
#include "state/display_state.h"  // BackgroundMap
#include "state/playing_field_state.h"  // PlayingFieldState
#include "state/sprite_renderer_state.h"  // SpriteSlot
#include "systems/game_context.h"
#include "systems/stats.h"  // NowNanos

namespace kirpich::systems {

class GameStateDispatcher;

// The four seams the gameplay frame calls where the original checks for the end of a demo, substitutes
// the demo's recorded input, records input, and restores the player's real input. All four do nothing
// during ordinary play, so every default is empty and an empty hook is skipped; demo playback and
// recording install the real ones, and tests pass probes to confirm each fires at its step.
struct GameplayDemoHooks {
    std::function<void(GameContext&)> checkForEndOfDemo;
    std::function<void(GameContext&)> simulateJoypad;
    std::function<void(GameContext&)> recordDemo;
    std::function<void(GameContext&)> restoreSavedJoypad;
};

// The seam the Type B init fires to fill the starting garbage: `rows` rows of it, taken from the fixed
// demo table when `useDemoTable` is set and generated otherwise. The default is a no-op — a build
// without the Type B work starts on an empty field — and the Type B unit installs the real fill.
using InitGarbageHook = std::function<void(GameContext& game, std::uint8_t rows, bool useDemoTable)>;

// The seam the Start+Select+B+A chord fires. The frame dispatcher carries the same seam and tests the
// same chord each tick; the gameplay frame tests it a second time, as the original does.
using SoftResetHook = std::function<void()>;

// ── State handlers ──────────────────────────────────────────────────────────────────────────────────

// GameState_0A — set a round up: clear the entry state, the board, and the score; pick the starting
// level and line count for the game type; load the gravity period; fill the piece pipeline; lay the
// Type B starting garbage; and enter play. `draw` supplies the piece randomizer.
//
// `now` reads the clock the round is timed against; it starts the round's own recording before the
// score is cleared, so a round left open by an earlier abandonment is closed with the score it
// earned. Without it the round still counts, at a length of zero.
void initGame(GameContext& game, const std::function<std::uint8_t()>& draw,
              const InitGarbageHook& initGarbage = {}, const NowNanos& now = {});

// GameState_00 — one frame of play: handle Start and Select, then (unless paused) run the demo input
// substitution, the piece, the line-clear scan and compaction, and the score award, in that order.
void normalGameplay(GameContext& game, const GameplayDemoHooks& demo = {},
                    const SoftResetHook& softReset = {}, const NowNanos& now = {});

// GameState_01 — start the game-over curtain: hide the piece sprites, clear the line-clear list, fill
// the field with the curtain tile (which starts the wipe), and arm the curtain timer. Topping out is
// where a round ends, so this is where its counts reach the tables.
void initGameOver(GameContext& game, const NowNanos& now = {});

// GameState_0D — the game-over curtain: once the timer expires, cue the game-over music and either
// hand off to the two-player end jingle or paint the solo game-over screen and pick its ending.
void gameOverCurtain(GameContext& game);

// GameState_04 — the game-over screen: wait for A, Start, or a left click anywhere over the picture,
// then return to the difficulty screen the round came from. `roundExit` decides where that actually
// leads - this is where a topped-out round (and every Type B win, which reaches here after its tally)
// truly ends, so the achievement
// check and the notice it may raise run here for every path except the rocket, which leaves through
// the bonus scene instead. Unset, the player goes to the difficulty screen directly.
void gameOverScreen(GameContext& game, const RoundExit& roundExit = {});

// GameState_0B — re-arm one unit of the Type B results count-up: once the timer expires, set the
// count-up phase and reload the timer.
void initTypeBScoreboard(GameContext& game);

// GameState_0C — waits for any button and advances to the first bonus-ending scene. Nothing reaches
// this state: no code path can write its index (the proof is in the contract). It is carried because it
// is a real entry in the dispatch table. The name is the one the state enum uses, because the original
// gives no clue what the state was for.
void state0CUnknown(GameContext& game);

// ── Pause ───────────────────────────────────────────────────────────────────────────────────────────

// HandleStartSelect — the soft-reset chord, then (unless a demo is running) Start to pause or unpause
// and Select to toggle the preview piece. Shared with the two-player round.
//
// Returns whether the frame continues. The original reaches its reset with a jump, not a call
// (tetris.asm:4444), so a matched chord abandons the rest of the frame outright — the caller runs
// nothing further. Every other path returns true. See docs/contracts/boot.md §10.
// `now` banks the round's played time when the player pauses and re-stamps it when they resume, so
// paused time - and time on a screen opened from a pause - is not counted as play.
//
// Escape on the keyboard (Action::LeaveField) is the pause's press as Start is, in one-player and two-player play:
// everything Start does to the pause below, Escape does too.
//
// While paused, A opens the settings screen, in one-player and two-player play alike, and so does a left click on
// the settings hint (settingsHintAt); a left click on the PAUSE message (pauseMessageAt) is Start. The pause keeps whether the mouse is over the picture
// (ScreenUiState::pauseMouseHere), which is when the message and the hint say to click rather than naming Start
// and A; nothing else in a round takes the mouse. In two-player
// play Start pauses on either copy, and unpauses only on the copy that paused: it changes
// LinkState::pausedHere, asks for the other copy to be told, and puts the change into effect
// (applyTwoPlayerPause). On a copy the other one has paused, Start does nothing.
//
// On a room host's copy, while a round it plays is paused (hostsRoomRound), Select opens the Room menu over
// the round (openRoomMenu, returning to TWO_PLAYER_GAME) instead of toggling the preview piece. Unpaused, on a
// joiner's copy and in a Host Game, Select toggles the preview piece as always.
[[nodiscard]] bool handleStartSelect(GameContext& game, const SoftResetHook& softReset = {},
                                     const NowNanos& now = {});

// Whether a one-player round is in play: in NORMAL_GAMEPLAY, not paused, and no demo playing - the round Start
// pauses (handleStartSelect). A two-player round is not one, since its pause is a message to the other copy.
[[nodiscard]] bool onePlayerRoundInPlay(const GameContext& game) noexcept;

// Pause a one-player round in play exactly as Start pauses it; anything else is left as it is. `now` is when the
// round stopped being played, which its played time is banked up to. The host calls it as the program comes back
// to the screen, with the time it left, so a player who looked away comes back to the pause and the time away is
// not played time.
void pauseOnePlayerRoundInPlay(GameContext& game, const NowNanos& now = {});

// Put a two-player pause into effect: the round is paused while either copy holds it so
// (LinkState::pausedHere, pausedThere). On the change to paused, the round's played time is banked, the
// music pauses and PAUSE is printed over the panel of the map in play (printTwoPlayerPause), which the
// round never leaves; on the change back, the time is re-stamped against `now`, the music resumes and
// the word is erased. Does nothing while `paused` already says what the two copies do.
void applyTwoPlayerPause(GameContext& game, const NowNanos& now = {});

// ── Shared board helpers ────────────────────────────────────────────────────────────────────────────

// FillPlayingFieldAndWipe — start a field wipe, then fill every visible field cell with `fill`. Both
// halves matter: the init disarms the wipe immediately afterwards, the two game-over callers let it
// run. See the contract.
void fillPlayingFieldAndWipe(GameContext& game, std::uint8_t fill);

// ── Shared round-init helpers ───────────────────────────────────────────────────────────────────────
//
// The one-player round init and the two-player one (systems/two_player_setup.h) both lay these down.

// Call_1FF2 (tetris.asm:5061-5075): empty the ten field cells of board rows 30 and 31, the two rows at
// the bottom of the board.
void clearBelowFieldRows(PlayingFieldState& field);

// Where the PAUSE message stands: rows 3 to 12, from column 3, eight columns wide ($9C63, tetris.asm:4158-4161).
inline constexpr std::size_t kPauseMessageRow  = 3;
inline constexpr std::size_t kPauseMessageCol  = 3;
inline constexpr std::size_t kPauseMessageRows = 10;

// The message's first two words while the mouse is over the picture: "click" over "here", each over a dotted
// rule of its own length and centered in the message's eight columns as the cartridge's words are, so the
// message reads "click here to continue game" where it reads "hit start to continue game".
inline constexpr std::string_view kPauseMessageMouseFirstWord  = "click";
inline constexpr std::string_view kPauseMessageMouseSecondWord = "here";

// Stamp the PAUSE message into `map` at row 3, column 3 ($9C63, tetris.asm:4158-4161) - the paused screen's label,
// which both round inits write into the second map - with its first two words the mouse's while `mouseHere`.
void stampPauseMessage(BackgroundMap& map, bool mouseHere = false);

// Whether a pixel of the Game Boy's screen is on the PAUSE message: its rows across the field's ten columns. A
// left click there, while the round is paused, continues it as Start does (handleStartSelect) - on a two-player
// round only on the copy that paused, as Start.
[[nodiscard]] constexpr bool pauseMessageAt(int x, int y) noexcept {
    constexpr int kCell = 8;
    const int     left  = static_cast<int>(kPlayingFieldOriginCol) * kCell;
    const int     top   = static_cast<int>(kPauseMessageRow) * kCell;
    return x >= left && x < left + static_cast<int>(kPlayingFieldCols) * kCell && y >= top &&
           y < top + static_cast<int>(kPauseMessageRows) * kCell;
}

// The port's own hint on a pause, "hit a" over "settings", and where it goes: the field area's lower
// part, where a paused player is already looking. It says which button opens the settings screen,
// because the cartridge has no such screen and so leaves no habit to lean on. It borrows the wording and
// the centering of the message above it on the paused screen ("hit start to continue game"), and names
// the button the way the game names its buttons rather than the way any one keyboard spells it.
inline constexpr std::size_t kSettingsHintRow = 14;
inline constexpr std::size_t kSettingsHintCol = 3;

// The hint's words. Its first line names the button, or, while the mouse is over the picture, says to click: the
// hint itself is what a click opens the settings screen from (settingsHintAt). The second line is the same for
// both, so "hit a" over "settings" reads as "click here" over "settings".
inline constexpr std::string_view kSettingsHintButtonWords   = "hit a";
inline constexpr std::string_view kSettingsHintMouseWords    = "click here";
inline constexpr std::string_view kSettingsHintSettingsWords = "settings";

// Write the hint's words into `map`, the first line for the mouse while `mouseHere`. The one-player round init
// writes the button's into the second map, the paused screen, and the render layer draws the paused field with the
// mouse's words over it (render/mouse_pause_field.h); a two-player pause draws the same picture over the round
// (render/two_player_pause.h).
void stampSettingsHint(BackgroundMap& map, bool mouseHere = false);

// Whether a pixel of the Game Boy's screen is on the settings hint: its two rows, across the field's ten columns.
// A left click there, while the round is paused, opens the settings screen as A does (handleStartSelect).
[[nodiscard]] constexpr bool settingsHintAt(int x, int y) noexcept {
    constexpr int kCell = 8;
    const int     left  = static_cast<int>(kPlayingFieldOriginCol) * kCell;
    const int     top   = static_cast<int>(kSettingsHintRow) * kCell;
    return x >= left && x < left + static_cast<int>(kPlayingFieldCols) * kCell && y >= top && y < top + 2 * kCell;
}

// The room hint on a room host's pause, "hit select" over "room", in the two rows under the settings hint:
// each line centered across the field's ten columns, as the settings hint's lines are. It names the button
// that opens the Room menu over the paused round (handleStartSelect).
inline constexpr std::string_view kRoomHintSelectWords = "hit select";
inline constexpr std::string_view kRoomHintRoomWords   = "room";
inline constexpr std::size_t      kRoomHintRow         = kSettingsHintRow + 2;

// The column that centers `words` across the field's ten columns, the odd cell to the right.
[[nodiscard]] constexpr std::size_t centeredInField(std::string_view words) noexcept {
    return kPlayingFieldOriginCol + (kPlayingFieldCols - words.size()) / 2;
}

static_assert(kRoomHintRow + 1 < kPlayingFieldRows, "the room hint's two rows are inside the field");
static_assert(kRoomHintSelectWords.size() <= kPlayingFieldCols && kRoomHintRoomWords.size() <= kPlayingFieldCols,
              "the room hint's words are inside the field's ten columns");
static_assert(centeredInField(kSettingsHintButtonWords) == kSettingsHintCol + 1,
              "the button's line stands where the settings hint has always drawn it");
static_assert(kSettingsHintMouseWords.size() <= kPlayingFieldCols,
              "the mouse's line is inside the field's ten columns");
static_assert(centeredInField(kRoomHintSelectWords) == 2 && centeredInField(kRoomHintRoomWords) == 5,
              "the room hint stands where the approved pause picture draws it");

// Write the room hint's words into `map`. Only a two-player pause draws it (render/two_player_pause.h), and only
// on a room host's copy.
void stampRoomHint(BackgroundMap& map);

// PrintPauseText (tetris.asm:4561-4575): the word PAUSE in the five cells at row 7, columns 14-18 of
// `map` ($98EE), the panel's blank strip between the height and the lines. A two-player pause prints
// it into the map in play, on both copies, because two-player play never switches to the paused
// screen.
void printTwoPlayerPause(BackgroundMap& map);

// The same five cells given back to the two-player backdrop (tetris.asm:4547-4554), which the
// two-player unpause does on both copies.
void eraseTwoPlayerPause(BackgroundMap& map);

// CopyUntilFF (tetris.asm:6267-6276) applied to one descriptor: copy a stored sprite template into a
// slot, status, position, sprite and attributes. A round init seeds both piece slots this way, and that
// is where the two pieces get their screen positions: the preview's position is the only thing that
// ever puts it in its box, and the pieces themselves only ever change which sprite they show. Without
// it a round inherits whatever the previous screen left in the slots.
void loadSpriteTemplate(SpriteSlot& dst, const SceneSprite& src);

// ── Installer ───────────────────────────────────────────────────────────────────────────────────────

// Everything the gameplay handlers need from systems that are not the gameplay session itself. `draw`
// is required — the piece pipeline cannot run without a randomizer; the rest default to inert.
struct GameplayWiring {
    std::function<std::uint8_t()> draw;
    GameplayDemoHooks             demo{};
    InitGarbageHook               initGarbage{};
    SoftResetHook                 softReset{};

    // The clock a round is timed against. Without it every round is recorded at a length of zero;
    // everything else about the round is still counted.
    NowNanos now{};

    // How the game-over screen is left - a round has truly ended, and this decides where the player
    // goes. The achievement round-end check and its notice hang off it; unset, the destination the
    // screen picked stands.
    RoundExit roundExit{};
};

// Install the seven gameplay handlers into their dispatch slots ($0A, $00, $01, $0D, $04, $0B, $0C).
void installGameplayHandlers(GameStateDispatcher& dispatcher, GameplayWiring wiring);

}  // namespace kirpich::systems
