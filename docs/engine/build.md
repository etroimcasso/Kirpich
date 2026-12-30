# Build & consume

How Kirpich is put together, what the targets are, and how to build, run, and test it.

## Requirements

- **CMake 3.28+** and a generator; Ninja is what the project is developed against.
- **A C++20 compiler.** The build enforces floors and fails at configure time below them:
  GCC 13, Clang 16, AppleClang 15, MSVC 19.38 (Visual Studio 2022 17.8).
- **Git**, with submodules — the engine is one, and it has its own nested.

`ccache` is used automatically if it is on `PATH` (not on MSVC, which it does not integrate
with).

An Android build adds the Android SDK with its NDK, build tools and platform, a JDK 17 or later, and a device or an emulator to install on — [Android](#android) below.

## First build

```sh
git submodule update --init --recursive
cmake -S . -B build -G Ninja
cmake --build build --parallel
ctest --test-dir build
```

The submodule step is not optional: configure fails with an explicit message if
`engine/CMakeLists.txt` is absent, because a missing engine otherwise surfaces as a wall of
unrelated errors.

To run the game you also need its graphics, which do not come with the source — see
[assets.md](assets.md). With the disassembly checked out beside this repository:

```sh
scripts/setup-dev-assets.sh
./build/Kirpich                             # macOS: open build/Kirpich.app
```

## Targets

| Target | What it is |
|---|---|
| `kirpich-lib` | Static library holding everything except `main()`. Links `retropp::engine` and `spdlog::spdlog_header_only` publicly, so anything linking it sees both surfaces. Consumers must whole-archive it — see [Linking `kirpich-lib`](#linking-kirpich-lib). |
| `kirpich` | The program: `main.cpp` plus `kirpich-lib`. An executable named `Kirpich` on macOS, Windows and Linux; on Android the shared library SDL's activity loads, `libkirpich.so`, packaged as an APK ([Android](#android)). |
| `kirpich-tests` | GoogleTest runner, registered with CTest: one row a case on the desktop. On Android it is its own APK, `com.kirpich.tests`, and one row, `kirpich-tests.Sweep`, that runs every case on the connected device or emulator ([Android](#android)). |

`main()` is deliberately kept out of the library so the tests can link the whole port
without pulling in a second entry point.

### Linking `kirpich-lib`

**Both consumers whole-archive it**, and anything new that links it must too:

```cmake
target_link_libraries(<target> PRIVATE "$<LINK_LIBRARY:WHOLE_ARCHIVE,kirpich-lib>")
```

The library carries the virtual-machine routines that are baked into the binary at build time. They
are registered by a generated translation unit whose entire content is a static initializer, and
nothing references it — so under a normal archive link the linker discards that object and every
baked routine with it. The program then falls back to reading the `.asm` from the asset root, which
succeeds inside a source tree and throws anywhere else, aborting at startup on the first routine
registration.

`tests/test_embedded_routines.cpp` is the guard: it points the asset root at an empty directory and
registers both routines, so it fails if they are ever pruned again. The test binary links the same
way the executable does for exactly that reason — a suite linked differently could not catch a
linkage defect in the program.

This is a workaround for engine behaviour and is expected to come out; both call sites say so.

Test sources are globbed with `CONFIGURE_DEPENDS`, so **adding a `.cpp` under `tests/`
requires no CMake edit** — it is picked up on the next build. Cases register with CTest
individually via `gtest_discover_tests`, which is why `ctest` lists them by name rather than
as one opaque binary.

## Build options

| Option | Default | Effect |
|---|---|---|
| `KIRPICH_DEV_ASSET_ROOT` | `ON`; `OFF` on Android | Defines `KIRPICH_PROJECT_ROOT` to the source directory, which `main()` uses to resolve the asset root to the project tree — for a binary still inside that tree. Turn it **off for a distributable**: the definition disappears and every build resolves the per-user data directory, which is where a player's extracted assets live either way. Off by default on Android, where the project tree cannot be reached from the device and its path does not belong in the APK. |
| `BUILD_TESTING` | `ON` | Standard CTest option. Off skips the `tests/` subdirectory entirely. |

`CMAKE_BUILD_TYPE` defaults to `Release` when neither it nor a multi-config generator sets
one, so an unconfigured build is optimized rather than an unoptimized debug build.

`compile_commands.json` is always exported, for clangd and IDE include resolution.

## The application's icon

The icon has two sources in `app-icon/`: `Kirpich.icon`, an Icon Composer document, and `kirpich-icon.png`, the same icon as a 1024 × 1024 picture. `scripts/make-app-icons.sh` makes each desktop platform's icon from them, and the build uses what it made, so building needs nothing beyond the requirements above:

| Platform | What the script makes | How the build uses it |
|---|---|---|
| macOS | `app-icon/macos/Assets.car` and `Kirpich.icns`, from `Kirpich.icon` through actool | both in `Kirpich.app/Contents/Resources`, named by `CFBundleIconName` and `CFBundleIconFile` in `cmake/KirpichBundleInfo.plist.in`: macOS 26 and later draw the icon from `Assets.car`, earlier releases read `Kirpich.icns` |
| Windows | `app-icon/windows/kirpich.ico`, the picture at 16, 24, 32, 48, 64, 128 and 256 pixels | `app-icon/windows/kirpich.rc` in the executable's sources makes it the first icon resource, which Explorer shows for the file and SDL gives the window and the taskbar |
| Linux | `app-icon/linux/kirpich-window-icon.png`, the picture at 256 pixels | baked into the binary and set on the window at startup (`src/main.cpp`, `src/assets/window_icon.h`), since an executable carries no icon there |

Android has none: the engine's APK takes no icon yet, so the launcher shows the system's default.

To change the icon, replace the two sources, run the script on a Mac with Xcode installed — actool comes with Xcode, not with the command line tools — and commit what it changes:

```sh
scripts/make-app-icons.sh
```

On Linux the bake reads the program's own sources, `main.cpp`, and is run on Linux alone (`retropp_autoembed_assets(kirpich)` in `src/CMakeLists.txt`); its `registerData` call, with `AssetPolicy::Embed`, is behind the same `__linux__` test. Running the bake over `kirpich-lib` instead would also copy beside the binary the graphics its atlases load from the player's files. `setWindowIcon` decodes the picture with the engine's PNG decoder and sets it through `SDL_SetWindowIcon`; a picture that cannot be read, or a desktop that refuses it, is logged and the window goes on without one. It is never called on macOS, where it would replace the Dock's icon while the game runs.

```cpp
namespace kirpich::assets {                                    // src/assets/window_icon.h

struct WindowIcon {                                            // defaulted ==
    int                       width  = 0;
    int                       height = 0;
    std::vector<std::uint8_t> rgba;                            // SDL_PIXELFORMAT_RGBA32, rows from the top
};

std::optional<WindowIcon> windowIconFromPng(std::span<const std::uint8_t> png);   // truecolor or paletted
bool                      setWindowIcon(SDL_Window*, std::span<const std::uint8_t> png);   // false logged

}
```

`windowIconFromPng` reads a truecolor PNG, with or without alpha and 16-bit channels by their high byte, or a paletted one through its palette and the palette's alphas; it answers nothing for bytes that are not a PNG, for a grayscale PNG and for an index past the palette.

## Android

Android is a configure of the same tree under the NDK's toolchain file, run from macOS or Linux into a build directory of its own. The machine needs the Android SDK with an NDK, the build tools and a platform, a JDK 17 or later, and `adb` with a device or an emulator; the engine's own guide covers setting them up (`engine/docs/guide/environment-setup.md`, its Android section).

```sh
# SDK is the Android SDK root, e.g. ~/Library/Android/sdk
cmake -S . -B build-android -G Ninja \
  -DCMAKE_TOOLCHAIN_FILE="$SDK/ndk/<version>/build/cmake/android.toolchain.cmake" \
  -DANDROID_ABI=arm64-v8a -DANDROID_PLATFORM=24 -DANDROID_HOME="$SDK"
cmake --build build-android
```

`JAVA_HOME` names the JDK when more than one is installed. The configure prints `kirpich: platform = android`, and the build writes `build-android/android/kirpich.apk`, signed with the build tree's own debug key, holding `lib/arm64-v8a/libkirpich.so` and no `assets/` entry: the graphics come out of the player's ROM on the device, as everywhere else. Two targets reach a connected device or a running emulator:

```sh
cmake --build build-android --target install-kirpich   # adb install -r
cmake --build build-android --target start-kirpich     # starts the activity
```

The program is declared with the engine's `retropp_add_program` (`src/CMakeLists.txt`), which is `add_executable` on the desktop and the library plus the APK on Android. Its package is `com.kirpich.kirpich`, the identifier the macOS bundle carries; on Android it names the directory the player's saves and extracted assets live in, `/data/data/com.kirpich.kirpich/files/` ([assets.md](assets.md#the-asset-root)). The artifact name `Kirpich` is not applied on Android, where the activity loads the library by the target's name, and the lean link is the engine's there: no debug information in Release, an export list of the names the activity resolves, and a strip of everything else.

What differs on Android, and where each is described:

- **The window is the screen.** The picture fills it at the player's scaling, the Fullscreen and Window Size rows are locked, and every display law reads the picture as fullscreen whatever the stored setting says — [settings.md](settings.md#the-values).
- **The pointer is a finger.** The first finger on the screen is the mouse: every screen that takes the mouse takes it, and shows what it shows while the mouse is over the picture from the frame it opens — [input.md](input.md#the-pointer).
- **The ROM comes back as a content URI**, which the extractor reads through SDL — [assets.md](assets.md#the-dialog).
- **The Controls row is locked while no controller is connected** — [settings.md](settings.md#rows-and-pages).
- **Leaving the screen writes the statistics, and coming back pauses a one-player round** — [statistics.md](statistics.md#where-each-call-is-wired), [gameplay.md](gameplay.md#pausing).
- **The development asset root is off** — the option above.
- **The suite runs on the device**, as below.

A Release build writes its log into the app's files, `/data/data/com.kirpich.kirpich/files/kirpich.log`, which `adb root` reads on an emulator and nothing reads on a device; a Debug configure keeps the console logger, and the port's lines appear in `adb logcat -s stdout:* stderr:* retropp:*` beside the engine's. A ROM reaches an emulator with `adb push <rom> /sdcard/Download/`, where the picker finds it.

The suite builds as `build-android/android/kirpich-tests.apk`, the package `com.kirpich.tests`, carrying `tests/fixtures/`, `src/vm/` and `app-icon/linux/` in its assets for the cases that read them; its main (`tests/android/main.cpp`) unpacks them into `/data/data/com.kirpich.tests/unpacked/` before the first case and points `HOME` at `/data/data/com.kirpich.tests`. The cases that read the ROM look for it under `HOME` at `ci-assets/kirpich/tetris.gb`, so on an emulator the ROM goes into the app's data directory after an install, owned by the app and carrying its data directory's SELinux label:

```sh
adb install -r build-android/android/kirpich-tests.apk
adb root && adb wait-for-device
DATA=/data/data/com.kirpich.tests
adb shell mkdir -p $DATA/ci-assets/kirpich
adb push <rom> $DATA/ci-assets/kirpich/tetris.gb
adb shell chown -R $(adb shell stat -c %u:%g $DATA) $DATA/ci-assets
adb shell chcon -R $(adb shell stat -c %C $DATA) $DATA/ci-assets
ctest --test-dir build-android --output-on-failure
adb uninstall com.kirpich.tests                     # takes the ROM's copy away with it
```

ctest's one row reinstalls the APK, keeping its data, starts it, and reads its output from the system log into `build-android/android/logs/kirpich-tests.Sweep.log`, where gtest's own report of the cases is: their count, each failure and each skipped case by name. Running the row takes CMake 3.29 or later, and with more than one device attached `ANDROID_SERIAL` names the one.

## Dependencies

| Dependency | How it arrives |
|---|---|
| Polyrhythm engine | `engine/` git submodule, `add_subdirectory` |
| SDL3 | Transitively, from the engine (`engine/third_party/sdl`) |
| SameBoy | Transitively, from the engine (`engine/third_party/sameboy`) |
| spdlog | `FetchContent`, v1.15.3, header-only |
| GoogleTest | `FetchContent`, v1.15.2, gmock off |

**Kirpich must never declare SDL3 itself.** It arrives through the engine, and a second
provider of the `SDL3::SDL3` target is a configure-time error. The port may *call* SDL
directly where the engine has no opinion — the file dialog in `src/assets/file_dialog.cpp`,
which the first-start ROM picker and the icon editor's import and export open, the fullscreen
chord in `src/main.cpp`, which reads the keyboard's state and watches SDL's events for the window's
fullscreen changes, and the ROM read in `src/assets/extract.cpp`, which opens the file the dialog hands back — a path, or on Android a content URI — through SDL — but declaring it is a different thing and stays banned.

On Windows, build with **ClangCL**: SameBoy's Windows shims use `#include_next`, which MSVC
rejects.

## Logging

spdlog, used directly — there is no port-side logging wrapper, and the engine provides no
logging surface. Call `spdlog::info` / `warn` / `error` where you need them.

## Layout

```
src/
  main.cpp          entry point: asset root, first-start flow, then the engine
  engine.{h,cpp}    the port's top-level object
  assets/           required-asset manifest, presence check, first-start flow
tests/              GoogleTest cases; fixtures/ holds test assets
tools/              port-time tooling (parsers, the ROM extractor)
scripts/            developer and packaging scripts, and the icon's (make-app-icons.sh)
app-icon/           the application's icon: its two sources and each platform's form of it
assets/gfx/default/ canonical graphics location; contents gitignored
engine/             Polyrhythm submodule
docs/               these pages, plus features/ and contracts/
```

## Warnings

`-Wall -Wextra -Wpedantic` on GCC and Clang; `/W4 /permissive-` plus `/Zc:__cplusplus` on
MSVC, which otherwise reports `__cplusplus` as `199711L` regardless of the standard in
force.

Port sources build warning-free, and that is the standard to hold. The engine and its
vendored third-party trees produce their own warnings; those are not yours to fix from here.

Clang 19 and later raise `-Wmissing-designated-field-initializers` under `-Wextra` for a designated initializer that leaves a defaulted field unnamed, which the port's initializers do on purpose: they name the fields that matter and leave the engine's defaulted ones to their defaults. That one warning is turned off where a compiler raises it; the NDK's Clang is one, so the standard holds on Android too.
