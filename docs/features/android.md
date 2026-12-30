# Android support

**Date:** 2026-12-28
**Status:** In progress — the game builds as an Android application, runs on the screen, and is played by touch through on-screen buttons

## Concept

Kirpich on a phone or a tablet: the same program, built as an APK, with the Game Boy's picture filling the screen and a finger doing what the mouse does on the desktop. The engine declares a program once for every platform and, on Android, packages it, so the port's work is what Android changes about a game written for a window and a mouse — the window that is the screen, the pointer that is a finger, the file the system's picker hands back, and the program that is put away and brought back rather than quit.

The request, 2026-12-28: *"I wanna get the controls set up for touch on android in the meantime if we're able to verify it visually on the android emulator."* Networking on Android waits for the engine; two-player play builds and its rows stay live, unverified there.

## What the player gets

- The game installs and starts as an application named Kirpich, the picture filling the screen at the player's scaling, the system bars hidden, the screen turning as the device does.
- The first start asks for the ROM through the system's own file picker, extracts the graphics and the sound driver into the application's files, and goes on to the first-launch question and the copyright screen, as everywhere else.
- The icon editor's **Import Icon** and **Export Icon** open the same picker, offering PNG files, and read or write the file it hands back.
- Every screen outside play takes a finger as it takes the mouse: a tap is a click, the back arrow and the selection screens' arrows are shown from the frame a screen opens.
- The device's keyboard rises while a text field or a number entry is being written — a username, an address, a password, a palette's channel — and goes when it closes.
- On the Display screen, **Fullscreen** reads **On** and is dimmed, **Wndw Size** is dimmed, and **Scaling** and **Aspect** are live and lock as they do fullscreen on the desktop.
- The Game Boy's buttons on the screen while a finger is in use — the D-pad, A and B, Select and Start — below the picture with the device upright and beside it turned, each doing everything its button does: A rotates a piece and confirms a menu.
- **Controls** on the settings screen is dimmed while no controller is connected.
- Putting the program away writes the statistics; bringing it back pauses a one-player round in play, as Start would.

## Design decisions

### The program is declared the engine's way, once

`retropp_add_program(kirpich PACKAGE com.kirpich.kirpich LABEL "Kirpich" SOURCES main.cpp)` replaces `add_executable(kirpich main.cpp)` and reads the same on every platform. The package is the macOS bundle identifier, chosen once and never changed: on Android it names the directory the player's saves and extracted assets live in, `/data/data/com.kirpich.kirpich/files/`, so the same permanence applies. The artifact name `Kirpich`, the port's own lean link and the test runner apply only off Android ([`build-system.md`](build-system.md)).

### The display laws read the fact, not the byte

On the desktop the display laws read `Settings::fullscreen`. On Android the window is the screen — it cannot be sized, and it never leaves fullscreen — so a settings document whose `fullscreen` is off, which every document is until a player turns it on, would draw the picture at whole multiples with the Scaling row locked and a live Fullscreen row that means nothing. The rule that a row that cannot mean anything is dimmed and locked ([`fullscreen-scaling.md`](fullscreen-scaling.md)) is applied: one law, `fullscreenInForce`, says the picture is fullscreen when the player asked for it or when the window is the screen, and every other law reads fullscreen through it. The Fullscreen row reads **On** and locks, the Window Size row locks, the picture fills the screen at `fit` by default, and the setting itself is left as it is, so a document carried between a phone and a desktop means the same on both.

The fact is a constant fixed by the build, `kWindowIsTheScreen`, in a header of such facts (`src/state/platform.h`), and each law takes it as a defaulted last parameter so the suite exercises both answers on any platform. Writing the setting instead was rejected: it would make a phone's document say something the player never chose.

### A finger is the mouse, and it is always here

The engine makes the first finger the pointer: the cursor follows it, the left button is held while it is down, and the cursor stays where it lifted. So every screen that takes the mouse already takes a finger. What a touchscreen lacks is hover — the mouse moving over the picture before it clicks — and every screen draws the back arrow, and the selection screens their arrows, only while the mouse is here, which a finger would not be until the first tap. The request: *"on android, the 'mouse present' UI interfaces should be visible, since the finger touch IS the mouse, basically."* Every such flag in the game goes through two predicates, `mouseHereOnOpening` and `mouseHereNow`, and where the pointer is a finger (`kFingerIsThePointer`, the second fact in the platform header) both answer true, so a screen opens with the mouse here and keeps it there. The right button has no finger; the back arrow and B are the ways back.

### A chosen file is read and written through SDL

Android's picker answers with a `content://` URI, not a path, and the C++ standard library cannot open one; SDL's file functions open a URI on Android and a path everywhere else. So every file the player chooses goes through SDL: the extractor reads the ROM through `SDL_LoadFile`, and the icon editor reads an imported icon through `SDL_LoadFile` and writes an exported one through `SDL_IOFromFile`. These are places the port calls SDL directly where the engine has no opinion, beside the dialog and the fullscreen shortcut. A filter's extension becomes a MIME type on Android, so `gb`, which has none, adds nothing and the picker shows every file — the right outcome for a ROM ([`asset-acquisition.md`](asset-acquisition.md)) — and `png` becomes `image/png`, so the editor's picker offers PNG files. For an export the picker makes the document before it answers, and the URI names it, so `.png` is never added to a URI: that would name another document ([`player-profile.md`](player-profile.md)).

### The Controls row waits for a controller

The controls screen binds a key or a controller button, and a finger is neither: a player with a touchscreen alone who tapped a cell would wait for a press that cannot come, with no way out of the wait. Asked what the screen should do under a finger alone, the answer was to dim the row on Android while no controller is connected. A Bluetooth controller brings the row back, and the screen works as it does anywhere. A keyboard alone leaves it dimmed, since the ruling names the controller. The alternatives — a back arrow that stays through a wait and ends it, or the screen left as it is — were not taken.

### Away and back

Android puts a program away and may end it without the exit guard ever running, so the statistics are written as the program leaves the screen, through the platform's suspend action — cheaply, at the points the game already reaches the disk. Coming back, a one-player round in play is paused exactly as Start pauses it, the round's played time banked up to the moment the program left, so a player who looked away comes back to the pause and the time away is not played time. A two-player round is left alone: its pause is a message to the other copy. Leaving the round running, the engine's default, was the alternative.

### The buttons on the screen

The buttons are the engine's on-screen controls for the Game Boy's picture, at its places and in its default look: *"we're just using the default onscreen controls for now"*. Their places, sizes, colors and art are a design of their own, later. Each Game Boy button is one control — the D-pad's four directions, and the round A and B and the Select and Start pills — and the port's one controls table binds every action a button stands for to its control, beside its key and its controller button, so a control does on the screen what its button does on a pad. The engine's own preset rows, which bind a control to one action, are not used. The controls are not rebindable: the Controls screen rebinds keys and controller buttons. The on-screen Select moves between a field screen's rows as a pad's Select does, since neither types anything.

They are shown while a finger is the active device and hidden while a key or a controller is, the engine's default, so a player who picks up a controller gets the whole screen back. On the desktop they are neither shown nor pressed, and a touchscreen there stays the pointer.

### The room around the picture

The buttons sit in the room beside or below the picture, which is the engine's output canvas: the canvas is the whole screen, with the picture centered on a wide screen and at the top of a tall one. It is the canvas on every platform. Everything the game draws stays in the picture — every layer and the DMG look, which reads the picture's edges — and an object partly past the picture's edge is cut there, as on the handheld. The room holds the buttons alone, over the finished picture and its effects, so the look never tints them, and is black where there are none: on the desktop, where no buttons are drawn, a player sees the picture with bars around it, every pixel as the picture canvas draws it.

### The suite runs on an emulator, and each case expects its platform's answer

The whole suite runs on Android as it does on the desktop: built as its own APK, installed on an emulator by CI and run there, every case in one process. The request: *"What we need now is a CI run for android. The engine has its own that you can base yours on, as it'll end up sharing the toolchain anyway"* — so the job is the engine's own Android job's shape, on the same machine and toolchain.

A case that reads a platform fact through a screen — whether a finger is the pointer, whether the window is the screen — gets that platform's answer, since the facts are fixed by the build. On Android that is the opposite of the desktop's for 67 cases: a screen's back arrow is drawn from its opening, the Display screen's window rows are locked, a document that asks for a window is drawn fullscreen. The ruling: *"make each test expect its platform's answer"*. Each such case reads the fact it depends on and expects what that platform does, so every target checks its own behavior through the real screens. The cases that open the Controls screen wire a connected controller, since on Android the screen waits for one. Two alternatives were set aside: making the facts values a case could set, which would have put a switch into the game for the suite's sake, and skipping the 68 on Android, which would leave Android's own answers unchecked there.
## Implementation details

| Piece | Where |
|---|---|
| The program declaration, the Android defaults | `src/CMakeLists.txt` — `retropp_add_program`, `OUTPUT_NAME` off Android, the lean link off Android, `KIRPICH_DEV_ASSET_ROOT` off on Android; `CMakeLists.txt` — the `android` platform, `-Wno-missing-designated-field-initializers` on Clang 19 and later, `tests/` off Android |
| The platform's facts | `src/state/platform.h` — `kWindowIsTheScreen`, `kFingerIsThePointer`, `kControlsOnTheScreen` |
| The buttons on the screen | `src/systems/controls.{h,cpp}` — `touchSourceFor`, the third source in `actionMapFor`; `src/systems/touch_controls.{h,cpp}` — `touchControlsFor`; `src/main.cpp` — the controls handed to the platform, updated in the tick and drawn last in `submit` ([`../engine/input.md`](../engine/input.md#the-buttons-on-the-screen)) |
| The canvas | `src/main.cpp` — `Canvas::Output` and `PicturePlacement::Auto` on every platform ([`../engine/rendering.md`](../engine/rendering.md#the-host--srcmaincpp)) |
| The display laws | `src/state/settings.h` — `fullscreenInForce`, `windowScaleLocked`, `scalingLocked`, `aspectLocked`; `src/render/display_fill.h` — `drawsWide`, `displayFillFor`; `src/render/screens/display_settings/row_options.h` — `displayRowOptions`, the Fullscreen row |
| The mouse here | `src/systems/back_button.h` — `mouseHereOnOpening`, `mouseHereNow` |
| The Controls row | `src/systems/settings_screen.{h,cpp}` — `controlsRowLocked`, `SettingsWiring::padConnected`, `settingsRowLocked`'s fourth parameter; `src/render/screens/settings/screen.{h,cpp}` — `SettingsScreen`'s `controlsLocked` |
| The files the player chooses | `src/assets/extract.cpp` — `extractFromRom`, through `SDL_LoadFile`; `src/assets/icon_file.cpp` — `readIconFile` through `SDL_LoadFile`, `writeIconFile` through `SDL_IOFromFile`, and `withPngSuffix`, which leaves a URI as it is ([`../engine/player-profile.md`](../engine/player-profile.md#import-and-export)) |
| Away and back | `src/systems/gameplay.{h,cpp}` — `onePlayerRoundInPlay`, `pauseOnePlayerRoundInPlay`; `src/main.cpp` — `platform.suspendAction`, `platform.resumeAction`, the window's chrome hidden and its orientation free where the window is the screen |
| The build on Android | [`../engine/build.md`](../engine/build.md#android) |
| The suite on Android | `tests/CMakeLists.txt` — `com.kirpich.tests` and the row `kirpich-tests.Sweep`; `tests/android/main.cpp`; the CI job `build-android` on an emulator ([`ci.md`](ci.md#android-runs-the-suite-on-an-emulator)) |

## Open questions / future work

- **The buttons' design.** Their places, sizes, colors and art, and whether a player may move them; the engine's defaults stand for now.
- **Shipping.** A signed, versioned APK with an icon, offered as a download, with the packaging check reading the archive's entries. Waits on the engine's release pieces for an APK — a signing identity, a version, an icon. The CI job already builds the APK and runs the suite on an emulator.
- **Two-player play on a device.** Built and live, not verified on Android until the engine's networking is there; an emulator sits behind its own network and cannot be found by a search or dialed from outside.
