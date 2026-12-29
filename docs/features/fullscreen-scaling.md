# Fullscreen scaling

**Date:** 2026-11-30; revised 2026-12-28 (the window that is the screen)
**Status:** Complete

## Concept

How the picture fills the screen. The Game Boy's picture is 160 × 144, a shape no modern display has, so fullscreen always leaves bars somewhere; the question is how large the picture is drawn inside them and what shape its pixels are. A window raises only the second question, because a window is sized to its picture.

Two rows on the Display screen answer them:

| Row | Values | Default | Reaches |
|---|---|---|---|
| `scaling` | `fit` — the largest scale that fits, whole or not · `integer` — the largest whole multiple | `fit` | fullscreen |
| `aspect` | `square` — the handheld's own pixel · `wide` — an 8:5 pixel, which makes the picture 16:9 | `square` | a window, and fullscreen at `fit` |

## What each choice draws

On a 1920 × 1080 screen, fullscreen:

| Choice | Picture | Bars |
|---|---|---|
| `integer` | 1120 × 1008, seven times over | 400 pixels at each side, 36 above and below |
| `fit`, `square` | 1200 × 1080, seven and a half times over | 360 pixels at each side, none above or below |
| `fit`, `wide` | 1920 × 1080 | none |

`wide` is a 16:9 picture, so it fills any 16:9 screen exactly — 3840 × 2160 as well. On a screen of another shape it fills the axis that binds and leaves bars on the other: 2560 × 1440 with 80 pixels above and below on a 2560 × 1600 (16:10) screen, and 2560 × 1440 with 440 pixels at each side on a 3440 × 1440 ultrawide one.

In a window, `square` is 160 × 144 per step of `wndw size` and `wide` is 256 × 144 — `4x` is 640 × 576 or 1024 × 576. The window holds its picture exactly, with no bars, and is stepped down to the largest size that fits the display.

At every choice each Game Boy pixel is drawn as a solid block, with no smoothing.

### The two-player picture

Two-player play is drawn into a wider picture, 256 × 144, with the opponent's field beside the player's ([`multiplayer.md`](multiplayer.md)). That is 16:9 with square pixels, so `aspect` has nothing to choose there and every pixel is square. A window is 256 × 144 per step of `wndw size`, the size a `wide` window already has: a player at `wide` sees the window stay as it is when two-player play starts, and a player at `square` sees it widen. Fullscreen, `fit` fills a 16:9 screen exactly and `integer` draws the largest whole multiple, 1792 × 1008 on a 1920 × 1080 screen.

## Design decisions

### Fullscreen chooses its scaling; a window does not

A window's size is chosen in whole steps (`1x` to `8x`) and the window is sized to its picture, so it is filled exactly and has no scaling to choose. Fullscreen is the case where the display dictates the size, so it is the case that needs a choice of fill.

### Fit by default

`fit` is on by default, the one display option that is: a player who never opens the Display screen gets the largest picture their screen allows, at the handheld's own shape. It changes only how large the unchanged picture is drawn. A player upgrading from an earlier version gets `fit` and `square` too, because a settings document written before the choice existed says nothing about it.

### Square and wide, and no stretch

The aspect is two fixed shapes rather than a stretch to whatever the screen is. `square` is the handheld's pixel. `wide` is the pixel that makes the picture 16:9 — the shape most screens are — so it fills those exactly and keeps one fixed shape everywhere else, with bars on the short axis. A stretch that changes the picture's shape to match each screen is not offered.

`wide` reaches a window too: the window takes the wide picture's shape. It was offered fullscreen only at first, and a wide window was tried and kept.

### A row that cannot mean anything is dimmed and locked

Three rows lock while they mean nothing, and a locked row is drawn dimmed, with no arrows, and does not respond:

| Row | Locked | Because |
|---|---|---|
| `wndw size` | fullscreen | there is no window to size |
| `scaling` | in a window | a window is sized to its picture |
| `aspect` | fullscreen at `integer` | whole multiples draw square pixels |
| `aspect` | over a two-player pause | the two-player picture is 16:9 with square pixels |
| `fullscreen` | where the window is the screen (Android) | there is nothing else to be; the row reads `on` |
| `wndw size` | where the window is the screen | there is no window to size |

A locked row keeps its value and unlocks at it: leaving fullscreen brings the window back at its size, and returning to `fit`, or to one-player play, brings a wide aspect back. In a window the scaling is locked, so it never locks the aspect — a window can be wide while the dimmed scaling reads `integer`.

On Android the window is the screen. Every display law reads the picture as fullscreen there whatever the stored setting says, so the picture fills the screen at the player's scaling — `fit` by default — and the Fullscreen row reads `on`, locked, with the Window Size row locked beside it; the Scaling and Aspect rows are live and lock as they do fullscreen. The setting itself is not written: the laws read the fact of the platform, not the byte, so a settings document carried between a phone and a desktop means the same on both.

Two other ways of keeping `integer` and `wide` apart were rejected. Leaving every row editable and letting an inert combination simply draw square left two settings that disagreed on screen. Having each choice move the other — `integer` setting the aspect to `square`, `wide` setting the scaling to `fit` — was built and tried, and felt like something was wrong.

### The words

The rows read `scaling` and `aspect`, and their values `fit`, `integer`, `square` and `wide`. They are longer than the three cells a standard settings row gives its value, so both rows take the rotation editor's selector shape: the label from column 3, the left arrow on column 10, the value from column 11 with up to eight cells, and the right arrow on column 19, the same column as every other row's right arrow.

The window-size row reads `wndw size`. `window size` is eleven cells, one more than a standard row's label holds before its left arrow; `wndw size` keeps the word recognizable and the arrows in line. `win size` was not taken because in a game "win" reads as winning.

### Applied when it changes

The choice reaches the renderer and the window when it changes, through the same path as the fullscreen setting itself: at launch, so the first frame is already drawn the way the settings ask and a wide window opens wide; on every change made in the game, the Display screen's rows and the fullscreen shortcut alike; when fullscreen is entered or left outside the game, as the game adopts the window's report; and when the picture changes, as two-player play starts and ends.

## Implementation details

| Piece | Where |
|---|---|
| The settings | `src/state/settings.h` — `FullscreenScaling`, `FullscreenAspect`, `fullscreenScalingOf`, `fullscreenAspectOf`, `Settings::scaling` and `Settings::aspect` (the settings document's eleventh and twelfth bytes), `fullscreenInForce`, and the three locks `windowScaleLocked`, `scalingLocked`, `aspectLocked`, each taking whether the window is the screen as a defaulted last parameter |
| The platform's fact | `src/state/platform.h` — `kWindowIsTheScreen`, true on Android and false on the desktop |
| The fill and the window's picture | `src/render/display_fill.h` — `DisplayFill`, `kWidePixelAspect` (8:5), `drawsWide`, `displayFillFor`, `windowPictureFor`, each taking the picture that is up |
| The two pictures | `src/systems/picture.{h,cpp}` — which is up; `src/render/picture.{h,cpp}` — their sizes, and where a screen sits in the wider one |
| The rows | `src/state/display_settings_state.h` — `DisplaySettingsRow::SCALING`, `ASPECT`; `src/systems/display_settings_screen.cpp` — what Left and Right do on them, and the locks |
| The wide and dimmed rows | `src/systems/settings_screen.h` — `kWideOptionLeftArrowCol`, `kWideOptionValueCol`, `kWideOptionValueWidth`, `kWideOptionLabelWidth`; `src/render/components/cell_grid.h` — `wideOptionRowLayout`, the layout the shared `Selector` (`src/render/components/selector.h`) draws a wide row with, locked rows dimmed |
| The screen | `src/render/screens/display_settings/` — the four rows, their lines, their words and their dimmed forms |
| The host | `src/main.cpp` — the fill in the startup configuration, `applySettings` at launch, on every change, and in the adoption of a fullscreen change made outside the game; `applyWindow` and then `applyFill` when the picture changes |

Adding it grew the settings document from ten bytes to twelve, at **schema version 9**, with a registered `8 → 9` migration that appends `fit` and `square`. A version 8 document migrates on the way in rather than being read short.

The engine-side detail is in [`../engine/settings.md`](../engine/settings.md#applying-a-change).

## Open questions / future work

- None.
