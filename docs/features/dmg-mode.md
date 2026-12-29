# DMG mode

**Date:** 2026-12-13 **Status:** Complete

## Concept

The original Game Boy's screen had a character of its own: the panel was green, so every picture came out in four shades of green; the liquid crystal was slow, darkening quickly and lightening slowly, so anything that moved left a fading trail behind it; the pixels were separate dots with the panel's light backing showing between them, and each cast a faint shadow onto that backing; the panel had no light of its own, so it took the room's light unevenly; and a wheel on the side set the contrast. DMG mode draws all of it over the port's picture — every screen, every menu and every round — as the handheld would have shown it.

It is off by default. Its five parts can be switched on their own, so the look can be compared part by part against the plain picture, and its contrast set like the handheld's wheel.

## What the player gets

| Part | What it draws |
|---|---|
| tint | every color mapped onto the handheld's four greens by brightness |
| ghost | each frame blended with the ones before it, so a falling piece or a moving cursor trails — darkening quickly and lightening slowly, so new dark pixels snap in while a dark trail lingers |
| grid | the gaps between the Game Boy's pixels lightened to the panel's backing where the pixel is dark, so dark areas show light lines and light areas almost none |
| shadow | each pixel's faint shadow, a pixel down and to the right |
| texture | the room's light on a panel with no backlight: a little brighter and flatter toward the top-left, dimmer toward the bottom-right, with a faint fixed grain from the backing |
| contrast | 0 to 10 from 5: below 5 the picture washes out toward its lightest tone, above 5 it darkens toward its darkest |

**ENABLED** chooses what is drawn: **OFF**, the picture the port has always drawn; **ALL**, every part; **CUSTOM**, the parts the player has switched on. The contrast applies at **ALL** and **CUSTOM** alike.

While the tint is drawn the game is drawn in the handheld's green, whatever palette the player chose; the choice is kept and comes back when the tint is off. With the tint off, the rest of the look applies to the picture in the player's palette.

The grid is drawn per Game Boy pixel, so it scales with the picture: in a 4x window each pixel is four screen pixels across and the gaps at its edges are lightened; in a 1x window there is nothing inside a pixel to lighten and the grid does not show — which is also true of a handheld held at arm's length. The texture's grain is as fine as the picture on the screen: one grain value per screen pixel in a 4x window.

The trail decays in game time, at the same rate on every display.

## The screen

The look is set on a screen of its own below the Display screen, in the shape of the palette editor: a few text options above a preview. The Display screen has a down arrow at its foot to say there is another page, and Down from its last row opens the DMG screen. Up on its first row, or B, returns to the Display screen with the cursor on **ASPECT**, the row it was opened from.

The screen reads **DMG MODE** at the top, then seven rows directly under it:

| Row | Reads |
|---|---|
| **ENABLED** | **OFF**, **ALL** or **CUSTOM** |
| **TINT**, **GHOST**, **GRID**, **SHADOW**, **TEXTURE** | **ON** or **OFF** — every part on at **ALL**, the player's own parts otherwise |
| **CONTRAST** | its number, **0** to **10** |

Each row has an arrow on the side its value can still move to. Turning a part off or on selects **CUSTOM**, keeping the other parts as they read — or **ALL**, when that leaves every part on. **CUSTOM** is offered on **ENABLED** only while the player's parts differ from all on: at **ALL**, turning **GRID** off says **CUSTOM**; stepping **ENABLED** back to **ALL** keeps that choice, so **CUSTOM** is there to step to; turning **GRID** back on at **CUSTOM** says **ALL**, and **CUSTOM** is gone. The contrast never changes **ENABLED**. While **ENABLED** is **OFF**, the part rows and **CONTRAST** are dimmed and take no change, keeping the values they hold.

Below the rows, between the playfield's brick walls, are the seven pieces and the square piece sliding back and forth along the bottom, so the ghosting has something moving to trail behind. While the look is on it is drawn over the whole screen — the rows, the walls and the pieces — exactly as it is drawn on every other screen, so a change shows at once on everything the player is looking at.

While the look is on, the settings screen reads **(DMG MODE)**, dimmed, under its **DISPLAY** row. While the tint is drawn, its **PALETTE** row is dimmed and opens nothing, and **(DMG TINT)** stands under it where **(ROTATING)** otherwise would.

## Design decisions

### Parts, so it can be compared part by part

The look was asked for as something to A/B: each effect on its own against the plain picture, and together. So it has parts that switch on their own, and the comparison is made by flipping them, with no second build or variant. It began with three — the tint, the ghosting and the grid — and grew to five as the rest of the handheld's feel was added.

### ENABLED: off, all or custom

The first form was a master switch, **ALL** on or off, over the part switches, which kept their values while it was off. It was replaced by one selection — **OFF**, **ALL**, **CUSTOM** — in the usual preset shape: **ALL** draws every part, and changing a part makes the selection **CUSTOM**. Then **CUSTOM** was made to appear only when it means something: while the player's parts are all on, they are **ALL**, so **CUSTOM** is not offered, and setting every part back on returns to **ALL**. The player's parts are kept while the selection is **OFF** or **ALL**, so stepping back to **CUSTOM** brings them back.

While **ENABLED** is **OFF** the part rows and **CONTRAST** are dimmed and locked — a row that cannot mean anything is dimmed, as on the Display screen.

### Off by default

A player gets the picture the port has always drawn until they ask for the handheld's. A player upgrading from an earlier version gets the same: a settings document written before the look existed says nothing about it. A document written before the shadow and the texture existed brings them in on, so turning the look on still gives the whole look.

### The tint is the handheld's green, from the one place it lives

The green is the color catalog's own "green of the original handheld's screen" — the second of the eighty ramps the Palette screen offers — read from the catalog rather than copied into the shader, so the shader and the Palette screen can never disagree on what the handheld's green is.

The colors are walked by brightness, piecewise-linearly through the four greens, rather than snapped to the nearest of the four. A ghosted frame carries brightnesses between the four shades, and a snap would make a trail step through bands rather than fade.

### The tint holds the palette

While the tint is drawn, the game draws in that same green whatever the player chose — a round's palette rotation included — so the tint maps a palette whose four shades are the handheld's own. The first form locked the Palette screen's selector to **DMG** with the choice kept underneath; the settings screen's **PALETTE** row is disabled instead, with **(DMG TINT)** where **(ROTATING)** would stand. The row is the lock a player meets, and the Palette screen keeps its own lock as a guard.

### The contrast wheel

The handheld's wheel moved the LCD's bias: turned down the picture washed out, turned up it darkened until the light shades went murky. The contrast does the same, toward the lightest and darkest greens while the tint is on and toward white and black while it is off. It steps 0 to 10 from 5, the picture as the rest of the look draws it. It is a dial rather than a part, so it is no part of the choice between **ALL** and **CUSTOM**.

### The crystal darkens quickly and lightens slowly

The ghosting keeps two shares of the panel's last picture and chooses between them per pixel: much of it where a pixel is getting lighter, little where it is getting darker. A piece's new dark pixels snap in and the dark it leaves behind fades out, which is how the handheld's trails look. Each share is kept per tick of game time, so a trail fades at the same rate on every display. This reshapes the fade; it does not lengthen what the stage can remember, which is one image. A fade that holds and then falls needs the frames themselves, which is the engine's to provide (below).

### The grid shows the backing

On the handheld the gaps between pixels are where the light backing shows through, so a dark area reads as dark squares with light lines between them and a light area shows almost no grid. The grid lightens each gap toward the lightest tone by how dark its pixel is. The tone is the same lightest tone the contrast wheel moves toward — the handheld's lightest green while the tint is on, white while it is off — so the grid and the wheel agree on what the backing is.

### The shadow is a part of its own

The original's pixels sit above a reflective backing and each casts a faint shadow about a pixel down and to the right. The shadow first came in as part of the grid, both being the dot matrix's geometry; it was then made a part of its own, so it can be judged apart from the grid, because it is each pixel's shadow and has nothing to do with the gaps. Its row was first labeled **GRD SHDW** and then **SHADOW**, since it is the pixel's shadow and not the grid's. The shadow is read from the panel's lagging state, so a moving piece's shadow trails with it, and the top row and the left column, which have no pixel above and to the left inside the picture, are left alone rather than darkened by a blank neighbor.

### The texture is a part of its own

The original had no backlight and was lit by the room: a little brighter and flatter toward one corner, dimmer toward the other, with a faint grain from the backing. It is a look of its own that a player may not want, so it was asked for as a part with its own switch rather than folded into another. It was named the light, then **TEXTURE**. The lit corner is the top-left.

The grain is fixed — the backing does not move — and is the same on every platform. It was tried at several sizes and strengths. One grain value per Game Boy pixel read as a texture laid over the picture; one per screen pixel was finer; a strong grain at that size looked like noise, and grain a quarter of a Game Boy pixel across looked worse. It is one value per screen pixel, faint.

### One stage, in the panel's own order

The whole look is one post-process stage. The ghosting is computed first and is what the stage keeps from one tick to the next; the shadow, the tint, the contrast, the grid and the texture are drawn over it and never kept. Kept the other way, a trail would be tinted again on every tick and the grid would smear into it. Separate stages chained were rejected: they cost a pass and a kept image each for the same picture.

### The grid and the texture need the renderer's output grid, and that has a cost

The renderer normally evaluates its effects once per Game Boy pixel, which is what keeps edges crisp — and which leaves a stage no way to know where inside a pixel it is. While the grid or the texture is drawn, the renderer evaluates per screen pixel instead, so the grid's gaps and the texture's grain can be drawn. That setting is renderer-wide: while it is on, the ghost piece's shadow and the color swatches on the palette screens resolve their edges per screen pixel too. At integer scaling they land on the same pixels either way; at a fractional fit an edge can come out softer. The cost is accepted and holds only while the grid or the texture is drawn.

The grid is drawn by the stage itself, per Game Boy pixel. A separate grid drawn after the picture is scaled to the screen was considered and is not needed.

### A screen below the Display screen, not a fifth row

The look was asked for on the Display screen, shaped like the palette editor — options above a preview — with a down arrow on the Display screen saying there is another page. So the Display screen keeps its four rows and gains the arrow, and the look has a screen of its own below it, rather than a fifth row with nowhere to show a preview.

### Seven rows, and the pieces stay where they are

With five parts the screen has seven rows. They start directly under the heading so the seventh still clears the pieces. The seven pieces are one component drawn at the same place on every screen that shows them, so they stand where the player last saw them; moving them down on this screen alone was considered and not taken, and moving them on every screen would run the palette screens' level item off the bottom.

### The look over the whole screen

The look was first drawn only over the preview, between the walls below the rows, with the frame's own look left off on this screen, so the rows would read plain while the player set them. It was widened to take the walls in, and then drawn over the whole screen like every other screen, so the player sees the look on everything — the rows included — while setting it. The screen is then one more screen under the frame's look, with nothing of its own to keep in step.

### On Android, the look keeps to the picture

On Android the frame covers the whole screen, so the Game Boy's buttons can sit in the room beside or below the picture ([`android.md`](android.md#the-frame-reaches-the-room-around-the-picture-on-android)). The look stays on the picture there, in one region shaped over it, so the room and the buttons are drawn plain; covering the whole screen was the alternative, and it would also have tinted the buttons. Under that frame the stage's coordinates span the whole screen, so the texture's light, the shadow's first row and column, and the grid's and grain's alignment follow the screen's edges rather than the picture's. On the desktop the frame is the picture and the look is as it is everywhere.

### Something moving in the preview

The ghosting shows only on something that moves, so the screen carries a piece sliding along the bottom of the preview — the square, which reads as a block — one pixel a tick, turning at either end. It moves whether or not anything is pressed. It now and then jumps on a display whose refresh is not the tick rate; that is the engine's to settle (below).

### Applied when it changes

The renderer's grid setting reaches it when the settings change — at launch, and on every change — never per frame. The effect itself is part of what each frame declares, the way the ghost piece is, so there is nothing in the renderer to keep in step with it.

## Implementation details

| Piece | Where |
|---|---|
| The settings | `src/state/settings.h` — `DmgEnabled`, `DmgParts { tint, ghost, grid, shadow, texture }`, `DmgMode { enabled, custom, contrast }` and `Settings::dmg`, the settings document's thirteenth to nineteenth bytes; `dmgPartsSelected`, `dmgPartsDrawn`, `dmgCustomOffered`, `dmgPartsLocked`, `paletteLocked`, `clampDmgContrast` |
| The stage | `src/shaders/dmg_mode.frag.hlsl` — the ghosting kept as the stage's history, with its two shares; the shadow, the tint, the contrast, the grid and the texture drawn over it |
| The effect and the grid | `src/render/dmg_mode.h` / `.cpp` — `registerDmgModeStage`, `dmgModeEffect`, `dmgContrastShift`, `dmgDrawsInsidePixels`, `evaluationGridFor`, `kDmgGreenRamp`, and the strengths `kDmgGhostLightening` (0.8), `kDmgGhostDarkening` (0.3), `kDmgGridStrength` (0.35), `kDmgShadowStrength` (0.25), `kDmgLightFalloff` (0.15), `kDmgLightGrain` (0.15) and `kDmgContrastReach` (0.6) |
| The palette lock | `paletteIndexOf` (`src/state/settings.cpp`) and `framePaletteIndex` (`src/systems/frame_palette.cpp`) draw in `kDmgGreenRampIndex` (`src/render/palettes.h`) while locked; the settings screen's palette row (`src/systems/settings_screen.cpp`) and the Palette screen's selector (`src/systems/palette_settings_screen.cpp`, `src/render/screens/palette_settings/`) lock with it |
| The host | `src/main.cpp` — the stage registered after the art upload, every frame submitted through one closure that appends the effect while the look is on, the grid in the startup configuration and in `applySettings`, the DMG screen's handler installed and its frame drawn, and the settings screen's notes and locked label appended |
| The screen | `src/render/screens/dmg_screen/` — its state (`DmgScreenState`: the row and the sliding piece's offset and direction), its logic (`openDmgScreen`, `dmgScreen`, `installDmgScreen`), its layout, its rows' options (`row_options.h`) and `DmgScreen`, each row the shared selector (`render/components/selector.h`, `systems/selector.h`); `GameState::DMG_SCREEN` (`0x61`) |
| The sliding piece | `src/render/components/sliding_piece.h` / `.cpp` — `SlidingPiece`, one piece at an offset along a track |
| The Display screen's Down and arrow | `src/systems/display_settings_screen.cpp` (Down from `aspect` opens the DMG screen; `openDisplaySettings` takes the row to open on) and `src/render/screens/display_settings/screen.cpp` |
| The notes | `src/render/components/dmg_note.h` and `dmg_tint_note.h`, placed by `SettingsScreen` in `src/render/screens/settings/screen.cpp`, which also draws the locked palette row's label dimmed |
| The build | `src/CMakeLists.txt` — `retropp_autocompile_shaders(kirpich-lib)`, which compiles the stage into the binary |

The look grew the settings document from twelve bytes to nineteen, over two schema versions: **version 10**, with a registered `9 → 10` migration that appends the look **OFF**, its tint, ghost and grid on and the contrast at 5; and **version 11**, with a registered `10 → 11` migration that appends the shadow and the texture on. An older document migrates on the way in rather than being read short.

The engine-side detail — the shader's parameters, the effect, the contrast, the evaluation grid, the palette lock, the build scan and the screen's picture — is in [`../engine/dmg-mode.md`](../engine/dmg-mode.md).

## Open questions / future work

Every strength is judged by eye: the trail's lightening and darkening shares, 0.8 and 0.3; the grid, 0.35; the shadow, 0.25; the texture's falloff, 0.15, and its grain, 0.15; the contrast wheel's reach, 0.6 at either end. The trail started at a single share of 0.6, which faded within about three ticks and read as a single frame of ghosting; at 0.8 the dark a piece leaves behind falls 80%, 64%, 51%, 41% and 33% over the five ticks after it and is near gone after about ten — the original panel's lag, just slow enough to be on the edge of getting in the way.

One thing is the engine's to settle: the ghosting keeps one image, so however its two shares are set its fade is a decay from one remembered frame, where the frames themselves would let it take the panel's own shape.

### More of the handheld's feel

The grid the right way round, the pixel shadow, the uneven fading and the room's light are in. One idea remains, recorded to be thorough:

- **The speaker.** The handheld's small mono speaker sounds thin and boxy, with the lows cut and the highs softened. It is the sound side of the feel, and the sound comes through the engine, so it would be a request there. Doing it would mean reorganizing DMG mode: making it an enhancement, and holding the palette settings to the handheld's green the way the tint already holds the settings screen's palette row. That is not a large change.

The Game Boy's printed screen surround, with its "DOT MATRIX WITH STEREO SOUND" lettering, is Nintendo's trade dress; a plain border of the port's own design is as far as the look would go there.
