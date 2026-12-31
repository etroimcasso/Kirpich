# Application icon

**Date:** 2026-12-30
**Status:** In progress — macOS, Windows and Linux show the icon; Android waits for the engine

## Concept

Kirpich's own icon on every desktop: a wall of the Game Boy's greens with a letter in its bricks and the last brick still to set. The request, 2026-12-30: *"I want the app to have an icon now lol, this one is fine for now"*, with the icon drawn as an Icon Composer document, a 1024 × 1024 picture of it and its layered artwork.

## What the player gets

- **macOS:** the icon in the Finder, the Dock and Launchpad, from the bundle's `Kirpich.icns`.
- **Windows:** the icon on `Kirpich.exe` in Explorer, on the window and in the taskbar.
- **Linux:** the icon on the window, which is what the desktop shows in its taskbar and window switcher.
- **Android:** not yet. The launcher shows the system's default icon until the engine can give an APK one.

## Design decisions

### Two sources, each platform's own form

The icon has two sources in `app-icon/`: `Kirpich.icon`, the Icon Composer document with a solid fill and three layers (the wall, the letter and the last brick), and `kirpich-icon.png`, the 1024 × 1024 picture. Each platform takes an icon its own way, and the icon reaches each in that way: macOS a `.icns` compiled from the document, Windows an icon resource in the executable, Linux a picture set on the window. The layered artwork stays outside the repository; the build uses neither it nor anything it could make that the two sources do not.

### Made once, and what is made is committed

The macOS `.icns` is compiled from the document by Apple's actool, which ships with Xcode and not with the command line tools. actool also writes an asset catalog, `Assets.car`, from which macOS 26 draws the icon with its glass; at 1.4 MB, most of it two flat 1024-pixel pictures, it is left out, and the bundle carries the `.icns` alone. Asked where it should run, the answer was to run it once and commit what it makes. `scripts/make-app-icons.sh` makes every platform's icon from the two sources on a Mac with Xcode, and the build uses what it made, so a build of Kirpich needs only CMake and a compiler on every platform. Compiling the document on every macOS build was the alternative, and would have required Xcode on every Mac that builds the game, the CI machine included.

### Linux gives the window its icon

An executable carries no icon on Linux: the desktop shows the icon the window is given. Asked how Linux should get one before the engine can set it, the answer was to call SDL directly. At startup the game decodes a 256 × 256 picture baked into the binary and sets it with `SDL_SetWindowIcon`, one of the places the port calls SDL where the engine has no opinion. Waiting for the engine, with no icon on Linux meanwhile, was the alternative. It is Linux alone: on macOS a window icon would replace the Dock's icon with the flat picture while the game runs, and on Windows SDL gives the window the executable's icon already.

### The engine's icon, later

*"make a request to the engine for an icon mechanism. We'll switch to that when it lands"*. The engine declares a program on every platform and packages it on Android, but takes no icon yet. When it does, Kirpich declares its icon there and the bundle resources, the Windows resource and the Linux window icon go.

## Implementation details

| Piece | Where |
|---|---|
| The sources | `app-icon/Kirpich.icon`, `app-icon/kirpich-icon.png` |
| Making each platform's icon | `scripts/make-app-icons.sh` — `app-icon/macos/Kirpich.icns` through actool, `app-icon/windows/kirpich.ico` at 16 to 256 pixels and `app-icon/linux/kirpich-window-icon.png` at 256 through sips |
| macOS | `src/CMakeLists.txt` — `Kirpich.icns` in the bundle's `Resources`; `cmake/KirpichBundleInfo.plist.in` — `CFBundleIconFile`, `Kirpich` |
| Windows | `app-icon/windows/kirpich.rc`, in the executable's sources |
| Linux | `src/main.cpp` — the picture registered with `AssetPolicy::Embed` and set on the window; `src/assets/window_icon.{h,cpp}` — `windowIconFromPng`, `setWindowIcon`; `src/CMakeLists.txt` — the bake over the program's own sources on Linux alone ([`../engine/build.md`](../engine/build.md#the-applications-icon)) |
| Tests | `tests/test_window_icon.cpp` — the committed picture, and how a PNG becomes the window's pixels |

## Open questions / future work

- **Android's icon**, when the engine can give an APK one. Which art it shows is open: the Icon Composer document's layers could be an adaptive icon's foreground and background.
- **The engine's icon** on the desktop, replacing the three platforms' own pieces here.
