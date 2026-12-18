# First-launch preset

**Date:** 2026-12-17
**Status:** Partially implemented — built, waiting for its release

## Concept

A player starting Kirpich for the first time is asked how they prefer their game before the copyright screen, and the answer sets the game up for them:

> KIRPICH PROVIDES THE ORIGINAL GAME BOY TETRIS EXPERIENCE WITH OPTIONAL ENHANCEMENTS.
>
> HOW DO YOU PREFER YOUR GAME?
>
> PURIST · ORIGINAL · ENHANCED

- **Purist** — every enhancement off, and DMG mode on.
- **Original** — every enhancement off, and DMG mode off.
- **Enhanced** — every enhancement on, and DMG mode off.

It exists so that a new player does not have to go looking through the settings to turn on the statistics or the ghost piece when they have only just started. It applies a preset once and is no mode: every setting it touches stays the player's to change on the settings screen afterwards, and nothing remembers which preset was taken.

## Design decisions

### What a preset sets

The enhancements are the settings screen's enhancement pages: the ghost piece, the new game types, the audio fix, the statistics and the name digits. A preset sets those five and whether the DMG look is drawn, and nothing else — the window, the palette, the palette rotation, the fullscreen fill and the DMG look's own parts and contrast keep what they hold. Purist draws the DMG look whole (`all`).

### Original is where the cursor starts

The cursor opens on **Original**, the middle choice, and Up and Down reach the other two. A player who presses A or Start without reading gets the original game with no enhancements and the plain picture, which is the middle of the three. Original's values are also the defaults a player has before choosing anything, so a run that is closed on the question loses nothing.

### Who is asked

A launch asks when the player's save directory holds neither the settings document nor the statistics document. The settings are written only when a setting changes, so a returning player who never changed one has no settings document; the statistics are written at the end of every run, so every player who has run the game before has them and is not asked. A run closed on the question writes its statistics too, so the question is asked once.

### The screen

The words stand centered at the top of the screen, the statement and then the question, and the three choices stand under them in a column with the blinking hyphen cursor before the one it is on, as the connection menu's rows stand. The pad, the keyboard and the mouse all choose. B does nothing, because there is no screen behind this one. The font has no question mark, so one was drawn for the port's own glyph sheet in the font's two-pixel strokes.

## Implementation details

| Piece | Where |
|---|---|
| The three presets | `src/state/settings_preset.h` / `.cpp` — `SettingsPreset`, `applySettingsPreset` |
| The question's logic | `src/render/screens/first_launch/first_launch.h` / `.cpp` — `isFirstLaunch`, `openFirstLaunch`, the handler and its installer |
| The question's state, layout and picture | `src/render/screens/first_launch/` — `first_launch_state.h`, `layout.h`, `screen.h` / `.cpp` |
| The game state | `include/kirpich/game_state.h` — `FIRST_LAUNCH` (`$71`) |
| The question mark | `src/render/glyph_extras.h` — cell 39, `kQuestionGlyphCell`; `src/render/components/glyphs.cpp` maps `?` to it |
| The host | `src/main.cpp` — asks `isFirstLaunch` before anything is written, installs the handler with the settings wiring, opens the question after the boot, and draws it |
| The tests | `tests/test_first_launch.cpp` |

The developer guide is [`../engine/settings.md`](../engine/settings.md#the-first-launch-preset).

## Open questions / future work

None.
