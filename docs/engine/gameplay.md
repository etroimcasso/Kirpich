# Gameplay session

The states a round passes through from setup to game over: the shared init, the per-frame gameplay loop, the pause, the game-over chain, and the Type B results re-arm. The behavioral specification — what the original game does, line by line — is in [`../contracts/gameplay.md`](../contracts/gameplay.md); the design rationale is in [`../features/gameplay.md`](../features/gameplay.md).

## Where it lives

| File | Holds |
|---|---|
| `src/systems/gameplay.h` / `.cpp` | The `kirpich::systems` gameplay handlers, the pause family, the helpers both round inits share, and their file-local helpers. |
| `src/systems/audio_cues.h` | `AudioPauseCommand` and the `pause` mailbox the pause path writes. |
| `tests/test_gameplay.cpp` | The behavioral tests. |

The functions take a `GameContext&` (`src/systems/game_context.h`) and read or write through it. They own no state: the board lives on `PlayingFieldState`, the piece sprites on `SpriteRendererState`, the score and preview flag on `EngineState`, the timers, level, line count, and selections on `GameFlowState`, the link-cable buffers on `MultiplayerState`, the round's recording on `StatsState`, and the audio cues on the `AudioCues` member.

One init serves every mode. A Type A round, a Type B round, a Type C round and an attract demo all run `initGame` and `normalGameplay`, forking internally on the game type — the starting level, the line count, the backdrop and the mode's own opening work (Type B's starting garbage, Type C's rise counter) all come out of that fork. A two-player round runs its own gameplay state ([`two-player.md`](two-player.md)) and shares `handleStartSelect`, the game-over curtain, and the round-init helpers below.

## The surface

```cpp
namespace kirpich::systems {

// The four steps the gameplay frame calls where the original handles a demo. Each does nothing during
// ordinary play, so every default is empty and an empty hook is skipped.
struct GameplayDemoHooks {
    std::function<void(GameContext&)> checkForEndOfDemo;
    std::function<void(GameContext&)> simulateJoypad;
    std::function<void(GameContext&)> recordDemo;
    std::function<void(GameContext&)> restoreSavedJoypad;
};

// Fill `rows` rows of starting garbage, from the fixed demo table when `useDemoTable` is set.
using InitGarbageHook = std::function<void(GameContext& game, std::uint8_t rows, bool useDemoTable)>;

// Fired by the Start+Select+B+A chord. The frame dispatcher carries the same seam.
using SoftResetHook = std::function<void()>;

// Everything the handlers need from systems other than this one. `draw` is required; the rest are inert
// by default.
struct GameplayWiring {
    std::function<std::uint8_t()> draw;
    GameplayDemoHooks             demo{};
    InitGarbageHook               initGarbage{};
    SoftResetHook                 softReset{};
    NowNanos                      now{};        // the clock a round is timed against (statistics.md)
    RoundExit                     roundExit{};  // how the game-over screen is left (achievements.md)
};

// Set a round up: start its recording, clear the entry state, board, and score; pick the starting level
// and line count for the game type; load the gravity period; fill the piece pipeline; lay the Type B
// starting garbage or arm the Type C rise counter.
void initGame(GameContext& game, const std::function<std::uint8_t()>& draw,
              const InitGarbageHook& initGarbage = {}, const NowNanos& now = {});

// One frame of play: handle Start and Select, then (unless paused) run the demo input substitution,
// the piece, the line-clear scan and compaction, and the score award, in that order.
void normalGameplay(GameContext& game, const GameplayDemoHooks& demo = {},
                    const SoftResetHook& softReset = {}, const NowNanos& now = {});

// Start the game-over curtain: close the round's recording, mark it concluded for the achievement
// check, hide the piece sprites, clear the line-clear list, fill the field with the curtain tile, and
// arm the curtain timer.
void initGameOver(GameContext& game, const NowNanos& now = {});

// The game-over curtain: cue the game-over music, then either hand off to the two-player end jingle or
// paint the solo game-over screen and pick its ending.
void gameOverCurtain(GameContext& game);

// The game-over screen: wait for A, Start, or a left click anywhere over the picture, then return to the
// difficulty screen the round came from - through `roundExit`, which may put the achievements notice in between.
void gameOverScreen(GameContext& game, const RoundExit& roundExit = {});

// Re-arm one unit of the Type B results count-up.
void initTypeBScoreboard(GameContext& game);

// Waits for any button and advances to the first bonus-ending scene. Unreachable in play.
void state0CUnknown(GameContext& game);

// The soft-reset chord, then Start or Escape to pause or unpause and Select to toggle the preview piece; A
// opens the settings screen while paused. Returns false when the chord fired and the frame must end.
[[nodiscard]] bool handleStartSelect(GameContext& game, const SoftResetHook& softReset = {},
                                     const NowNanos& now = {});

// Put a two-player pause, or the end of one, into effect when either copy has changed it.
void applyTwoPlayerPause(GameContext& game, const NowNanos& now = {});

// Whether a one-player round is in play — the round Start pauses — and the pause entered as the program comes
// back to the screen, exactly as Start enters it; anything else is left as it is.
[[nodiscard]] bool onePlayerRoundInPlay(const GameContext& game) noexcept;
void pauseOnePlayerRoundInPlay(GameContext& game, const NowNanos& now = {});

// Start a field wipe, then fill every visible field cell with `fill`.
void fillPlayingFieldAndWipe(GameContext& game, std::uint8_t fill);

// Shared with the two-player round (two-player.md):
void clearBelowFieldRows(PlayingFieldState& field);          // empty board rows 30 and 31's field cells
void stampPauseMessage(BackgroundMap& map, bool mouseHere = false);  // the PAUSE label at row 3, column 3
constexpr bool pauseMessageAt(int x, int y) noexcept;        // its rows across the field: a click there is Start
void stampSettingsHint(BackgroundMap& map, bool mouseHere = false);  // "hit a" (or "click here") over "settings", rows 14-15
constexpr bool settingsHintAt(int x, int y) noexcept;        // the hint's two rows across the field: a click there opens the settings
void printTwoPlayerPause(BackgroundMap& map);                 // PAUSE at row 7, columns 14-18
void eraseTwoPlayerPause(BackgroundMap& map);                 // those five cells back to the backdrop
void loadSpriteTemplate(SpriteSlot& dst, const SceneSprite& src);  // seed a piece slot from its template

void installGameplayHandlers(GameStateDispatcher& dispatcher, GameplayWiring wiring);

}  // namespace kirpich::systems
```

## Installing the handlers

`installGameplayHandlers` puts the seven handlers in their dispatch slots: `INIT_GAME`, `NORMAL_GAMEPLAY`, `INIT_GAME_OVER`, `GAME_OVER_CURTAIN`, `GAME_OVER_SCREEN`, `INIT_TYPE_B_SCOREBOARD` and `STATE_0C_UNKNOWN`. It takes a `GameplayWiring` because the piece pipeline cannot run without a randomizer — `draw` is required; everything else defaults to inert. The init, the frame and the game-over init read `now`; the game-over screen reads `roundExit`.

```cpp
// registerPieceRandom hosts the draw core on the virtual machine and hands back a callable
// (see piece-random.md); it converts straight into the wiring's std::function.
const auto draw = kirpich::vm::registerPieceRandom(vm);

kirpich::systems::GameplayWiring wiring;
wiring.draw = draw;
kirpich::systems::installGameplayHandlers(dispatcher, wiring);
```

Leaving `initGarbage` unset starts every Type B round on an empty field; leaving the `demo` hooks unset makes the four demo steps no-ops, which is what an ordinary round wants anyway. Leaving `now` unset records every round at a length of zero, and leaving `roundExit` unset sends the player straight to the difficulty screen.

## The frame

`normalGameplay` runs twelve steps in a fixed order, and the order is observable:

1. `handleStartSelect` — pause, preview toggle, soft-reset chord
2. stop here if paused
3. check whether the demo has ended *(hook)*
4. substitute the demo's recorded input *(hook)*
5. record input *(hook)*
6. `rotateAndShiftPiece`
7. `dropPiece`
8. `checkForCompletedRows`
9. `lockPieceIntoBackground`
10. `moveBlocksDownAfterLineClear`
11. `addLineClearScore`
12. restore the player's real input *(hook)*

The scan runs before the lock, so a piece is scanned in the position it had on entry to the frame; the compaction runs before the award, so the award sees the tallies the compaction produced. Steps 6–11 are the piece, line-clear, and scoring systems — see [`piece-system.md`](piece-system.md), [`line-clear.md`](line-clear.md), and [`scoring-system.md`](scoring-system.md). A soft-reset chord at step 1 ends the frame there.

## Pausing

Start pauses and unpauses, and so does Escape on the keyboard (`Action::LeaveField`), in one-player and two-player play alike. Pausing shows the second background map — the paused screen, the panel without the field, its PAUSE label and the settings hint — writes `AudioPauseCommand::PAUSE` into the cue mailbox, banks the round's played time, and hides both piece sprites; unpausing shows the first map again, writes `UNPAUSE`, re-stamps the round's time and brings the active piece back, plus the preview if the player has not hidden it with Select. While paused, A opens the settings screen, which the hint on the paused screen says: `hit a` over `settings`, written into the second map by the round init (`stampSettingsHint`). While the mouse is over the picture the paused screen's words say to click instead: the message reads `click here to continue game`, its first two words `click` over five dots and `here` over four, centered in its eight columns as the cartridge's `hit` and `start` are, and the hint reads `click here` over `settings`. A left click on the message's rows (`pauseMessageAt`) is Start, continuing the round - in two-player play only on the copy that paused, as Start - and a left click on the hint's two rows (`settingsHintAt`) opens the settings screen as A does. The pause keeps whether the mouse is here (`ScreenUiState::pauseMouseHere`): once it moves over the picture, or as the pause finds it anywhere but the corner a mouse that has never moved is reported at, until it leaves. On the one-player paused screen the paused field with the mouse's words is drawn over the map (`MousePauseField`, `mousePauseFieldShown`, `src/render/mouse_pause_field.h`): the two-player pause's field (`PausedField`), which is the one-player paused screen's cell for cell, so the map keeps the buttons' words. Nothing else in a round takes the mouse. A running demo suppresses all of it — recorded input cannot pause the game.

`handleStartSelect` is shared with the two-player round. There either copy may pause, only the copy that paused may unpause, and the pause does not switch maps: `applyTwoPlayerPause` prints PAUSE over the panel of the screen in play (`printTwoPlayerPause`) and erases it on the unpause. What the player sees is the one-player paused screen all the same, drawn over the round. [`two-player.md`](two-player.md#the-pause) covers how the two copies keep one pause between them.

Coming back to the screen pauses a round too. `onePlayerRoundInPlay(game)` is whether a one-player round is in play — `NORMAL_GAMEPLAY`, not paused, no demo running — and `pauseOnePlayerRoundInPlay(game, now)` pauses it exactly as Start does, `now` being the moment the round stopped being played, and leaves anything else as it is. The host registers it as the platform's resume action with the time the program left the screen, so on a device that puts a program away a player comes back to the pause and the time away is not played time; a two-player round is left alone, since its pause is a message to the other copy. On the desktop the action never runs.

## The endings

A Type A round that finishes above 100 000 points earns a rocket ending instead of the plain game-over screen. `gameOverCurtain` looks the tier up with `rocketSpriteForScore` (see [`scoring.md`](scoring.md)), stages the sprite, and advances to the bonus scene; below the lowest tier, and in every Type B round, it goes to the game-over screen. In a two-player round the curtain hands off to the round-end jingle instead (`TWO_PLAYER_END_JINGLE`, with the transfer flag set to `$1B`).

Topping out is where a round ends: `initGameOver` closes the round's recording and marks it concluded for the achievement check, which runs when the game-over screen is left (through `roundExit`) or, for a rocket, when the bonus scene is.

## Gotchas

- **`fillPlayingFieldAndWipe` arms a wipe as well as filling.** `initGame` disarms it on the next line; the two game-over callers let it run. If you add a caller, decide which you want.
- **`handleStartSelect` returns a flag the caller must honor.** It is `[[nodiscard]]` for that reason: ignoring it runs work the original skips.
- **`state0CUnknown` cannot be reached.** Nothing writes its dispatch index. It exists because the dispatch table has the entry.

## What to change where

| To change | Edit |
|---|---|
| What a round starts with (level, line count, drop timing) | `initGame` in `src/systems/gameplay.cpp` |
| The order of the frame's steps | `normalGameplay` in the same file |
| The pause or preview input law | `handleStartSelect` / `handleSelect` in the same file |
| The curtain, screen, or ending timings | the frame-count constants at the top of the same file |
| Which score earns which rocket | `kBonusEndings` in `src/data/generated/scoring_data.inc` — see [`scoring.md`](scoring.md) |
| Where the game-over text sits on the board | the `printWindowBlock` calls in `gameOverCurtain` |
| The garbage a Type B round starts with | the `InitGarbageHook` the caller installs |
| Where the paused screen's PAUSE label sits | `kPauseMessageRow` / `kPauseMessageCol` beside `stampPauseMessage`; both round inits use it |
| The settings hint's words or place, on both pauses | `stampSettingsHint` in the same file and `kSettingsHintRow` / `kSettingsHintCol` / `kSettingsHintButtonWords` / `kSettingsHintMouseWords` in `src/systems/gameplay.h`; where a click finds it, `settingsHintAt`; the PAUSE message's mouse words, `stampPauseMessage` and `kPauseMessageMouseFirstWord` / `kPauseMessageMouseSecondWord`, and where a click finds it, `pauseMessageAt`; the one-player pause's mouse field, `src/render/mouse_pause_field.{h,cpp}` |
| Where the two-player pause word sits | `kTwoPlayerPauseRow` / `kTwoPlayerPauseCol` beside `printTwoPlayerPause` |
| Where a round's piece slots start | the templates `activePieceSprite()` / `previewPieceSprite()` in `src/data/scene_sprites.h`, copied by `loadSpriteTemplate` |
| Who may pause a two-player round | the two-player branch of `handleStartSelect` |
| What coming back to the screen pauses | `onePlayerRoundInPlay` in the same file; the host's `resumeAction` in `src/main.cpp` |
