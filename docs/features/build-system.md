# Build System

**Date:** 2026-05-15; documented 2026-08-04; revised 2026-12-28 (the Android build)
**Status:** Delivered — extended as new source lands

The CMake project that compiles the port, its dependencies, and its tests across macOS, Linux,
and Windows. This document records the design decisions behind the build; the how-to-build and
how-to-modify guide lives in [`../engine/build.md`](../engine/build.md).

## Concept

One CMake project (`kirpich`, C++20) produces three targets — a static library holding all port
code except `main()`, the game executable, and a GoogleTest runner — and pulls its dependencies in
two ways: the Polyrhythm engine as a git submodule, and spdlog and GoogleTest via `FetchContent`.
Ninja is the generator the project is developed against; CMake 3.28 is the floor. The same project configures for Android under the NDK's toolchain file, where the executable becomes the library an APK carries.

The build is deliberately plain. It leans on CMake and the engine's own build for everything they
already do well, and adds only the few decisions below where a default would have been wrong.

## Design decisions

### The library / executable split

Port code lives in a static library, `kirpich-lib`, with `main.cpp` deliberately excluded. The
executable `kirpich` is `main.cpp` linked against that library, and the test runner links the same
library. Keeping the entry point out of the library is what lets the tests exercise the whole port
without a second `main()` colliding at link time.

`kirpich-lib` links `retropp::engine` **publicly**, so anything that links the library sees the
engine surface transitively. That is the intended boundary: the port is a consumer of the engine,
and the engine is the platform layer for every target that builds on the port.

### Release is the default build type, never an empty one

An unconfigured CMake build leaves `CMAKE_BUILD_TYPE` empty, which produces an unoptimized binary
with no optimization flags at all. The project forces `Release` when neither a build type nor a
multi-config generator has set one, so the default build a contributor gets is optimized rather
than an accidental debug build. A debug build is an explicit, temporary opt-in
(`-DCMAKE_BUILD_TYPE=Debug`), never the default. Optimization is only half of a lean artifact: a
non-Debug build also dead-strips at link and strips its symbol table, which
[`distributable-build.md`](distributable-build.md) owns and measures.

### Executables land at the build root

Targets are defined in `src/`, and left alone CMake mirrors that subdirectory into the build tree,
so the game would build to `build/src/Kirpich` — a surprising place to look for it. Setting
`CMAKE_RUNTIME_OUTPUT_DIRECTORY` to the build root puts the executable where anyone running a
normal build expects it: `build/Kirpich`, and `build/Kirpich.app` on macOS.

### The artifact is a game, not a terminal program

The CMake target is `kirpich`; what it produces is `Kirpich`. On macOS it is an application bundle
(`MACOSX_BUNDLE`, identifier `com.kirpich.kirpich`, `cmake/KirpichBundleInfo.plist.in`), and on
Windows it links against the windows subsystem (`WIN32_EXECUTABLE` with `/ENTRY:mainCRTStartup`,
since the engine handles SDL's entry point and the game keeps a plain `main()`). Both exist for the
same reason: each platform decides from the build what kind of program this is, and the default on
each is a terminal program — one gets handed to Terminal.app when double-clicked, the other is given
a console window. Linux needs neither; an ELF executable launched from a desktop opens no terminal.

### Compiler floors fail at configure time, with a reason

The port uses C++20 features that older toolchains implement incompletely, so the build checks the
compiler and version at configure time and stops with a named floor rather than failing deep in a
compile with a confusing error: GCC 13, Clang 16, AppleClang 15, MSVC 19.38 (Visual Studio 2022
17.8). A contributor on an old compiler learns why immediately.

### Warning-free port sources are the standard

`-Wall -Wextra -Wpedantic` on GCC and Clang; `/W4 /permissive-` on MSVC, plus `/Zc:__cplusplus`
because MSVC otherwise reports `__cplusplus` as `199711L` regardless of the standard in force. Port
sources build clean under these, and that is the bar held going forward. The engine and its
vendored third-party trees emit their own warnings; those are not the port's to fix.

Clang 19 and later raise `-Wmissing-designated-field-initializers` under `-Wextra` for a designated initializer that leaves a defaulted field unnamed. The port's initializers do that on purpose — they name the fields that matter and leave the engine's defaulted ones to their defaults — and spelling every defaulted field would be churn against the engine's own aggregate defaults, so that one warning is turned off where a compiler raises it. The NDK's Clang 19 raised it 290 times across 69 port files before; with the flag the Android build carries no warning from a port source.

### The program is declared once, for every platform

The game is declared with the engine's `retropp_add_program(kirpich PACKAGE com.kirpich.kirpich LABEL "Kirpich" SOURCES main.cpp)` rather than `add_executable`. On macOS, Windows and Linux it is the executable it always was; on Android it is the shared library SDL's activity loads, linked with the engine's entry and export list, stripped, and packaged as an APK with install and start targets beside it. The package is the macOS bundle identifier, so one identity names the player's files on every platform, and on Android it names the directory they live in. Three things follow from the declaration: the artifact name `Kirpich` applies only off Android, where the activity loads the library by the target's name; the port's own dead strip and symbol strip apply only off Android, where the engine's declaration already makes the library lean; and the platform detection checks `ANDROID` before `UNIX`, which the NDK's toolchain also sets. The test runner is declared the same way on Android, as its own APK, `com.kirpich.tests`: `gtest_discover_tests` runs the binary on the build machine to list its cases, which an Android build cannot, so there the suite is one ctest row, `kirpich-tests.Sweep`, that installs the APK on the connected device or emulator and runs every case there. The files the cases read from the checkout — `tests/fixtures/` and the routines' sources in `src/vm/` — ride in its assets, and its main (`tests/android/main.cpp`) unpacks them before the first case.

### The engine is a guarded submodule, and the port never declares SDL3

The engine is brought in with `add_subdirectory(engine)` behind a guard that checks for
`engine/CMakeLists.txt` and stops with an explicit "run `git submodule update --init --recursive`"
message when it is missing — otherwise a fresh clone without submodules fails as a wall of
unrelated errors. SDL3 and SameBoy arrive as the engine's own nested submodules; the port declares
neither. A second provider of the `SDL3::SDL3` target is a configure-time error, which enforces the
consumer boundary structurally rather than by convention.

The one place the port asks the engine's build for something is the SDL dialog subsystem: the
engine leaves it off by default, and the first-start ROM picker needs it, so the port sets
`SDL_DIALOG ON` **before** `add_subdirectory(engine)` so the engine's non-forcing default does not
win. Rationale for the picker itself is in [`asset-acquisition.md`](asset-acquisition.md).

### spdlog and GoogleTest via FetchContent; SDL3 conspicuously not

`cmake/Dependencies.cmake` fetches spdlog (header-only) and GoogleTest (gmock off, shared CRT on
for Windows MSVC compatibility), both pinned to explicit tags. SDL3 is **not** declared there, with
a comment saying why: it comes transitively from the engine, and declaring it here would be the
configure-time double-provider error above.

### Test sources are globbed

`tests/CMakeLists.txt` globs `*.cpp` with `CONFIGURE_DEPENDS`, so adding a test file requires no
CMake edit — it is picked up on the next build. Cases register with CTest individually through
`gtest_discover_tests`, so `ctest` lists them by name rather than as one opaque binary. On Android the suite is one row that runs every case on the device, and gtest's report of them is in `build-android/android/logs/kirpich-tests.Sweep.log`.

### ccache and compile_commands.json, for free where they help

`ccache` is wired as the compiler launcher automatically when it is found on `PATH`, on every
toolchain except MSVC, which it does not integrate with. `compile_commands.json` is always
exported for clangd and IDE include resolution. Neither changes what is built; both make the daily
loop faster or the editor smarter at no cost.

### The development asset-root toggle

`KIRPICH_DEV_ASSET_ROOT` (on by default) defines `KIRPICH_PROJECT_ROOT` to the source directory, so
a development build resolves game assets to the project tree and exercises the shipped load path
against the files the setup script wrote. It applies only to a binary still inside that tree;
everything else resolves the player's own data directory, which is where a distributable reads and
writes. A distributable build turns the option off. The toggle is a build-system control but its
behavior belongs to the asset story; see [`asset-acquisition.md`](asset-acquisition.md) and
[`distributable-build.md`](distributable-build.md). It is off by default on Android, where the project tree cannot be reached from the device and its path does not belong in the APK.

## Implementation details

**Files:**

- `CMakeLists.txt` — project setup, C++ standard, Release default, executable output directory,
  platform detection (Android before UNIX), compiler floors, warning flags (the Clang 19 one off), ccache, `compile_commands.json`, the engine
  submodule guard and `SDL_DIALOG` opt-in, then `src/` and `tests/`.
- `cmake/Dependencies.cmake` — spdlog and GoogleTest via `FetchContent`; SDL3 deliberately absent.
- `src/CMakeLists.txt` — `kirpich-lib` (static, `main.cpp` excluded), the `kirpich` program declared
  with `retropp_add_program`, the `KIRPICH_DEV_ASSET_ROOT` option (off on Android), and the dead-strip and symbol-strip configuration a non-Debug
  desktop build carries.
- `tests/CMakeLists.txt` — globbed GoogleTest runner registered with CTest; on Android its APK, the files it carries, and its one device row.
- `tests/android/main.cpp` — the suite's main on Android: `--env` arguments, `HOME`, and the files unpacked from the APK.

**Targets:** `kirpich-lib` (static library), `kirpich` (executable), `kirpich-tests` (test runner).

The build compiles clean and the test suite passes on all six supported targets — Linux x64,
macOS ARM64, Linux ARM64, Android (`arm64-v8a`, API 24, built from macOS and run on an emulator), Windows x64, and Windows ARM64. See [`ci.md`](ci.md) and, for Android by hand, [`../engine/build.md`](../engine/build.md#android). The APK is not yet a download.

## Open questions

- **A packaging / install target.** The build produces a runnable binary in the build tree but has
  no `install` or packaging step yet. That is the subject of
  [`distributable-build.md`](distributable-build.md), which also owns the dead-strip and symbol-strip
  configuration every non-Debug build now carries.
- **A sanitizer configuration.** A `Debug` build with address and undefined-behavior sanitizers is
  worth adding once there is meaningful game code to exercise. Noted in [`ci.md`](ci.md) as well.
