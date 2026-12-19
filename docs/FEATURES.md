# Features

Status registry — one row per feature. `features/CHANGELOG.md` records every status transition chronologically; this file holds current state.

**Legend:** ⬜ pending · 🟡 in progress · ✅ delivered · 🟫 dropped · ❌ rejected

---

## Infrastructure

| Feature | Status | Doc |
|---|---|---|
| Repository scaffolding and ignore rules | ✅ | — |
| Build system | ✅ | [`features/build-system.md`](features/build-system.md) |
| Test harness | ✅ | — |
| Polyrhythm engine adoption | ✅ | [`features/engine-adoption.md`](features/engine-adoption.md) |
| Logging | ✅ | — (spdlog used directly; no wrapper) |
| Platform abstraction facade | ❌ | — (replaced by engine adoption 2026-08-03) |
| Asset acquisition | ✅ | [`features/asset-acquisition.md`](features/asset-acquisition.md) — graphics and the sound driver image |
| ROM extraction tool | ✅ | [`features/tile-graphics.md`](features/tile-graphics.md) — graphics; audio byte spans ride the audio backend |
| Continuous integration | ✅ | [`features/ci.md`](features/ci.md) — every push to a `ci/**` branch built and tested on Linux x64 and ARM64, macOS ARM64, and Windows x64 and ARM64, with the parsers' own tests in a sixth job, and a runnable build uploaded from each platform |
| Distributable build | ✅ | [`features/distributable-build.md`](features/distributable-build.md) — one workflow that builds, checks and packages the five downloads: a zip for each Linux and Windows, and a signed, notarized disk image for macOS, none of them carrying a byte of the ROM |

## Data

Constant tables and graphics data derived from the ROM.

| Feature | Status | Doc |
|---|---|---|
| Core enums (piece, game type, music type, game state, serial) | ✅ | [`features/core-enums.md`](features/core-enums.md) |
| Character map | ✅ | [`features/charmap.md`](features/charmap.md) |
| Sprite layout grids (+ PieceKind) | ✅ | [`features/sprite-grids.md`](features/sprite-grids.md) — grid surface folded into the composed sprites; PieceKind moved there |
| Gravity / frames-per-drop table | ✅ | [`features/gravity.md`](features/gravity.md) |
| Scoring tables | ✅ | [`features/scoring.md`](features/scoring.md) |
| Playing-field wipe patterns | ✅ | [`features/playing-field.md`](features/playing-field.md) |
| Tile graphics | ✅ | [`features/tile-graphics.md`](features/tile-graphics.md) |
| Tilemaps | ✅ | [`features/tilemaps.md`](features/tilemaps.md) |
| Sprite rotation tables | ✅ | [`features/sprite-oam-rotations.md`](features/sprite-oam-rotations.md) |
| Sprite scene lists | ✅ | [`features/sprite-scenes.md`](features/sprite-scenes.md) |
| Garbage fill | ✅ | [`features/garbage-init.md`](features/garbage-init.md) — the demo table and the fill's constants, plus the fill itself: the per-cell pick on the VM, the one-gap-per-row rule, the row extents, and the seam the round init calls |
| Music data | ✅ | [`features/music-data.md`](features/music-data.md) |
| Sound-effect data | ✅ | [`features/sfx-data.md`](features/sfx-data.md) |
| Demo data | ✅ | [`features/demo-data.md`](features/demo-data.md) |
| Miscellaneous data | ✅ | [`features/misc-data.md`](features/misc-data.md) |

## State

Mutable game state, mirroring the original's RAM layout as ordinary C++ structs.

| Feature | Status | Doc |
|---|---|---|
| Global game state | ✅ | [`features/engine-state.md`](features/engine-state.md) |
| Playing-field shadow state | ✅ | [`features/playing-field-state.md`](features/playing-field-state.md) |
| Game-state-machine state | ✅ | [`features/game-state-machine-state.md`](features/game-state-machine-state.md) |
| Audio state | ✅ | [`features/audio-state.md`](features/audio-state.md) |
| Sprite renderer state | ✅ | [`features/sprite-renderer-state.md`](features/sprite-renderer-state.md) |
| Serial / multiplayer state | ✅ | [`features/serial-multiplayer-state.md`](features/serial-multiplayer-state.md) |
| Demo state | ✅ | [`features/demo-state.md`](features/demo-state.md) |
| High-score state | ✅ | [`features/high-score-state.md`](features/high-score-state.md) |

## Systems

Game logic.

| Feature | Status | Doc |
|---|---|---|
| Randomization | ✅ | [`features/piece-random.md`](features/piece-random.md) — draw core + `pickRandomPiece`; the solo per-piece draw reuses this core when the piece system lands |
| Input | ✅ | [`features/input-layer.md`](features/input-layer.md) — per-frame joypad snapshot + held/pressed edge, shared key-repeat core, default bindings; the consumer sites read it as they land |
| Game-state dispatcher | ✅ | [`features/dispatcher.md`](features/dispatcher.md) — the dispatch table + frame beats + soft-reset chord + the `GameContext` aggregate; ships stub handlers, the real handlers land with their systems |
| Piece system | ✅ | [`features/piece-system.md`](features/piece-system.md) — spawn / drop / rotate-shift / collide / lock as free functions, plus the `AudioCues` cue mailbox; the gameplay and line-clear handlers compose these when they land |
| Line-clear logic | ✅ | [`features/line-clear.md`](features/line-clear.md) — scan / tally, flash cadence, stack compaction, and the row-by-row field wipe as free functions; the gameplay handlers and the frame's vertical-blank tick compose these when they land |
| Scoring | ✅ | [`features/scoring-system.md`](features/scoring-system.md) — the Type A live line-clear award, the Type B results count-up, the Type A level-up (wired into the field wipe), the scoreboard row printer, and the scoring reset as free functions; the gameplay and results handlers compose these when they land |
| Number readouts | ✅ | [`features/readouts.md`](features/readouts.md) — the score, the level, the line count and the Type B start height drawn into the stats panel, and the second background map the paused screen displays |
| Chiptune audio backend | ✅ | [`features/audio-engine.md`](features/audio-engine.md) — the game's original sound driver hosted as a resident machine, and the per-frame tick that drains the `AudioCues` mailbox into it; the port makes sound |
| Anti-channel-stealing option | ⬜ | [`features/anti-channel-stealing.md`](features/anti-channel-stealing.md) |
| Title / config / menu screens | ✅ | [`features/menu-screens.md`](features/menu-screens.md), [`features/title-screens.md`](features/title-screens.md) — the whole pre-game flow (copyright, title, config, and the game-type / music-type / difficulty selectors) is delivered as per-state handlers. The demo launch is a seam the demo system fills; the two-player paths are in [`features/serial-protocol.md`](features/serial-protocol.md) |
| Gameplay session | ✅ | [`features/gameplay.md`](features/gameplay.md) — the shared round init (both game types and the attract demo), the twelve-step gameplay frame, the pause (shared with two-player), the game-over chain and its rocket endings, and the Type B results re-arm, as per-state handlers. The garbage fill, the demo input, and the soft reset are seams later units fill |
| Type-B gameplay | ✅ | [`features/type-b-ending.md`](features/type-b-ending.md) — a Type B round is delivered across three units: the shared round init and frame (`features/gameplay.md`), the starting garbage (`features/garbage-init.md`), and the win chain here — the scoreboard, and the dance the hardest level earns first, as per-state handlers. The Buran launch a height-5 win enters is `features/launch-scenes.md` |
| Launch scenes | ✅ | [`features/launch-scenes.md`](features/launch-scenes.md) — the two bonus endings, as per-state handlers: the Buran a Type B win from garbage height 5 earns, and the rocket a 100 000-point Type A game earns. Both build their pad on the second background map, hold, ignite, and fly the vehicle off the top of the screen before handing back to a screen that already exists; the Buran prints a congratulations message on the way out |
| Type-C gameplay (the rising floor) | ✅ | [`features/type-c-rising-floor.md`](features/type-c-rising-floor.md) — a third game type: a count of drops on the mode's own four-readout backdrop under a `RISE` label, and when it empties the stack shifts up a row and a fresh garbage row arrives at the bottom. Picked as a level **and** a rise, six values from 16 down to 6, each pair keeping its own top scores |
| Demo playback | ✅ | [`features/demo-playback.md`](features/demo-playback.md) — the title screen's attract demos: the launch and the Type A / Type B alternation, the run-length replay that substitutes recorded input for the player's, the restore that hands the buttons back, and the two ways a demo ends |
| Demo recording (dead-but-present) | ✅ | [`features/demo-playback.md`](features/demo-playback.md) — ported with playback, and dead exactly as it is in the original: the recorder runs every gameplay frame behind a flag nothing sets, because the routine that arms it has no caller |
| Serial protocol | ✅ | [`features/serial-protocol.md`](features/serial-protocol.md) — the link cable over the engine's link, the handshake, the setup screens, the round's exchange, the master's heart rule, the pairing that accepts a joiner, and the other copy leaving |
| Connecting | ✅ | [`features/connecting.md`](features/connecting.md) — two copies find each other from two-player Start, once the player has a username: a connection menu, hosting a game open or with a password, on a port of the host's choosing or one the system picks, entered as a number, joining by a typed address or by a search of the local network, the host's rules — the ghost piece, for a game the wins a match takes, and for a room its mode and a Series' games — set on a Game Rules page, where hosting starts, and shown by the search, the host accepting the joiner and the joiner the game and its rules before either plays, each shown the other's player card, one field written by the pad and the keyboard at once, and the host clocking the handshake so nobody goes back to the title. The menu's third group opens the [player profile](features/player-profile.md). Room opens Host Room's page; a Tournament row under both Connect and Host is shown dimmed |
| Rooms | 🟡 | [`features/rooms.md`](features/rooms.md) — one copy hosting several players in a queue, the winner staying on, every match crossing through the host. Built so far: the **Wins** rule, 1 to 255, the game's own match at four and a face and the tally's digits on the result screens past it; one number entry for every number the game takes, the palette editor's channels and the host's port among them; the two-player record crossing with the profile; Host Room's page, Host Game's with Max Players, whose Game Rules page holds the ghost piece and the room's mode and no wins; and the room itself in three modes — a **Series** of 2 to 99 games won by the most wins in the room, with a tie-breaker when it is tied, a **Knockout** to the last one standing, its losers eliminated and watching, and **Endless** — with the lobby, admission and the full refusal, every match crossing through the host, the end-of-match screens by role with the next challenger's card, **Room Updates** first after a match when anyone has left, the host's **Play Again** or **Close Room** when a Series or Knockout ends, and leaving that asks first. Before every two-player round both copies count down **Get Ready**. In Host Game the end-of-match screen is the rematch screen. Watching and the Room menu are not built |
| Multiplayer | ✅ | [`features/multiplayer.md`](features/multiplayer.md) — the two-player round and match as the game plays them: the stack gauge, attacks sent and raised, the shared pause, the rules the host sets for both players, the ghost piece the first of them, a match of as many wins as the host sets, four the game's own, a **Get Ready** countdown before every round, each round and match recorded under its rules, and a notice when the other copy leaves; the opponent's field drawn live beside the player's in a picture widened to 256 × 144; reached from the title screen through [connecting](features/connecting.md). |
| Heart Mode (easter egg) | ✅ | [`features/heart-mode.md`](features/heart-mode.md) — the harder start: the gravity lookup shifted ten levels up, marked by a heart beside the level digit while a round is played and beside the heading while one is picked. Select at the title screen turns it on and off, which is this port's way in — the original's held-Down latch cannot be reached here, because Down moves the title cursor |
| Victory / defeat screens | ✅ | [`features/victory-defeat-screens.md`](features/victory-defeat-screens.md) — the screens after a two-player round, as the game draws them: each player's stamps, four wins shown as five, past four the player's face and the tally's digits, each player's username in place of MARIO or LUIGI and their icon in place of the face on their stamps and on the winner, the jumping winner and the crying or sinking loser, PUSH START on the master |
| High-score recording | ✅ | [`features/high-score-recording.md`](features/high-score-recording.md) — a finished round's score compared against the three stored for its difficulty, inserted if it beat one, staged for the difficulty screen, and named on the letter-wheel entry screen; the tables are written to disk when a name is submitted |
| Boot path and init quirks | ✅ | [`features/boot.md`](features/boot.md) — the cold boot and the soft reset the four-button chord runs, which differ only in whether the top-score tables are cleared; the startup ordering that lets a launch keep a player's saved scores; and the preserved routine-copy overrun, carried as an equivalence |
| CPU virtualization | 🟫 | [`features/cpu-fidelity.md`](features/cpu-fidelity.md) — provided by the engine; no port-side integration |

## Rendering

| Feature | Status | Doc |
|---|---|---|
| Background rendering | ✅ | [`features/background-rendering.md`](features/background-rendering.md) — the displayed map bridged to the engine's tile path and submitted as one layer, with the tile-art regime it resolves against. Both background maps are carried, so the field wipe sweeps, the line-clear flash flashes, and pausing shows the paused screen. The screen does not blank while a tilemap loads, as the hardware's does |
| Sprite renderer | ✅ | [`features/sprite-renderer.md`](features/sprite-renderer.md) — the walk that fills the object buffer, restored at the sites the handlers make it from, plus the bridge that submits it as a layer |
| Tilemap loader | ✅ | [`features/background-rendering.md`](features/background-rendering.md) — the backdrop stamp (`loadScreenTilemap`) and the tile-art selection, restored at every solo screen. The window form of the original's loader serves only the second background map and lands with whichever unit models it |
| Sprite-copy routine | 🟫 | — (the object buffer is submitted to the engine as a layer, [`features/sprite-renderer.md`](features/sprite-renderer.md), so there is no copy into the hardware's to make) |
| Frame tick handler | 🟫 | — (the engine's run loop is the tick; what the game does in one is [`features/dispatcher.md`](features/dispatcher.md)'s) |
| Settings screen | ✅ | [`features/settings.md`](features/settings.md) — fullscreen, window size, fullscreen scaling and aspect, the DMG mode, eighty color palettes, the ghost piece, the extra game types, the statistics, digits in a top-score name, a guarded quit, and a page of four guarded resets — the high scores, the statistics, the achievements, or all three, each clearing its own records and documents and leaving the others alone; reached from the title screen and from a paused round, with the choices saved beside the top scores |
| Player profile | ✅ | [`features/player-profile.md`](features/player-profile.md) — a username of up to eight characters and the player's figures on three pages — **Single Player**, **All-Time** with the won-lost record, and **Multiplayer** — on a Profile screen under **User** on the connection menu, kept across launches, and an icon editor: a 16 × 16 canvas drawn on with the pad or the mouse, a pencil, an eyedropper and a fill, a palette to see it in, a pixel grid, a menu that undoes and redoes, saves, reverts or leaves, and a page of its controls. An icon can be chosen from an icon library instead, which holds Mario's face and Luigi's, and reset. Two-player play asks a player with no username for one. Two players who connect see each other's card: the icon, the name, the all-time score and the won-lost record; **Hide My 1P Stats** on the Edit Profile menu keeps the one-player figures from the other player. In the game they play, each player's username stands where MARIO or LUIGI would and their icon where the face would |
| Fixes screen | ✅ | [`features/fixes-screen.md`](features/fixes-screen.md) — the cartridge's own quirks offered back behind a settings row, one option to a screen on a general carousel, every one off by default; first option restores the title music after an attract demo |
| Ghost piece | ✅ | [`features/ghost-piece.md`](features/ghost-piece.md) — a shadow of the falling piece on the row it would land on, off unless the player asks for it, or the host does for both players of a two-player game. The silhouette comes from the piece's own sprites rather than from a description of them, and it is withdrawn whole the moment the piece reaches it |
| Statistics | ✅ | [`features/statistics.md`](features/statistics.md) — what has been played, kept per difficulty combination and across launches: rounds, time, drops, score, lines and their kinds, the seven shapes, and the longest single round with the combination it was played at. Always recorded, whether or not it is shown; the attract demo is left out, and quitting mid-round still records the round. Switched on from a settings row, it is reached from the title screen: six rows open paged readouts of the whole game's figures, each mode's and two-player play's, each with a picker that moves the figures under it. The All Time pages filter by `players` (all, one, two, 2p ghost) and `heart` (all, normal, heart), counting two-player as a fourth mode; the `2p` pages show every two-player count by start height and by whether the ghost piece was on. Once a heart game has been played every level and height selector reaches the heart half, with a heart on any combined-view record sourced from a single heart round. The achievements row opens their own screen and carries how many have been earned |
| Achievements | ✅ | [`features/achievements.md`](features/achievements.md) — thirty-six things worth doing across nine themed sections, awarded when a round ends and kept across launches, with no points and no completion score. Every condition reads a finished round's own state, the bonus scenes it reached, or the lifetime totals the statistics already keep, so the simulation is untouched and the attract demo earns nothing by construction. Only the two launch scenes are hidden until earned; the rest is a ladder and says what it asks for. Shown on the port's first declarative-component screens: one section to a page, a grid of badges with a corner selector, and a panel that opens on a badge with its criterion and the date it was earned. A round that earns something announces it on the way out — one to a screen, a press for the next — whether the round ended at the game-over screen or flew a rocket |
| Rebindable controls | ✅ | [`features/controls.md`](features/controls.md) — each of the Game Boy's eight buttons takes a keyboard key and a controller button of the player's choosing, kept across launches; the game's actions follow their button, so a moved button carries its gameplay and menu meaning together. The first settings page opens Display, Palette and Controls; the controls screen waits for a press on the chosen cell, binds it at once with a swap when another button holds it, and Escape leaves the binding as it was; a row below the buttons restores the defaults, after asking |
| Custom palettes | ✅ | [`features/custom-palette.md`](features/custom-palette.md) — the player's own four-color palette beside the eighty ramps: ninety-nine slots to save one into, kept in their own document, and the Palette screen's selector walking on past the eighty through the saved slots, reading `C` and the slot's number, with the whole game drawn through the chosen one. The palette editor, reached by Down from the Palette screen, enters the four shades' red, green and blue as values 0-255, by the pad, the keyboard's digits or the mouse, and has a preset selector with load, save and clear, each asking first where it cannot be taken back. Holding Select on the editor previews the palette on the pieces, text in its three inks and the playfield's brick wall, drawn through the custom palette, for as long as the button is down |
| Palette rotation | ✅ | [`features/palette-rotation.md`](features/palette-rotation.md) — a round drawn through a palette chosen by its level, modulo ten, so the game changes color as the player levels up; off by default. Three rotations ship — hotter, colder and rainbow — and the player's own rotations are kept in ninety-nine named slots in their own document. Only a round's own states rotate; every menu keeps the player's palette. The rotation screen, behind Up on the Palette screen, chooses the rotation and shows its ten levels; its rotation editor sets each level's palette from the ramps and the saved palettes, seeds a rotation from a shipped one, and saves it under a name of up to seven characters, turned on the pad or typed on the keyboard. Holding Select on either previews a level's palette. While a rotation is on, the settings screen reads `(rotating)` under its `palette` row |
| Name entry digits | ✅ | [`features/name-entry-digits.md`](features/name-entry-digits.md) — the digits `0` to `9` on the top-score name entry's letter wheel, after its symbols and ahead of the space, behind a switch on a settings page of its own; off by default, so the wheel is the cartridge's until the player asks for more |
| Presentation framework | ✅ | [`features/fullscreen-scaling.md`](features/fullscreen-scaling.md) — the Game Boy's 160 × 144 picture, or two-player play's 256 × 144, scaled and presented by the engine as the player's display settings ask |
| Integer-scale output | ✅ | [`features/fullscreen-scaling.md`](features/fullscreen-scaling.md) — a window at a whole multiple from `1x` to `8x`, and fullscreen at the largest that fits, at `integer` |
| Free-aspect output | ✅ | [`features/fullscreen-scaling.md`](features/fullscreen-scaling.md) — fullscreen at the largest scale that fits, whole or not, at `fit`, with the picture's pixels `square` or `wide` |
| DMG mode | ✅ | [`features/dmg-mode.md`](features/dmg-mode.md) — the original handheld's screen over the whole picture: its green, its ghosting, its dot grid, each pixel's shadow and the room's light on the unlit panel, as one post-process stage; `off`, `all` or `custom` parts, and a contrast wheel; off by default. Set from the DMG screen below the Display screen, which shows the look over the whole screen while it is set; the palette held to the handheld's green while the tint is drawn |
| First-launch preset | ✅ | [`features/first-launch-preset.md`](features/first-launch-preset.md) — a first launch asks how the player prefers their game before the copyright screen: **Purist** (every enhancement off, DMG mode on), **Original** (every enhancement off, DMG mode off) or **Enhanced** (every enhancement on, DMG mode off), the cursor starting on Original. It sets the settings once; every one stays the player's to change |

## Entry and integration

| Feature | Status | Doc |
|---|---|---|
| Entry point and platform init | ✅ | [`features/background-rendering.md`](features/background-rendering.md) — the boot host: engine config, asset check, platform and renderer, the shared virtual machine, the art upload, every handler installed, and the startup that leaves the machine at the copyright screen ([`features/boot.md`](features/boot.md)) |
| Bootstrap and main loop | ✅ | [`features/background-rendering.md`](features/background-rendering.md) — the two run-loop callbacks (advance the divider and run a game frame; compose and submit). The machine itself starts from the ported startup routine — see [`features/boot.md`](features/boot.md) |
| Fullscreen scaling | ✅ | [`features/fullscreen-scaling.md`](features/fullscreen-scaling.md) — fullscreen fills the screen at `fit`, the largest scale that fits, whole or not, or at `integer`, the largest whole multiple; a Game Boy pixel is `square` or `wide`, which makes the picture 16:9, in a window (256 × 144 per step) and fullscreen at `fit`. Fit and square by default. Two rows on the Display screen, which also renames its size row `wndw size`; a row that cannot mean anything is dimmed and locked — the size fullscreen, the scaling in a window, the aspect fullscreen at `integer` and in two-player play |
| Portable install | ✅ | [`features/portable-install.md`](features/portable-install.md) — an empty `portable.txt` beside the application keeps every file Kirpich writes in a `Kirpich_data` folder beside it instead of the per-user directory, first start included. The engine's portable install at its default; no Kirpich code of its own. |
| Golden-frame test harness | 🟫 | — |
| Demo-replay integration test | 🟫 | — (the replay is covered by the demo playback tests, [`features/demo-playback.md`](features/demo-playback.md)) |
| Tick scheduling | 🟫 | — (the engine run loop is the scheduler) |
