# The boot path

How the machine starts, and what the four-button reset chord runs. The behavioral specification — what the original game does, line by line — is in [`../contracts/boot.md`](../contracts/boot.md); the design rationale is in [`../features/boot.md`](../features/boot.md).

## Where it lives

| File | Holds |
|---|---|
| `src/systems/boot.h` / `.cpp` | `coldBoot`, `softReset`, `bootGame`, and `clearFirstBackgroundMap`. |
| `src/main.cpp` | Calls `bootGame` once at startup, opens the first-launch question on a first launch, and installs the reset into both of its seams. |
| `tests/test_boot.cpp` | The behavioral tests. |

## The surface

```cpp
namespace kirpich::systems {

void coldBoot(GameContext& game);
void softReset(GameContext& game);
void bootGame(GameContext& game, retropp::SaveStore& saves);
void clearFirstBackgroundMap(DisplayState& display);

}
```

`coldBoot` returns the whole state aggregate to its power-on values, fills the first background map with the character map's space glyph, leaves the second map zeroed, requests the sound driver's startup, and writes the three values the following screens read — Type A, music A, and the copyright screen as the state to dispatch next.

`softReset` is `coldBoot` with what outlives a reset carried across it:

| Carried | Where it lives |
|---|---|
| the six top-score tables, the heart tables included | `HighScoreState` |
| the statistics, whole, their session timing and an open two-player match included | `GameContext::stats` |
| the unlocked achievements | `AchievementState::unlocked` |
| the rules of a two-player game, while another copy is linked | `GameFlowState::twoPlayerRules` |
| the other player's profile, while another copy is linked | `LinkState::opponentProfile`, `opponentIconPending` |

Everything else returns to boot, the four score-entry bytes that live alongside the tables in `HighScoreState` included. The two-player rules and the other player's profile are carried only while `LinkState::linked` is true as `softReset` is called. The reset chord hangs up first (`LinkTransport::hangUp`), so after a reset nobody is linked, the rules are off and the profile is gone ([two-player.md](two-player.md#the-rules)).

`bootGame` is `coldBoot` followed by a read of the player's saved top scores, statistics and achievements. It exists so that ordering lives in one place: the boot clears the tables, so the loads have to follow it.

## Wiring

```cpp
kirpich::systems::GameContext        game;
retropp::SaveStore                   saves;
kirpich::systems::GameStateDispatcher dispatcher;

// One closure, both seams — the original reaches one reset routine from both of the places that
// detect the chord. The dispatcher's own reset goes with it, so the frame after a reset reads every
// held button as freshly pressed.
const auto reset = [&game, &dispatcher] {
    // The host also announces the reset over a link, or hangs up on a connect screen, and closes the
    // round being recorded.
    kirpich::systems::softReset(game);
    dispatcher.reset();
};
dispatcher.softReset = reset;

kirpich::systems::installGameplayHandlers(
    dispatcher, kirpich::systems::GameplayWiring{ /* … */ .softReset = reset });

kirpich::systems::bootGame(game, saves);
if (firstLaunch) {                                  // isFirstLaunch(saves), asked before anything is written
    kirpich::systems::openFirstLaunch(game);
}
```

A first launch asks the player how they prefer their game before the copyright screen: `openFirstLaunch` replaces the state the boot left with `FIRST_LAUNCH`, and the answer goes on to `INIT_COPYRIGHT` ([settings.md](settings.md#the-first-launch-preset)). Every other launch dispatches the copyright screen first.

Both seams matter. The frame dispatcher tests the chord every tick, and the gameplay frame tests it a second time, because the original does both. Leaving either unassigned makes the chord do nothing in that path.

A matched chord also ends the gameplay frame: `handleStartSelect` returns `false` and `normalGameplay` stops there, so the piece, the line-clear scan, the lock and the score award do not run on a frame the machine was reset in. That return value is `[[nodiscard]]` — every caller has to decide what to do with it.

## What the boot does not do

The original's startup routine spends roughly a third of its length writing display, interrupt, stack and timer registers. This port draws through a display the engine owns and takes its frame from the engine's run loop, so those writes have nothing to reach and produce no code here. [`../contracts/boot.md`](../contracts/boot.md) §4 accounts for every line of that routine and what became of it — check there before concluding something was dropped.

The sound driver's own startup (switching the sound hardware on, clearing the driver's work RAM, and its initialization call) is real and does run, but it lives in the driver's startup routine rather than here; `coldBoot` asks for that whole startup to be run again by setting the driver-restart request the frame's sound step consumes.

**Not the plain initialization the game asks for elsewhere.** That entry leaves the driver's pause-tune timer set, and while it is set the driver plays the pause tune and never reaches its sound routines — so a reset that only initialized would silence every effect and all music for the rest of the session. The work-RAM clear is what puts that byte back, and only the whole startup performs one. See [`sound-driver.md`](sound-driver.md).

## Changing behavior

- **What a boot leaves behind** — the three assignments at the end of `coldBoot`. They carry the original's byte values through the `GameType`, `MusicType` and `GameState` enumerators.
- **What a reset preserves** — the members saved and restored in `softReset`. Save by member, not by structure: `HighScoreState` also holds four bytes that a reset is supposed to clear.
- **The background map fill** — `clearFirstBackgroundMap` in `src/systems/boot.cpp`. It fills the first map only, and with the space glyph rather than zero. The two-player victory and defeat screens run it before they draw.
- **The startup order** — `bootGame`. The clear precedes the load; reversing them would wipe the scores the launch just read.
- **Which buttons the chord is** — not here. The chord is tested in `src/systems/game_state_dispatcher.cpp` and again in `src/systems/gameplay.cpp`; this unit supplies only what happens once one matches. See [`dispatcher.md`](dispatcher.md).

## Build and test

```
cmake --build build
ctest --test-dir build -R '^Boot\.'
```
