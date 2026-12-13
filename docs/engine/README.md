# Engine documentation

Guide for working with Kirpich's C++ surfaces — building it, running it, changing how it
behaves, and building on top of what is already there. Each area has its own page; the
index is below.

These pages describe the surface as it exists: what a type holds, what a function returns,
what it throws, where the backing data lives, and what to edit to change behavior. They are
written for someone modifying or extending Kirpich, not for someone checking it against the
original game — behavioral specifications reverse-derived from the Game Boy version live
separately in [`../contracts/`](../contracts/), and the design rationale behind a given
feature lives in [`../features/`](../features/).

Kirpich is a native reimplementation, not an emulator. It runs as ordinary C++ on top of
the [Polyrhythm](https://github.com/RetroPlusPlus/Polyrhythm) engine, which supplies the
platform layer, run loop, renderer, audio, and the virtual machine that hosts the handful
of routines that need one. Where a page says "the engine", it means Polyrhythm; where it says
"the port" or "Kirpich", it means the code in this repository.

## Pages

| Page | Covers |
|---|---|
| [assets.md](assets.md) | How the game gets its graphics: the required-asset manifest, the presence check, the first-start ROM selection flow, the asset root and the directory a player's files live in — per-user, or portable beside the application — and the packaging gate that keeps ROM-derived bytes out of a distributable. |
| [build.md](build.md) | Targets and how they fit together, the engine submodule, build options, and how to build, run, and test. |
| [core-enums.md](core-enums.md) | The fundamental value types — game state, game type, music type, the serial types, and the piece byte — where they live, which are generated from the disassembly, and how to regenerate and change them. |
| [charmap.md](charmap.md) | The character map — how text becomes named glyphs: the `CharTile` enum, the entry type, the exact-sequence lookup and greedy-longest-match encoder, where the table lives, and how to regenerate it. |
| [sprites.md](sprites.md) | The composed sprites — every multi-tile sprite resolved into a part list, the `SpriteId` identity space, the `PieceKind` enum, where they live, and how to regenerate them. |
| [sprite-scenes.md](sprite-scenes.md) | The sprite objects each scripted scene places on screen — the victory, defeat, dance, and launch scenes, the menu markers, and the falling-piece templates, where they live, and how to regenerate them. |
| [gravity.md](gravity.md) | How fast pieces fall — the per-level drop-interval table, the lookup and its heart-mode shift, the level bounds, where the table lives, and how to regenerate it. |
| [scoring.md](scoring.md) | What points are worth — the line-clear award table and its level multiplier, the soft-drop quirk, the rocket bonus-ending tiers, the level-up rule, where the tables live, and how to regenerate them. |
| [playing-field.md](playing-field.md) | The board's fixed extent (18 × 10) and the wipe schedule that redraws it a row per frame — the geometry constants, the counter→row mapping, where they live, and how to regenerate them. |
| [tile-graphics.md](tile-graphics.md) | The graphics themselves — the extraction table naming which ROM bytes are which asset, the in-app extractor that turns a player's ROM into the PNGs the engine loads, the PNG serialization, and how to regenerate the table. |
| [tilemaps.md](tilemaps.md) | The static screens the game draws — the 22 background tilemap grids (full screens, banners, field overlays, window messages, tower columns, and the congratulations strip), how text rows decode through the character map, where they live, and how to regenerate them. |
| [garbage-init.md](garbage-init.md) | The garbage a Type B game starts under — the fixed demo garbage table and the constants the procedural fill and its start paths use, where they live, and how to regenerate them. |
| [music.md](music.md) | The music data — the `MusicId` identifiers and the addresses that locate the song/channel/section graph, the stereo table, and the note-length tables in the sound driver's ROM image, where they live, and how to regenerate them. |
| [sfx.md](sfx.md) | The sound-effect data — the three effect-ID spaces the game triggers effects by and the register images, ramps, and driver tables the effect routines read, where they live, and how to regenerate them. |
| [demo.md](demo.md) | The attract-mode demo recordings — the two input timelines of held game actions and the shared piece list both demos replay, the action vocabulary they resolve to, where they live, and how to regenerate them. |
| [misc.md](misc.md) | The loose tables and constants — the directly-drawn sprite-object tables, the menu cursor coordinate tables, the win-screen strings and the pause label, and the demo/completed-row constants, where they live, and how to regenerate them. |
| [engine-state.md](engine-state.md) | The game's mutable global state — the score and its line-clear bookkeeping, the sprite staging buffer, and the piece ring, as one `EngineState` struct, plus the layout fixture that pins its widths, and how to use and regenerate it. |
| [game-state-machine-state.md](game-state-machine-state.md) | The state the main loop lives in — the dispatch index, the frame and drop timers, the menu selections, and the piece-pipeline counters, as one `GameFlowState` struct, plus the layout-and-census fixture that pins its widths and proves every raw-accessed byte has an owner. |
| [sprite-renderer-state.md](sprite-renderer-state.md) | The live sprite-object array — the sixteen sprite descriptors the menus, pieces, and scenes write and the renderer compiles into the object buffer, as one `SpriteRendererState` of `SpriteSlot`s (visibility, position, composed-sprite id, flip/palette flags, dancer animation), and how it is checked against the existing fixtures. |
| [serial-multiplayer-state.md](serial-multiplayer-state.md) | The state two Game Boys share over the link cable — the master/slave role and serial protocol bytes, the in-round status exchange, the received-garbage pipeline, the match win tally, and the pause save slots, as one `MultiplayerState` struct plus the `RoundOutcome` enum, and how it is checked against the existing layout+census fixture. |
| [demo-state.md](demo-state.md) | The state the attract-mode demo carries between frames — which demo is running, the recording flag, the run-length countdown, the timeline cursor, and the demo's held buttons plus the player's parked real input, as one `DemoState` struct plus the `ActiveDemo` enum, and how it is checked against the existing layout+census fixture. |
| [high-score-state.md](high-score-state.md) | The top-score surface — the two high-score tables (Type B by level/height/rank, Type A by level/rank) and the four bytes the score-entry flow uses, as one `HighScoreState` struct with a `TopScoreEntry` cell type; the persistence surface that saves the tables to disk and loads them back across launches; and the recording flow that compares a finished round's score against them, stages the three ranked rows for the difficulty screen, and runs the name-entry screen. |
| [statistics.md](statistics.md) | What has been played — the 130-slice per-combination table, its versioned save document, the calls that record a round and time it by stamping rather than counting, and the folds that read a game type's totals, the whole game's, and the longest round with the combination it was played at. Covers the demo gate, the idempotent close-out every exit routes through, and what adding a count takes. |
| [settings.md](settings.md) | The player's display choices — the `Settings` value and its versioned save document, the settings screen and its confirm, the Display, Palette and Controls screens and the components they are built from, the palette editor, its preset slots and its held preview, the rotation screen that chooses which rotation a round's palette follows and shows its ten levels, the rotation editor that sets each level's palette and saves a rotation under a name, the name-digits enhancement, the eighty color ramps the game can be drawn in and how a ramp reaches every palette. Covers adding a setting (including the schema bump and migration a new byte requires), a row, a screen like the Display and Palette ones, or a ramp. |
| [playing-field-state.md](playing-field-state.md) | The board the game plays on — the 32 × 32 tile grid the original keeps at `$C800` (the authoritative field that collision reads, locking writes, line clears scan, and garbage fills) and the 10-cell multiplayer attack staging row, as one `PlayingFieldState` struct with a `fieldCell` accessor into the visible field, and how it is checked against the existing fixtures. |
| [piece-random.md](piece-random.md) | How the game draws random pieces — the divider-fed draw core hosted on the virtual machine, the up-to-three-try rejection loop and one-stage pipeline of the native selection, where they live, and what to edit to change the fold or the rejection rule. |
| [input.md](input.md) | How the game reads input — the per-frame joypad snapshot and its held/pressed edge relation over the engine's action system, the shared key-repeat (DAS) core and its constants, the player's controls — one key and one controller button per Game Boy button, their swap laws and their save document — and how the Controls screen captures a press and guards the key it just bound; where they live, and what to edit to change the edge rule, the repeat timing, or the bindings. |
| [dispatcher.md](dispatcher.md) | How the game runs one frame — the state dispatch table, the frame beats (sample, dispatch, audio, soft-reset chord, timers), the game-state aggregate every handler reads and writes, and the seams for the audio tick and soft reset, where they live, and what to edit to add a state's behavior or change a frame beat. |
| [piece-system.md](piece-system.md) | How the active piece is manipulated each frame — spawn, drop by gravity or soft drop, rotate and shift with auto-repeat, collide, and lock; the shared cell geometry that finds the piece's board cells, the audio cue mailbox the routines write, where they live, and what to edit to change the drop timing, the collision rule, or the next-piece choice. |
| [line-clear.md](line-clear.md) | What happens once a piece locks — the scan for completed rows and the line/stat/garbage tally, the flash cadence, the stack compaction and its top-row quirk, and the row-by-row field wipe that spawns the next piece; the two frame beats the pipeline spans, where the functions live, and what to edit to change the scan, the tally, the flash timing, or the wipe. |
| [scoring-system.md](scoring-system.md) | How play turns into points — the Type A live line-clear award, the Type B end-of-round count-up and its cadence, the Type A level-up (wired into the field wipe), the Type B scoreboard row printer, and the scoring reset; the three frame beats they run in, where they live, and what to edit to change the award gates, the tally state machine, the level-up law, or the reset span. |
| [menu-screens.md](menu-screens.md) | The whole pre-game flow — the copyright and title screens, the config screen, the game-type and music-type selectors, and the Type A / Type B difficulty pickers; the menu action vocabulary, the shared cursor placement and blink, the attract countdown and top-score refresh seams, where they live, and what to edit to change a screen's input law, the cursor positions, or the bindings. |
| [sound-driver.md](sound-driver.md) | How the game makes sound — the game's original sound driver hosted as a resident machine, the registration that describes it (image placement, entry points, the six bytes it shares with the game), the per-frame decision that turns the cue mailbox into requests, the ordering that keeps an initialisation from silencing the sound beside it, where they live, and what to edit to change the placement, the shared bytes, or what a frame asks for. |
| [gameplay.md](gameplay.md) | The states a round passes through — the shared init for all three game types and the attract demo, the twelve-step gameplay frame, the pause (shared with two-player) and its cue mailbox, the game-over chain and its rocket endings, and the Type B results re-arm; the wiring the handlers need, where they live, and what to edit to change a round's starting conditions, the frame's step order, or the pause law. |
| [rendering.md](rendering.md) | How the game gets a picture — the two calls a screen makes to set its background up (stamping a stored backdrop into the board, choosing the tile art), the routine that draws the game's objects into its object buffer, the bridge that resolves both to pictures and submits them as two layers, the falling piece's landing shadow, the heart-mode indicator, and the host that ties the program together and the one path every frame is submitted through; where they live, and what to edit to change a screen's backdrop, where an object is drawn, what an index draws, the colors, or what startup does. |
| [dmg-mode.md](dmg-mode.md) | The DMG look — the original handheld's green, its ghosting and its dot grid as one custom post-process stage: the shader and its parameters, the order it draws its three parts in, the effect a frame carries from the settings, the evaluation grid the dot grid needs and what that grid costs, the build scan that compiles the stage, the screen that switches it with its preview and slider, the note under the settings screen's display row, and what to edit to change the green, the trail, or the grid. |
| [readouts.md](readouts.md) | The numbers on the stats panel — the score, the level, the line count, the Type B starting height and the Type C rise countdown, the one printer that draws them all and its leading-zero rule, the flag that decides whether a score draw happens and why every print clears it, the second background map the paused screen shows, where they live, and what to edit to move a readout or change when it is drawn. |
| [rising-floor.md](rising-floor.md) | What makes a Type C round different — the counter that tracks pieces rather than seconds, the shift that moves the whole stack up a row and discards what passes the top, the arriving garbage row and its one-gap guarantee, the seam the line-clear pipeline fires and why it sits at a spawn point, the wiring that shares one divider with the piece randomizer, where they live, and what to edit to change the interval, the arriving row, or where the countdown is drawn. |
| [demo-playback.md](demo-playback.md) | The attract demos the title screen plays to itself — the launch and the alternation between the two recordings, the run-length replay that feeds recorded input into the ordinary frame, the baseline its presses are derived against, the restore that hands the player their buttons back, the two ways a demo ends, and the recorder that ships dead; where they live, and what to edit to change which demo plays, how long a demo runs, or how long the title screen waits. |
| [type-b-ending.md](type-b-ending.md) | What a won Type B round shows — the scoreboard that totals the round, and the dance the hardest level earns first; the two field-shaped screens and the wipe they arm, the per-performer animation and the one performer who jumps, the query that holds the dance until its jingle ends, where they live, and what to edit to change the hold timings, the animation speeds, or how many performers a starting height reveals. |
| [launch-scenes.md](launch-scenes.md) | The two bonus endings — the Buran a height-5 Type B win earns and the rocket a 100 000-point Type A game earns; the pad both scenes build on the second background map, the timed steps each chain runs, the climb whose coordinate wraps past zero, the congratulations message and its cursor, the three places the chains deliberately differ, where they live, and what to edit to change a timing or a placement. |
| [boot.md](boot.md) | How the machine starts and what the four-button reset chord runs — the cold boot, the soft reset that keeps the top-score tables, the startup ordering that lets a launch load a player's saved scores, the two seams the reset installs into, and the parts of the original's startup the engine owns instead; where they live, and what to edit to change what a boot leaves behind or what a reset preserves. |
| [declarative-screens.md](declarative-screens.md) | How a screen the port writes itself puts a picture together — the component return types, the two layer aggregates and the options they forward, the lifetime rule behind a layer's spans, the components any screen can use (a run of text in its three inks and its word wrap, a backdrop, a corner selector, an arrow, a screen's page arrows, a yes-or-no question), how a screen declares its layers and how it reaches the frame, the one-state screen entered by a seam rather than a menu; where they live, and what adding a screen takes. |
| [achievements.md](achievements.md) | What the player has earned — the definition set and its closed condition vocabulary, the round-end check that awards one and the observations a round gathers for it, the unlock records and their save document, the screen that shows them (sections, the continuous cursor walk, the badge grid and panel, the hidden reveal), the end-of-round notice and the seam both round exits take to reach it, where each call is wired, and what adding an achievement or a section takes. |

Pages group into subdirectories once there are enough of them to warrant it — for now the
surface is small enough that a flat list is easier to scan.

## Status

The single-player game is complete. What exists today is the build, the engine wiring, the
asset pipeline — including the extractor that produces the graphics and the sound driver's
image from a player's ROM, into the directory their save lives in — the full
data layer, the full state layer, and the systems layer: the piece randomizer, the input
layer, the game-state dispatcher framework, the piece system, the line-clear pipeline, the
scoring pipeline, the whole pre-game flow, the gameplay session, the Type B starting
garbage, the Type B ending, the two bonus-ending launch scenes, the attract demos, the
high-score recording, the boot path and its reset chord, the settings screen, the statistics
the game keeps of what has been played, the achievements it awards for them, and the sound,
which hosts the game's own driver and is audible. A solo round runs end to end — from the
title screen, through play, to the game-over screen on a loss or the scoreboard on a Type B
win, and on to a launch when one is earned.

Screens are built one of two ways. The cartridge's own write tiles into a background map and
entries into an object buffer, which a bridge turns into layers; the achievements screen is
built as components that return what they are and is handed the whole frame while it is up.
The second is how the engine is meant to be consumed and is the model the others will move
to — [declarative-screens.md](declarative-screens.md) covers it.

Backgrounds and objects both draw: the screens, the menus, the playing field and the blocks
as they stack, along with the falling piece, the next-piece preview, the menu cursors and
the ending's dancers. The port keeps both background maps the hardware keeps, so the field
wipe sweeps, the line-clear flash flashes, a Type B round starts under garbage that shows,
and pausing shows the paused screen. The stats panel keeps score, level, line count and the
Type B starting height. The player chooses fullscreen, the window size, fit or integer
fullscreen scaling, a square or wide picture, one of eighty
color ramps, and the DMG look, and those choices persist beside their scores.

The DMG look — the original handheld's green, its ghosting and its dot grid — is a post-process
stage over the whole picture ([dmg-mode.md](dmg-mode.md)). It is off by default and is switched,
part by part, from the DMG screen below the Display screen. Pixel-art upscaling is not offered: the picture is drawn at whole or fitted
multiples with no smoothing, which is what this game wants.

One thing is not written: **two-player play** — the link-cable protocol and every screen behind it.

One visible difference is deliberate: the hardware blanks the screen while a tilemap loads,
and the port does not. That is a display-control write, not a palette one — the game sets its
palette registers once at boot and never touches them again, so its own colours are exactly
what the port draws, and the colour ramps the settings screen offers replace those four
shades wholesale.
Pages appear as their surfaces do, so an area missing from the index above is an area that
does not exist yet rather than one that is undocumented.
