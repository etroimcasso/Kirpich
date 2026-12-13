# DMG mode

**Date:** 2026-12-12
**Status:** Complete

## Concept

The original Game Boy's screen had a character of its own, and three things made it: the panel was
green, so every picture came out in four shades of green; the liquid crystal was slow, so anything that
moved left a fading trail behind it; and the pixels were separate dots with visible gaps between them.
DMG mode draws all three over the port's picture — every screen, every menu and every round — as the
handheld would have shown it.

It is a mode the player turns on, off by default, and each of its three parts can be switched on its
own, so the look can be compared part by part against the plain picture.

## What the player gets

| Part | What it draws |
|---|---|
| tint | every color mapped onto the handheld's four greens by brightness, whatever palette the game is drawn in |
| ghost | each frame blended with the one before it, so a falling piece or a moving cursor trails |
| grid | the gaps between the Game Boy's pixels darkened, the dot matrix of the panel |

The mode's own switch governs all three: off, the picture is the one the port has always drawn,
whatever the parts say; on, each part that is on is drawn. With the mode on and the tint off, the
ghosting and the grid apply to the picture in the palette the player chose.

The grid is drawn per Game Boy pixel, so it scales with the picture: in a 4x window each pixel is four
screen pixels across and its edges are darkened; in a 1x window there is nothing inside a pixel to
darken and the grid does not show — which is also true of a handheld held at arm's length.

The trail decays in game time, at the same rate on every display.

## The screen

The switches live on a screen of their own below the Display screen, in the shape of the palette
editor: a few text options above a preview. The Display screen has a down arrow at its foot to say
there is another page, and Down from its last row opens the DMG screen. Up on its first row, or B,
returns to the Display screen with the cursor on `aspect`, the row it was opened from.

The screen reads **DMG MODE** at the top, then four rows — **ALL**, **TINT**, **GHOST** and **GRID** —
each reading **ON** or **OFF**, with an arrow on the side the value can move to. Left turns a row off and
Right turns it on. While **ALL** is off the three part rows are dimmed and take no change, keeping the
values they hold.

Below the rows, between the playfield's brick walls, is the preview: the seven pieces, and the square
piece sliding back and forth along the bottom so the ghosting has something moving to trail behind.
While the mode is on, the look is drawn over the preview and only there — the rows above it are read
plain, so the switches stay legible whatever the look does. While the mode is off the preview is the
plain picture. Flipping a part shows its effect on the preview at once, and on every other screen and in
play as soon as the player leaves.

While the mode is on, the settings screen reads **(DMG MODE)**, dimmed, under its **DISPLAY** row, the
way it reads **(ROTATING)** under **PALETTE** while a rotation is on. Both can show at once.

## Design decisions

### A mode with parts, so it can be compared part by part

The look was asked for as something to A/B: each effect on its own against the plain picture, and
together. So it is four switches rather than one — the mode, and its tint, ghost and grid — and the
comparison is made by flipping them, with no second build or variant.

### `All` is the master switch

`All` turns the mode on and off as a whole; the three parts say which of its effects it draws while it
is on, and keep their values while it is off. The alternative read `All` as a convenience that sets the
three parts at once and reads on only while all three are. It was not taken: it stores one fewer
setting but makes the mode's own state a derivation of three others, and "DMG mode" is a mode one is
in. On the screen, the three part rows are dimmed and locked while `All` is off — a row that cannot mean
anything is dimmed, as on the Display screen.

### Off by default, every part on

A player gets the picture the port has always drawn until they ask for the handheld's. Turning the mode
on gives the whole look at once, because every part starts on. A player upgrading from an earlier
version gets the same: a settings document written before the mode existed says nothing about it.

### The tint is the handheld's green, from the one place it lives

With the tint on the picture is green whatever palette the game is drawn through; off, the game keeps
the palette it was drawn in and the other two parts apply to that. The green is the color catalog's own
"green of the original handheld's screen" — the second of the eighty ramps the Palette screen offers —
read from the catalog rather than copied into the shader, so the shader and the Palette screen can
never disagree on what the handheld's green is.

The colors are walked by brightness, piecewise-linearly through the four greens, rather than snapped to
the nearest of the four. A ghosted frame carries brightnesses between the four shades, and a snap would
make a trail step through bands rather than fade.

### One stage, in the panel's own order

All three parts are one post-process stage. The ghosting is computed first and is what the stage keeps
from one tick to the next; the tint and the grid are drawn over it and never kept. Kept the other way, a
trail would be tinted again on every tick and the grid would smear into it. Three separate stages
chained were rejected: they cost three passes and three kept images for the same picture.

### The grid needs the renderer's output grid, and that has a cost

The renderer normally evaluates its effects once per Game Boy pixel, which is what keeps edges crisp —
and which leaves a stage no way to know where inside a pixel it is. While the grid is shown, the
renderer evaluates per screen pixel instead, so the grid can be drawn. That setting is renderer-wide:
while it is on, the ghost piece's shadow and the color swatches on the palette screens resolve their
edges per screen pixel too. At integer scaling they land on the same pixels either way; at a fractional
fit an edge can come out softer. The cost is accepted and holds only while the grid is shown.

The grid is drawn by the stage itself, per Game Boy pixel. A separate grid drawn after the picture is
scaled to the screen was considered and is not needed.

### A screen below the Display screen, not a fifth row

The look was asked for on the Display screen, shaped like the palette editor — options above a preview
— with a down arrow on the Display screen saying there is another page. So the Display screen keeps its
four rows and gains the arrow, and the mode has a screen of its own below it, rather than a fifth row
with nowhere to show a preview.

### The preview carries the look; the rows do not

On the DMG screen the look is confined to the preview, drawn into the region between the walls below
the rows, and the frame's own look is left off while that screen is up. Drawing the frame's look over
the whole screen as well would have tinted and ghosted the very rows the player is reading, and drawn
the preview twice. The region's effect is the same value the frame carries everywhere else, so what the
preview shows is exactly what the game will look like.

### Something moving in the preview

The ghosting shows only on something that moves, so the preview carries a piece sliding along its
bottom edge — the square, which reads as a block — one pixel a tick, turning at either end. It moves
whether or not anything is pressed.

### Applied when it changes

The renderer's grid setting reaches it when the settings change — at launch, and on every change —
never per frame. The effect itself is part of what each frame declares, the way the ghost piece is, so
there is nothing in the renderer to keep in step with it.

## Implementation details

| Piece | Where |
|---|---|
| The switches | `src/state/settings.h` — `DmgMode { on, tint, ghost, grid }` and `Settings::dmg`, the settings document's thirteenth to sixteenth bytes |
| The stage | `src/shaders/dmg_mode.frag.hlsl` — the ghosting kept as the stage's history, the tint and the grid drawn over it |
| The effect and the grid | `src/render/dmg_mode.h` / `.cpp` — `registerDmgModeStage`, `dmgModeEffect`, `evaluationGridFor`, `dmgGridShown`, `kDmgGreenRamp`, and the two strengths `kDmgGhostPersistence` (0.8) and `kDmgGridStrength` (0.35) |
| The host | `src/main.cpp` — the stage registered after the art upload, every frame submitted through one closure that appends the effect while the mode is on and the DMG screen is not up, the grid in the startup configuration and in `applySettings`, the DMG screen's handler installed and its frame drawn, and the note appended on the settings screen |
| The lock | `src/state/settings.h` — `dmgPartsLocked`, true while the mode is off |
| The screen | `src/render/screens/dmg_screen/` — its state (`DmgScreenState`: the row and the slider's offset and direction), its logic (`openDmgScreen`, `dmgScreen`, `installDmgScreen`), its layout, `SwitchRow`, `PreviewLook` and `DmgScreen`; `GameState::DMG_SCREEN` (`0x61`) |
| The slider | `src/render/components/slider.h` / `.cpp` — `Slider`, one piece at an offset along a track |
| The Display screen's Down and arrow | `src/systems/display_settings_screen.cpp` (Down from `aspect` opens the DMG screen; `openDisplaySettings` takes the row to open on) and `src/render/screens/display_settings/screen.cpp` |
| The note | `src/render/components/dmg_note.h`, placed by `settingsDmgNote` in `src/render/settings_overlay.h` on the line under the display row |
| The build | `src/CMakeLists.txt` — `retropp_autocompile_shaders(kirpich-lib)`, which compiles the stage into the binary |

Adding it grew the settings document from twelve bytes to sixteen, at **schema version 10**, with a
registered `9 → 10` migration that appends the mode off and its three parts on. A version 9 document
migrates on the way in rather than being read short.

The engine-side detail — the shader's parameters, the effect, the evaluation grid, the build scan, the
screen's picture and the preview's region — is in [`../engine/dmg-mode.md`](../engine/dmg-mode.md).

## Open questions / future work

None. The trail's and the grid's strengths are 0.8 and 0.35, judged by eye. The trail started at 0.6, which faded within about three ticks and read as a single frame of ghosting; at 0.8 a frame's share falls 80%, 64%, 51%, 41% and 33% over the five ticks after it and is near gone after about ten - the original panel's lag, just slow enough to be on the edge of getting in the way.
