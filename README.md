# Kirpich

**Kirpich** is Game Boy Tetris as native desktop software for Windows, macOS, and Linux, built on the [Polyrhythm engine](https://github.com/RetroPlusPlus/Polyrhythm), with faithful, accurate behavior and the original audio — now with two-player matches over the internet, multiplayer game rooms, player profiles, DMG mode, a third game type, an optional ghost piece, eighty built-in palettes with optional palette rotations, up to 99 custom palettes, persistent high scores, statistics, achievements, and mouse support.

<p align="center">
  <img src="docs/media/gameplay-pal-1.png" width="400" alt="Kirpich — a round in progress, in the hardware greyscale">
  <img src="docs/media/gameplay-palette-rotation.gif" width="400" alt="Kirpich — a line clear takes a round to level 3, and its palette changes with the level">
</p>
<p align="center">
  <img src="docs/media/two-player-round.png" width="400" alt="Two-player: both fields side by side, the player's icon in the middle panel">
  <img src="docs/media/two-player-winner.png" width="400" alt="LUIGIS WINS! - the usernames on the plates, and the winner's own icon on the round stamp and as the jumping winner's head">
</p>
<p align="center">
  <img src="docs/media/room-lobby.png" width="270" alt="A room's lobby: a Series at game 2 of 4, ghost off, and each player's icon, username and won-lost record">
  <img src="docs/media/profile-all-time.png" width="270" alt="The Profile screen's All-Time page: the icon, the username, score, achievements, play time and the won-lost record">
  <img src="docs/media/icon-editor.png" width="270" alt="The icon editor: the canvas, and the pencil, eyedropper, fill, palette and grid down its side">
</p>
<p align="center">
  <img src="docs/media/dmg-mode-off.png" width="400" alt="A round with DMG mode off">
  <img src="docs/media/dmg-mode-on.png" width="400" alt="The same round with DMG mode on: the handheld's green, its dot grid, its shadow and its ghosting">
</p>

A native reimplementation of **Tetris** for the Game Boy (DMG), running as ordinary desktop software on Windows, macOS, and Linux. Kirpich is built on the [Polyrhythm engine](https://github.com/RetroPlusPlus/Polyrhythm) and reproduces the original cartridge's observable behavior — the same game, given the same inputs — without emulating the hardware and without translating the assembly. The player's own cartridge supplies the graphics and the sound. It also adds features the original never had: two-player matches between copies over a local network or the internet, rooms where up to sixteen players queue for their turn, player profiles with icons drawn in the game, a DMG mode that makes the picture look like the original Game Boy's green screen, and mouse support. The first time it starts, it asks how you'd like to play — **Purist**, **Original**, or **Enhanced** — and every setting stays yours to change after that.

*Kirpich* (кирпич) is Russian for "brick".

**Download it at [kirpich.games](https://kirpich.games)** for macOS, Windows, or Linux, or from the [latest release](https://github.com/etroimcasso/Kirpich/releases/latest). What happens on first launch, and where your files go, is under [Download](#download) below.

**Contents**

- [Coming soon](#coming-soon)
- [Features](#features)
- [Screenshots](#screenshots)
- [Download](#download)
  - [Where your files live](#where-your-files-live)
  - [A portable install](#a-portable-install)
- [Content and licensing posture](#content-and-licensing-posture)
- [Roadmap](#roadmap)
- [Architecture](#architecture)
  - [Built on Polyrhythm](#built-on-polyrhythm)
  - [Repository layout](#repository-layout)
  - [Building](#building)
- [License](#license)

## Coming soon

In the next release:

- **Android support.**

## Features

- **The complete single-player game.** A-Type and B-Type, every menu and screen, pause, game over, the end-of-round scoreboard, and the ending performance a highest-difficulty B-Type win earns.
- **Both hidden endings.** Clearing B-Type from beneath five rows of garbage launches the Buran; reaching 100,000 points in A-Type launches a rocket, one of three sized by the final score.
- **A third game type.** C-Type is a marathon played over a rising floor. A count of drops sits on the panel: every drop takes one off it, every line cleared puts one back, and when it reaches zero the whole stack shifts up a row and a fresh line of garbage arrives underneath. One line per drop is breaking even. It has its own screen, its own starting level, and its own table of high scores, and it sits behind a settings switch that is off by default — a new player meets the cartridge's own two modes first.
- **Two-player mode.** The cartridge's head-to-head game between two copies of Kirpich, over a local network or the internet: clear two or more rows at once and garbage rises under your opponent, and the first to four rounds takes the match, or to as many as the host sets, from 1 to 255. Your opponent's field is drawn live beside yours. Host a game, open or with a password, and the other player joins by your address or finds you on the local network. The host sets the rules, the ghost piece the first of them, and both of you play by them.
- **Rooms.** Host a room for up to sixteen players who take turns: they wait in a queue, two play, and the winner stays on for the next in line. A room is a Series of games won by whoever wins the most, a Knockout to the last one standing, or Endless. Every match goes through the host, so only the host needs to be reachable. Everyone waiting watches the match, and the Room menu shows every player's card and opens their profile; the host can remove a player or end the room.
- **Your player profile.** A username of up to eight characters and a 16 × 16 icon you draw yourself or pick from a small library, beside your all-time score, achievements, and play time. The icon editor has a pencil, an eyedropper, a fill, undo and redo, a pixel grid, and a preview of the icon in any of your palettes; it works with a controller or the mouse. In a two-player game your username replaces MARIO or LUIGI and your icon replaces their face, and when you win a match your icon is the winner's head, jumping with its arms in the air. Before a game starts each player sees the other's card. Two-player play asks for a username first; the icon is optional.
- **The original audio.** The cartridge's sound driver runs unmodified on the engine's emulated audio unit. Music and sound effects are produced by the original code, not recreated.
- **Eighty color palettes**, selectable in-game with a live preview — the hardware greyscale, the original handheld's green, the eight color schemes Windows 3.1 shipped in its Control Panel, and forty-eight that keep a real color in their darkest shade instead of bottoming out at black, many of them crossing from one hue to another on the way up. The darkest shade is what the well's walls and every locked block are drawn in, so it is most of what you look at.
- **Palettes of your own.** Four colors, darkest to lightest, each set by its red, green, and blue from 0 to 255 on an editor reached from the Palette screen. Ninety-nine preset slots keep them, and a saved palette is chosen on the same selector as the eighty, after the last of them. Holding Select while you edit shows the palette as the game will draw it: the seven pieces, text in each of its three states, and the brick wall beside the well.
- **A round that changes color as it levels up.** Turn on a palette rotation and each level wears a palette of its own, cycling every ten levels. Three rotations ship — hotter, colder, and rainbow — and you can build your own level by level from the eighty palettes and the ones you have made, start one from a shipped rotation, and keep up to ninety-nine under names of up to seven characters. Holding Select shows any level as the round will draw it. Only the round changes color; the menus keep the palette you chose.
- **An optional ghost piece** showing where the falling piece will land. Disabled by default, so the game plays exactly as the cartridge does until the player opts in.
- **Persistent high scores.** A qualifying round is ranked, named on the original letter-wheel entry screen, and kept across launches — the cartridge lost its tables at power-off.
- **Statistics, if you want them.** Kirpich keeps a record of itself from the first launch: rounds played, time at the well, pieces dropped, score, lines and how they were cleared, each of the seven shapes, and the longest single round — all of it per difficulty combination and kept across launches. A settings switch decides whether you ever see it. Turn it on and the title screen grows a fourth item leading to five branches: the whole game's totals, and one for each mode with a picker that moves the figures under it. Because the recording never waited for the switch, turning it on a month from now shows you a history that was already there. Attract-mode rounds are never counted, and quitting in the middle of a round still records the round.
- **Achievements.** Thirty-six of them across nine themed sections — the score and line ladders, both hidden endings, the harder B-Type and C-Type combinations, and a few that only turn up if you play every mode the game has. Each is drawn from the game's own art and shaded to show whether it is earned; opening one gives its description, the date it was unlocked, and how many hours in you were. A round that earns something announces it on the way out. The idea, and the sense of what is worth rewarding in this game, comes from [RetroAchievements](https://retroachievements.org). Nothing is taken from their implementation: every condition is written against the statistics this port already records for itself, and the names, the descriptions, and the badge art are original. Kirpich is not affiliated with RetroAchievements and does not connect to their service.
- **Attract mode.** Left idle, the title screen plays the cartridge's two recorded demonstration rounds, alternating between them.
- **Preserved behavior throughout**, including the original's quirks: the reset chord (Start + Select + B + A) keeps the high-score tables and clears everything else, a multi-line clear duplicates its top row, and the unused stereo panning data remains unused. These are reproduced deliberately rather than corrected; see [`docs/DESIGN.md`](docs/DESIGN.md).
- **Rebindable controls.** Each of the Game Boy's eight buttons takes a keyboard key and a controller button of your choosing, rebound in-game by pressing the one you want. The game's actions follow their button, so moving A moves both the clockwise rotation and the menu's confirm. Controller buttons are bound by where they sit on the pad, and named as your pad prints them.
- **A settings screen** for fullscreen (Alt+Enter / Cmd+Enter also toggles it), window scaling, fit or integer fullscreen scaling, a square or wide picture, DMG mode, the palette selection, the palette editor and palette rotation, the controls, the ghost piece, the extra game types, the statistics, digits on the high-score name wheel, and a fixes screen that offers the cartridge's own quirks back — off by default, fidelity until you ask otherwise. A page of its own holds the four resets: the high scores, the statistics, the achievements, or all three, each asking before it acts and each leaving the other two alone. An About page above the first page shows the version and the license. Settings persist alongside the score tables and apply before the window opens.
- **The mouse, everywhere outside of play.** Every menu, every settings screen, the statistics and achievements, the game type, music, level, and height screens, and the top-score name entry take the mouse: move onto a row to put the cursor there, click to choose it, click an option's words to go to the next choice or an arrow to step it. A back arrow stands at the top left while the mouse is over the picture, and the right button goes back. The rounds themselves never take it. Every text field takes the keyboard as well, from your username to your top-score name.
- **Your game, from the first launch.** The first time it starts, Kirpich asks how you prefer your game: **Purist**, the Game Boy as it was with DMG mode on; **Original**, the cartridge's game with no enhancements; or **Enhanced**, every enhancement on. It only sets where you start; every setting stays yours to change.
- **DMG mode.** The original Game Boy's screen over the whole picture: its green, its ghosting, its dot grid, each pixel's shadow, the room's light on its unlit screen, and its contrast wheel. Turn on all of it or just the parts you want, and see them over the whole screen as you set them. While its green is on, the game is drawn in it whatever palette you chose. Off by default.
- **A portable install.** Drop a file named `portable.txt` beside the application and everything Kirpich keeps — saves, settings, the extracted assets, the log — goes in a folder beside it instead of your user directory, so the game runs from a USB stick and leaves nothing of its own on the machine. See [A portable install](#a-portable-install).

## Screenshots

<p align="center">
  <img src="docs/media/title-with-stats/title-pal-2.png" width="270" alt="Title screen — the original handheld's green">
  <img src="docs/media/title-with-stats/title-pal-67.png" width="270" alt="Title screen — melon">
  <img src="docs/media/title-with-stats/title-pal-12.png" width="270" alt="Title screen — sunset">
  <img src="docs/media/title-with-stats/title-pal-73.png" width="270" alt="Title screen — harbor dawn">
  <img src="docs/media/title-with-stats/title-pal-24.png" width="270" alt="Title screen — aurora">
  <img src="docs/media/title-with-stats/title-pal-66.png" width="270" alt="Title screen — kingfisher">
  <img src="docs/media/title-with-stats/title-pal-71.png" width="270" alt="Title screen — poison">
  <img src="docs/media/title-with-stats/title-pal-49.png" width="270" alt="Title screen — synthwave">
  <img src="docs/media/title-with-stats/title-pal-30.png" width="270" alt="Title screen — plasma power saver">
  <img src="docs/media/title-with-stats/title-pal-7.png" width="270" alt="Title screen — sea">
  <img src="docs/media/title-with-stats/title-pal-14.png" width="270" alt="Title screen — forest">
  <img src="docs/media/title-with-stats/title-pal-61.png" width="270" alt="Title screen — lichen">
</p>
<p align="center"><em>Twelve of the eighty palettes: the original green, melon, sunset, harbor dawn, aurora, kingfisher, poison, synthwave, plasma power saver, sea, forest, and lichen.</em></p>

<p align="center">
  <img src="docs/media/gameplay-pal-2.png" width="320" alt="Gameplay, ghost piece disabled">
  <img src="docs/media/gameplay-ghost-pal-2.png" width="320" alt="Gameplay, ghost piece enabled — the landing shadow visible at the base of the well">
</p>
<p align="center"><em>The same frame with the ghost piece off and on.</em></p>

<p align="center">
  <img src="docs/media/palette-selector.png" width="320" alt="The Palette screen — the palette selector, the palette's four colors, and the seven pieces drawn in it">
  <img src="docs/media/palette-editor.png" width="320" alt="The palette editor — a preset slot, its load, save and clear actions, and the four shades as red, green and blue values beside their colors">
</p>
<p align="center"><em>The Palette Screen and the Palette Editor</em></p>

<p align="center">
  <img src="docs/media/palette-rotate-hotter.png" width="320" alt="The palette rotation screen — the hotter rotation's ten levels, each with its four colors, above the edit rotation item and the rotation selector">
  <img src="docs/media/palette-rotation-editor.png" width="320" alt="The rotation editor — a preset slot, its load, save and clear actions, and the ten levels, each with its palette's number and four colors">
</p>
<p align="center"><em>The Palette Rotation Screen and the Rotation Editor</em></p>

<p align="center">
  <img src="docs/media/stats-pal-1.png" width="320" alt="The statistics menu — all-time totals, one branch per mode, and the achievements">
  <img src="docs/media/pieces-all-time.png" width="320" alt="The statistics' pieces page — each of the seven pieces with how many of it have been played, all time">
</p>
<p align="center"><em>The statistics menu and the pieces page.</em></p>

## Download

Binaries for all five targets are on [kirpich.games](https://kirpich.games), which picks the right one for your system, and on the [latest release](https://github.com/etroimcasso/Kirpich/releases/latest):

| Platform | Artifact |
|---|---|
| macOS (Apple Silicon) | `Kirpich-macOS-arm64.dmg` — signed and notarized |
| Windows x64 / ARM64 | `Kirpich-windows-{x64,arm64}.zip` |
| Linux x64 / ARM64 | `Kirpich-linux-{x64,arm64}.zip` |

On first launch, Kirpich asks for a Tetris ROM and extracts the graphics and sound from it. That is the entire setup; subsequent launches start directly.

### Where your files live

Everything Kirpich keeps for you — high scores, settings, controls, your palettes, the extracted assets, and the log — lives in one directory. Normally that is your per-user directory, independent of where the application itself sits:

| Platform | Location |
|---|---|
| macOS | `~/Library/Application Support/Kirpich/Kirpich/` |
| Windows | `%APPDATA%\Kirpich\Kirpich\` |
| Linux | `$XDG_DATA_HOME/Kirpich/Kirpich/` (typically `~/.local/share/Kirpich/Kirpich/`) |

Moving or updating the application leaves your scores and settings in place. Deleting this directory returns Kirpich to a first launch: the ROM prompt reappears and the high-score tables start empty.

### A portable install

Put an empty file named `portable.txt` beside the application, and Kirpich keeps all of those files in a `Kirpich_data` folder beside it instead — on a USB stick, or in whatever folder you unpacked it to — so the whole game travels as one folder:

| Platform | `portable.txt` goes | Your files go |
|---|---|---|
| Windows | beside `Kirpich.exe` | `Kirpich_data\` beside it |
| Linux | beside `Kirpich` | `Kirpich_data/` beside it |
| macOS | beside `Kirpich.app` | `Kirpich_data/` beside the app |

Do it before the first launch and the ROM prompt, the extraction, and every save happen in that folder; Kirpich never creates your per-user directory. Only the file's name matters — its contents are never read. The location has to be writable — on macOS, move the app out of the disk image first. If Kirpich cannot create the folder there, it says so and names the folder rather than starting.

Kirpich does not move anything between the two locations. To take an existing install portable, copy the contents of your per-user directory into the new `Kirpich_data` folder; to go back, delete `portable.txt`. Your operating system may still keep files of its own about the application, such as saved window positions.

## Content and licensing posture

Kirpich distributes no playable copyrighted content: no ROM data, no extracted assets, nothing in any build artifact. The graphics and sound-driver bytes are extracted locally from a Tetris (World, Rev 1) ROM the player legitimately owns, into the player's own directory — their user directory, or their portable folder — where they remain. `.gitignore` bans ROM extensions and extracted content tree-wide, and the packaging step verifies the shipped artifact carries neither. The screenshots above depict the game running against the author's own cartridge and are included for identification. See [`docs/features/asset-acquisition.md`](docs/features/asset-acquisition.md).

## Roadmap

- **Tournaments** — and a standalone server for hosting them.
- **RetroAchievements support** — in their Casual mode.
- **iOS and iPadOS support.**

---

## Architecture

The game logic is ordinary C++: the cartridge's data tables are `constexpr` arrays verified against the ROM, its RAM layouts are structs, its code paths are functions. Nothing simulates the Game Boy's PPU, memory mapper, or interrupt hardware.

Two subsystems are exceptions, and only these two run original machine code on an emulated CPU inside the engine:

- **Piece randomization.** The original routine folds the DMG's divider register, which ticks independently of the program counter; the piece sequence depends on cycle-exact timing and cannot be reproduced by re-implementing the arithmetic.
- **Audio.** The ROM's sound driver programs the audio hardware on a cycle-driven cadence; faithful chiptune output requires running that driver against an emulated audio unit.

### Built on Polyrhythm

Kirpich is a complete consumer of the [Polyrhythm engine](https://github.com/RetroPlusPlus/Polyrhythm). These are the engine surfaces it uses:

| Engine surface | How Kirpich uses it |
|---|---|
| Run loop and timing profile — `RunLoop`, `TimingProfile::GameBoy`, separate simulation and render callbacks, interpolation between ticks | The DMG's 59.7275 Hz simulation rate, decoupled from the display's refresh rate |
| Exit handling — `exitAction` / `exitRequest` | The window's close button, the platform's quit, and the game's own quit all pass through one guard, so quitting mid-round still records the round |
| Platform and windowing — `SdlPlatform`, `WindowedHost`, `EngineConfig`, `Window` | The window's title, size and fullscreen state |
| Display fill — `ScaleMode`, `PixelAspect`, the renderer's `scaleMode` / `pixelAspect`, `fitWindowScale` | Fullscreen at the largest fit or the largest whole multiple, with the handheld's square pixel or a wide one that makes the picture 16:9, applied when the player changes it; a window sized to its picture and stepped down to fit the display |
| Injectable clock — `Clock`, `SteadyClock` | Play time and session time for the statistics, testable against a clock the tests control |
| Declarative renderer — `FrameDrawState`, tile and sprite `DrawLayer`s, `ObjectKey` | Every screen, submitted whole each frame; the cartridge's screens through the two background maps and the object layer, the port's own screens as layers built from components |
| Sprite transforms — flips, quarter-turn `Rotation`, `Transform` | The game's own selector arrow, flipped for a left arrow and stood on end for a page arrow; the ghost piece moved down to where the piece would land |
| Sprite geometry queries — `Sprite::maskShape` | The ghost piece's silhouette, taken from the falling piece's own placed sprites |
| Regions and screen-space effects — `Region`, `ShapePoints`, `ColorFill` | The ghost piece, the palette swatch, the palette editor's color band, and the achievements screen's cursor |
| Atlases and palettes — `loadAtlas`, `uploadPalette`, `updatePalette`, indexed tilesets, object palettes with a see-through entry | The cartridge's art as decoded from the player's ROM, with all eighty color ramps resident at once so switching palettes selects between uploaded handles, and one more set for the player's own palette, recolored in place as they edit it |
| Asset registry and policies — `assetRoot`, `AssetPolicy::Embed` / `LoadFromPath`, build-time embedding | Kirpich's own routines baked into the binary; the player's extracted assets read from disk |
| Application identity and per-user files — `AppIdentity`, `userDataDir`, `UserFiles` | Extracted assets, saves and the log, in the player's own data directory wherever the binary sits |
| Portable install — `PortableInstall`, `portable.txt` | The same files in a folder beside the application when the player places `portable.txt` there |
| Versioned save store — `SaveStore` documents with schema migration | Settings, controls, top scores, statistics, two-player statistics, achievements, and the player profile, each its own document at its own version, migrated forward across releases |
| Conductor, the SM83 virtual machine — `Vm`, routine registration and bindings, `advanceClock` | The piece randomizer and the procedural garbage fill — B-Type's starting rows and C-Type's rising floor — sharing one machine, so the round init's piece draws advance the divider its garbage fill then reads |
| Hosted audio drivers — `AudioLibrary::registerDriver`, `HostedDriverBinding`, `AudioSystem::GB`, `HostedDriver` | The cartridge's own sound driver, running at its original addresses on an emulated audio unit, started by a small routine of Kirpich's own; music and effects are cued through its shared bytes |
| Action-mapped input — `ActionMap`, `ActionSet`, `PadButton`, `ControllerType` | The player's keyboard and controller bindings for the Game Boy's eight buttons, with controller buttons bound by their position on the pad, under the game's own press-edge and auto-repeat logic |
| Input capture — `captureRequest`, `capturedSource`, `CapturedSource` | The controls screen's rebinding: the next key or controller button pressed, bound or not, and the family of the pad it came from |
| Typed text — `Platform::textInput`, `InputState::textEntered` | Every text field and number entry, the top-score name included: the keyboard types while one is being written, and its lettered keys stop acting as buttons |
| Pointer input — `InputState::cursor`, `cursorOnScreen`, `cursorDelta`, `mouseHeld`, `mouseJustPressed`, `MouseButton` | The mouse on every screen outside of play, in the picture's own pixels whatever the window's size |
| Post-process stages — `registerPostProcessStage`, `ScreenSpaceEffect`, a shader's `// @retropp:history` with `sampleHistory` and `historySpan()` | DMG mode as one stage over every frame: its tint, dot grid, shadow, texture, and contrast, and a ghosting trail that fades at the same rate on any display |
| Viewport — `Renderer::viewport`, `ViewportResolution` | The 256 × 144 two-player picture, with the opponent's field beside your own and every other screen centered in it |
| Networking — `net::Link` with `listen` and `dial`, `net::MessageMap`, `net::DatagramSocket`, `net::localAddresses` | Two-player matches and rooms: the link between copies carrying the game's own declared messages, the host relaying every match in a room, and hosts found on the local network |
| Build integration — the engine's CMake target, with SDL3 and SameBoy | One codebase shipping on five platform targets |

### Repository layout

| Path | What it is |
|---|---|
| `src/`, `include/kirpich/` | Port source and public headers |
| `tests/` | GoogleTest suite |
| `engine/` | [Polyrhythm](https://github.com/RetroPlusPlus/Polyrhythm) engine submodule — brings SDL3 and SameBoy with it |
| `assets/gfx/default/`, `assets/audio/default/` | Where a development build reads its extracted assets; contents are generated locally and never committed. A player's extraction goes to the directory beside their save — the per-user one, or the portable folder — not here |
| `docs/` | Design context and feature documentation |
| `tools/` | Development tooling |

The [kaspermeerts/tetris](https://github.com/kaspermeerts/tetris) disassembly is the derivation reference. It is read during development as a sibling checkout outside this repository — it is not a submodule, and the build never depends on it.

### Building

Requires CMake 3.28+, a C++20 compiler (GCC 13+ / Clang 16+ / AppleClang 15+ / MSVC 19.38+), and recursive submodules — `engine/` brings SDL3 and SameBoy with it, and a plain clone without `--recursive` leaves it empty (the build fails at configure time saying so):

```sh
git clone --recursive https://github.com/etroimcasso/Kirpich.git
cd Kirpich
cmake -S . -B build
cmake --build build
ctest --test-dir build
```

The build defaults to a lean Release configuration.

## License

Kirpich is licensed under the [GNU Affero General Public License v3.0](LICENSE) and uses the [Polyrhythm engine](https://github.com/RetroPlusPlus/Polyrhythm), which is licensed under PolyForm Noncommercial, with commercial licensing available.

Tetris is a trademark of Tetris Holding, LLC. This project is unaffiliated with and unendorsed by the trademark holder, distributes no copyrighted content, and requires the user's own ROM.
