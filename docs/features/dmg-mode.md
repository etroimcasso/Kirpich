# DMG mode

**Date:** 2026-12-12 **Status:** Partially implemented — the look, its screen, its contrast and the palette lock are in; the ideas under More of the handheld's feel are not yet

## Concept

The original Game Boy's screen had a character of its own: the panel was green, so every picture came out in four shades of green; the liquid crystal was slow, so anything that moved left a fading trail behind it; the pixels were separate dots with visible gaps between them; and a wheel on the side set the contrast. DMG mode draws all of it over the port's picture — every screen, every menu and every round — as the handheld would have shown it.

It is off by default. Its three parts can be switched on their own, so the look can be compared part by part against the plain picture, and its contrast set like the handheld's wheel.

## What the player gets

| Part | What it draws |
|---|---|
| tint | every color mapped onto the handheld's four greens by brightness |
| ghost | each frame blended with the ones before it, so a falling piece or a moving cursor trails |
| grid | the gaps between the Game Boy's pixels darkened, the dot matrix of the panel |
| contrast | 0 to 10 from 5: below 5 the picture washes out toward its lightest tone, above 5 it darkens toward its darkest |

**ENABLED** chooses what is drawn: **OFF**, the picture the port has always drawn; **ALL**, every part; **CUSTOM**, the parts the player has switched on. The contrast applies at **ALL** and **CUSTOM** alike.

While the tint is drawn the game is drawn in the handheld's green, whatever palette the player chose; the choice is kept and comes back when the tint is off. With the tint off, the rest of the look applies to the picture in the player's palette.

The grid is drawn per Game Boy pixel, so it scales with the picture: in a 4x window each pixel is four
screen pixels across and its edges are darkened; in a 1x window there is nothing inside a pixel to
darken and the grid does not show — which is also true of a handheld held at arm's length.

The trail decays in game time, at the same rate on every display.

## The screen

The look is set on a screen of its own below the Display screen, in the shape of the palette editor: a few text options above a preview. The Display screen has a down arrow at its foot to say there is another page, and Down from its last row opens the DMG screen. Up on its first row, or B, returns to the Display screen with the cursor on **ASPECT**, the row it was opened from.

The screen reads **DMG MODE** at the top, then five rows:

| Row | Reads |
|---|---|
| **ENABLED** | **OFF**, **ALL** or **CUSTOM** |
| **TINT**, **GHOST**, **GRID** | **ON** or **OFF** — every part on at **ALL**, the player's own parts otherwise |
| **CONTRAST** | its number, **0** to **10** |

Each row has an arrow on the side its value can still move to. Turning a part off or on selects **CUSTOM**, keeping the other parts as they read — or **ALL**, when that leaves every part on. **CUSTOM** is offered on **ENABLED** only while the player's parts differ from all on: at **ALL**, turning **GRID** off says **CUSTOM**; stepping **ENABLED** back to **ALL** keeps that choice, so **CUSTOM** is there to step to; turning **GRID** back on at **CUSTOM** says **ALL**, and **CUSTOM** is gone. The contrast never changes **ENABLED**. While **ENABLED** is **OFF**, the part rows and **CONTRAST** are dimmed and take no change, keeping the values they hold.

Below the rows, between the playfield's brick walls, is the preview: the seven pieces, and the square piece sliding back and forth along the bottom so the ghosting has something moving to trail behind. While the look is on it is drawn over the preview and only there — the rows above it are read plain, so they stay legible whatever the look does. While it is off the preview is the plain picture. A change shows on the preview at once, and on every other screen and in play as soon as the player leaves.

While the look is on, the settings screen reads **(DMG MODE)**, dimmed, under its **DISPLAY** row. While the tint is drawn, its **PALETTE** row is dimmed and opens nothing, and **(DMG TINT)** stands under it where **(ROTATING)** otherwise would.

## Design decisions

### Parts, so it can be compared part by part

The look was asked for as something to A/B: each effect on its own against the plain picture, and together. So it has three parts that switch on their own, and the comparison is made by flipping them, with no second build or variant.

### ENABLED: off, all or custom

The first form was a master switch, **ALL** on or off, over three part switches that kept their values while it was off. It was replaced by one selection — **OFF**, **ALL**, **CUSTOM** — in the usual preset shape: **ALL** draws every part, and changing a part makes the selection **CUSTOM**. Then **CUSTOM** was made to appear only when it means something: while the player's parts are all on, they are **ALL**, so **CUSTOM** is not offered, and setting every part back on returns to **ALL**. The player's parts are kept while the selection is **OFF** or **ALL**, so stepping back to **CUSTOM** brings them back.

While **ENABLED** is **OFF** the part rows and **CONTRAST** are dimmed and locked — a row that cannot mean anything is dimmed, as on the Display screen.

### Off by default

A player gets the picture the port has always drawn until they ask for the handheld's. A player upgrading from an earlier version gets the same: a settings document written before the look existed says nothing about it.

### The tint is the handheld's green, from the one place it lives

The green is the color catalog's own "green of the original handheld's screen" — the second of the eighty ramps the Palette screen offers — read from the catalog rather than copied into the shader, so the shader and the Palette screen can never disagree on what the handheld's green is.

The colors are walked by brightness, piecewise-linearly through the four greens, rather than snapped to
the nearest of the four. A ghosted frame carries brightnesses between the four shades, and a snap would
make a trail step through bands rather than fade.

### The tint holds the palette

While the tint is drawn, the game draws in that same green whatever the player chose — a round's palette rotation included — so the tint maps a palette whose four shades are the handheld's own. The first form locked the Palette screen's selector to **DMG** with the choice kept underneath; the settings screen's **PALETTE** row is now disabled instead, with **(DMG TINT)** where **(ROTATING)** would stand. The row is the lock a player meets, and the Palette screen keeps its own lock as a guard.

### The contrast wheel

The handheld's wheel moved the LCD's bias: turned down the picture washed out, turned up it darkened until the light shades went murky. The contrast does the same, toward the lightest and darkest greens while the tint is on and toward white and black while it is off. It steps 0 to 10 from 5, the picture as the rest of the look draws it. It is a dial rather than a part, so it is no part of the choice between **ALL** and **CUSTOM**.

### One stage, in the panel's own order

The whole look is one post-process stage. The ghosting is computed first and is what the stage keeps from one tick to the next; the tint, the contrast and the grid are drawn over it and never kept. Kept the other way, a trail would be tinted again on every tick and the grid would smear into it. Separate stages chained were rejected: they cost a pass and a kept image each for the same picture.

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

The look was asked for on the Display screen, shaped like the palette editor — options above a preview — with a down arrow on the Display screen saying there is another page. So the Display screen keeps its four rows and gains the arrow, and the look has a screen of its own below it, rather than a fifth row with nowhere to show a preview.

### The preview carries the look; the rows do not

On the DMG screen the look is confined to the preview, drawn into the region between the walls below the rows, and the frame's own look is left off while that screen is up. Drawing the frame's look over the whole screen as well would have tinted and ghosted the very rows the player is reading, and drawn the preview twice. The region's effect is the same value the frame carries everywhere else, so what the preview shows is exactly what the game will look like.

### Something moving in the preview

The ghosting shows only on something that moves, so the preview carries a piece sliding along its bottom edge — the square, which reads as a block — one pixel a tick, turning at either end. It moves whether or not anything is pressed. It now and then jumps on a display whose refresh is not the tick rate; that is the engine's to settle (below).

### Applied when it changes

The renderer's grid setting reaches it when the settings change — at launch, and on every change —
never per frame. The effect itself is part of what each frame declares, the way the ghost piece is, so
there is nothing in the renderer to keep in step with it.

## Implementation details

| Piece | Where |
|---|---|
| The settings | `src/state/settings.h` — `DmgEnabled`, `DmgParts`, `DmgMode { enabled, custom, contrast }` and `Settings::dmg`, the settings document's thirteenth to seventeenth bytes; `dmgPartsSelected`, `dmgPartsDrawn`, `dmgCustomOffered`, `dmgPartsLocked`, `paletteLocked`, `clampDmgContrast` |
| The stage | `src/shaders/dmg_mode.frag.hlsl` — the ghosting kept as the stage's history, the tint, the contrast and the grid drawn over it |
| The effect and the grid | `src/render/dmg_mode.h` / `.cpp` — `registerDmgModeStage`, `dmgModeEffect`, `dmgContrastShift`, `evaluationGridFor`, `dmgGridShown`, `kDmgGreenRamp`, and the strengths `kDmgGhostPersistence` (0.8), `kDmgGridStrength` (0.35) and `kDmgContrastReach` (0.6) |
| The palette lock | `paletteIndexOf` (`src/state/settings.cpp`) and `framePaletteIndex` (`src/systems/frame_palette.cpp`) draw in `kDmgGreenRampIndex` (`src/render/palettes.h`) while locked; the settings screen's palette row (`src/systems/settings_screen.cpp`) and the Palette screen's selector (`src/systems/palette_settings_screen.cpp`, `src/render/screens/palette_settings/`) lock with it |
| The host | `src/main.cpp` — the stage registered after the art upload, every frame submitted through one closure that appends the effect while the look is on and the DMG screen is not up, the grid in the startup configuration and in `applySettings`, the DMG screen's handler installed and its frame drawn, and the settings screen's notes and locked label appended |
| The screen | `src/render/screens/dmg_screen/` — its state (`DmgScreenState`: the row and the sliding piece's offset and direction), its logic (`openDmgScreen`, `dmgScreen`, `installDmgScreen`), its layout, `SelectorRow`, `PreviewLook` and `DmgScreen`; `GameState::DMG_SCREEN` (`0x61`) |
| The sliding piece | `src/render/components/sliding_piece.h` / `.cpp` — `SlidingPiece`, one piece at an offset along a track |
| The Display screen's Down and arrow | `src/systems/display_settings_screen.cpp` (Down from `aspect` opens the DMG screen; `openDisplaySettings` takes the row to open on) and `src/render/screens/display_settings/screen.cpp` |
| The notes | `src/render/components/dmg_note.h` and `dmg_tint_note.h`, placed by `settingsDmgNote`, `settingsDmgTintNote` and `settingsLockedPaletteLabel` in `src/render/settings_overlay.h` |
| The build | `src/CMakeLists.txt` — `retropp_autocompile_shaders(kirpich-lib)`, which compiles the stage into the binary |

Adding it grew the settings document from twelve bytes to seventeen, at **schema version 10**, with a registered `9 → 10` migration that appends the look **OFF**, its three parts on and the contrast at 5. A version 9 document migrates on the way in rather than being read short.

The engine-side detail — the shader's parameters, the effect, the contrast, the evaluation grid, the palette lock, the build scan, the screen's picture and the preview's region — is in [`../engine/dmg-mode.md`](../engine/dmg-mode.md).

## Open questions / future work

The trail's and the grid's strengths are 0.8 and 0.35, judged by eye. The trail started at 0.6, which faded within about three ticks and read as a single frame of ghosting; at 0.8 a frame's share falls 80%, 64%, 51%, 41% and 33% over the five ticks after it and is near gone after about ten - the original panel's lag, just slow enough to be on the edge of getting in the way. The contrast wheel's reach, 0.6 at either end, is a starting value still to be judged.

Two things are the engine's to settle: the sliding piece, and any moving thing under the look, jumps now and then on a display whose refresh is not the tick rate, because on a frame that runs no tick the piece is drawn further along while its trail stays where the last tick left it; and the ghosting keeps one image, so its fade is always one curve set by one strength, where the frames themselves would let it take the panel's own shape.

### More of the handheld's feel

Ideas for bringing the look closer to the original, none of them started. The first four are the screen's and need nothing but the stage itself; the fifth is recorded to be thorough, because it would mean reorganizing how DMG mode works.

1. **The grid the right way round.** On the handheld the gaps between pixels show the panel's light backing, so a dark area reads as dark squares with light lines between them and a light area shows almost no grid. The look's grid darkens every gap instead. Lightening the gap by how dark its pixel is would put it the right way round.
2. **The pixel shadow.** The original's pixels sit above a reflective backing and cast a faint shadow about a pixel down and to the right. Drawing the picture again under itself, offset and faint, gives it.
3. **Uneven fading.** The liquid crystal darkens quickly and lightens slowly, so a dark trail lingers while new dark pixels snap in. The stage can tell a pixel brightening from one darkening and keep a different share of the last tick for each, which reshapes the ghosting without the deeper history asked of the engine.
4. **No backlight.** The original was lit by the room: the screen is a little brighter and flatter toward one corner and dimmer toward the other, with a faint grain from the backing. A very subtle gradient and a fixed grain would come close.
5. **The speaker.** The handheld's small mono speaker sounds thin and boxy, with the lows cut and the highs softened. It is the sound side of the feel, and the sound comes through the engine, so it would be a request there.

Doing 5 would mean reorganizing DMG mode: making it an enhancement, and holding the palette settings to the handheld's green the way the tint already holds the settings screen's palette row. That is not a large change.

The Game Boy's printed screen surround, with its "DOT MATRIX WITH STEREO SOUND" lettering, is Nintendo's trade dress; a plain border of the port's own design is as far as the look would go there.
