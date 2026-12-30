# Continuous Integration

**Date:** 2026-12-29
**Status:** Complete

Every push to a `ci/**` branch is built and tested on six self-hosted targets — Linux x64, macOS ARM64, Linux ARM64, Android on an emulator, Windows x64 and Windows ARM64 — and a seventh job runs the parsers' own tests.

## Concept

A branch squashes onto `main` once all seven jobs are green, so `main` holds only source that built and passed on every platform. Each platform runs the whole test suite, and the count of cases each runs is the same: on the desktop one ctest row a case, on Android one row that runs every case on the emulator, whose own count gtest reports.

## Design decisions

### Self-hosted runners

The runners are self-hosted because two things last between runs on a machine that keeps its disk:

1. **The dependencies.** The engine's checkout and what it builds stay on the runner, so the heaviest parts build once and are reused.
2. **The compiler cache.** `ccache` is only effective where its directory survives the run.

### Runner topology

| Target | `runs-on` labels | Compiler | Generator |
|---|---|---|---|
| Linux x64 | `[self-hosted, Linux, X64, beefserve]` | GCC ≥ 13 | Ninja |
| macOS ARM64 | `[self-hosted, macOS, ARM64, ericmacmini]` | Apple Clang | Ninja |
| Linux ARM64 | `[self-hosted, Linux, ARM64, linmac-arm64]` | GCC ≥ 13 | Ninja |
| Android (arm64 emulator) | `[self-hosted, macOS, ARM64, ericmacmini]` | the NDK's Clang | Ninja |
| Windows x64 | `[self-hosted, X64, Windows, Windows_X64]` | ClangCL (VS 2022) | Visual Studio 17 2022, x64 |
| Windows ARM64 | `[self-hosted, ARM64, Windows, WINMACARM64]` | ClangCL (VS 2022 + ARM64 tools) | Visual Studio 17 2022, ARM64 |

Each job is pinned by its machine's **name-label** (the last entry), not just the generic platform/architecture set. Nothing else is registered here today, so the generic labels would be unambiguous — but a runner added later could silently start matching, and a job that lands on the wrong machine is a confusing failure. Pinning costs one label and removes the class.

### The engine submodule is initialized in its own step

Checkout runs without submodules, and the step after it initializes the engine, recursively, because the engine builds SDL3 and SameBoy from submodules of its own:

```sh
git submodule sync --recursive -- engine
git -c "url.https://x-access-token:${ENGINE_PAT}@github.com/.insteadOf=https://github.com/" \
    submodule update --init --recursive -- engine
```

The sync comes first because a submodule's remote is recorded in `.git/modules/<name>/config` when it is first cloned, and `.gitmodules` is not read again: without it, a workspace cloned before a move goes on fetching the old address and reports the pinned commit as one it does not have. The credential is passed with `-c` rather than written to the runner's configuration, so it does not stay on the machine. The engine's repository is public and the step works without it.

A leftover clone can lack the revision a branch records, and the update fails with "Unable to find current revision". The step then removes the module and fetches it whole, once.

### The ARM64 jobs run in sequence

The four ARM64 targets — macOS native, a Linux VM, the Android emulator and a Windows VM — share one Apple Silicon host. That host does not have the memory to run them at once, so the jobs are serialized with `needs:`:

```yaml
build-linux-arm64:
  needs: build-macos
  if: ${{ always() }}

build-android:
  needs: build-linux-arm64
  if: ${{ always() }}

build-windows-arm64:
  needs: build-android
  if: ${{ always() }}
```

macOS runs first (native, no VM overhead). When it finishes — pass *or* fail — the Linux ARM64 job runs, then the Android job, then the Windows ARM64 job.

**All four ARM64 jobs are serial, and Windows ARM64 is last because it is the slowest.** Putting the longest job anywhere but the end would park the shorter ones behind it, so their results — and their artifacts — would arrive later than they need to. Ordering shortest-to-longest gets every result out as early as that job can produce it. This ordering is deliberate: a future change that reshuffles the chain should keep Windows ARM64 at the end.

Two properties are non-negotiable:

1. **`if: ${{ always() }}` on the chained jobs.** Without it, a failure upstream would skip everything downstream, and those targets would go untested. With it every target always runs and always uploads its results. The workflow still fails overall if any test fails; the downstream jobs simply aren't masked by an upstream failure.
2. **Separate jobs, not a matrix.** The x64 targets run in parallel on hosts of their own and don't share the ARM64 host's memory constraint, so they are independent job entries rather than rows in a strategy matrix.

### No test output is ever lost

Every job pipes its test step to a file — `tee` on POSIX, `Tee-Object` on Windows — and uploads it as an artifact with `if: ${{ always() }}`, so output survives a failing run:

```bash
ctest --test-dir "$BUILD_DIR" --output-on-failure 2>&1 \
  | tee "$GITHUB_WORKSPACE/ci-output/<target>-test-results.txt"
```

**Each Unix test step sets `pipefail` explicitly.** The default shell for a `run:` step on Linux and macOS is `bash -e {0}`, which does *not* enable it — only an explicit `shell: bash` gets `-eo pipefail`. Without `set -o pipefail` in the step body, `tee`'s exit code is the pipeline's, and a failing `ctest` reports green. That is precisely the false-green this gate exists to prevent, so the line is written out rather than relied upon:

```yaml
run: |
  set -o pipefail
  ctest --test-dir ... --output-on-failure 2>&1 | tee ci-output/<target>-test-results.txt
```

Windows has no equivalent: `Tee-Object` does not update `$LASTEXITCODE`. The exit code is captured from a `cmd /c` invocation after the pipeline and re-raised:

```powershell
cmd /c "ctest --test-dir ... -C Release --output-on-failure 2>&1" | Tee-Object -FilePath $results
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
```

### The parsers' tests are a job of their own

`parser-tests` runs `python3 -m unittest discover -s tools/asm_parser -p 'test_parse_*.py'` on the Linux x64 machine. The parsers are standard-library Python and are no part of the build, so the job needs neither the engine nor a compiler. The cases that read the disassembly skip, because it is never on a runner.

### Android runs the suite on an emulator

The Android job builds the tree with the NDK into `$GITHUB_WORKSPACE/build-android`, with the SDK, the NDK, the system image and a JDK 21 where the engine's own Android job finds them on the same machine; a missing piece fails the job, naming it. It checks that the game's APK carries no `assets/` entry. The suite is its own APK there, `com.kirpich.tests` (`tests/CMakeLists.txt`), and one ctest row, `kirpich-tests.Sweep`, installs it and runs every case on the emulator; the job appends gtest's own report of the cases, their count and any skipped by name, to its results, which it writes to `ci-output-android/`: it shares the macOS job's workspace on that machine, and the macOS job empties `ci-output/` before its own test step, so neither upload carries the other's file.

The emulator is the job's own, `kirpich_ci_api35` — an arm64 Android 15 image, written on the first run and kept — started with no window and no snapshot on port 5580, and `ANDROID_SERIAL` keeps every `adb` call on it whatever else is running on the machine. The cases that read the ROM find it under the test app's data directory (below), and the job uninstalls the test app and stops the emulator as it ends, pass or fail.

### Every build job uploads its binary

Each of the six build jobs uploads something runnable beside its test results: `linux-kirpich`, `linux-arm64-kirpich`, `windows-kirpich` and `windows-arm64-kirpich` hold the executable, `macos-kirpich` the disk image, built by the same script the release uses, and `android-kirpich` the APK, signed with the build tree's own debug key. An `.app` handed to the upload action directly would arrive as the files under it, with no bundle around them and no executable bit.

The upload sits immediately after the build step rather than at the end of the job, so a red test run still produces a binary to investigate with. It carries `if-no-files-found: error`: where the binary lands is a detail of the build's layout, and a change to it should fail the job rather than upload nothing.

The executable travels alone. SDL3 and SameBoy link statically and the build lays nothing out beside it.

**These artifacts are not distributables**, but they do run. They are built in CI's own development configuration, which bakes the runner's workspace in as a development asset root, and a binary adopts that root only while it is still inside it (`src/assets/asset_root.h`). A downloaded one reads the player's own directory, finds no assets there on a first run, and asks for a ROM. They are unsigned, and what ships is a build of its own ([`distributable-build.md`](distributable-build.md)).

### Trigger — push to `ci/**` only, and nothing from the pull-request family

```yaml
on:
  push:
    branches:
      - 'ci/**'
      - '!ci/release-artifacts-*'
```

**This repository is public and the runners are personal machines. That combination makes a pull-request trigger a way for anyone to run their code on someone's hardware.** Anybody can open a pull request from a fork; a `pull_request` trigger would schedule that fork's code onto the fleet. With push-only triggers, a fork pull request schedules nothing, because only someone who can push to this repository can start a run.

**Do not add `pull_request`, `pull_request_target`, `workflow_run`, or a `push` trigger on `main` without re-adjudicating this.** `workflow_dispatch` is acceptable if a manual run is ever wanted — it requires write access, so the same property holds.

Excluding `main` costs nothing besides: source reaches `main` only by squash-merge from a `ci/**` branch that already ran green, so a run on `main` would rebuild identical source for no new signal. The release branches are excluded because they build distributables in a workflow of their own, which runs no tests.

### One run at a time per branch

```yaml
concurrency:
  group: ${{ github.workflow }}-${{ github.ref }}
  cancel-in-progress: true
```

Each runner has one workspace and one fixed build directory per platform, so two runs on the same branch would fight over both. Superseding the older run makes that impossible.

### A failing test fails the run

`continue-on-error` never appears on a test step. A workflow that reports green while a test fails is worse than no workflow.

### The build lives in the workspace's normal `build/` folder — Windows excepted

- Linux and macOS: `$GITHUB_WORKSPACE/build` — the same `cmake -S . -B build` a developer runs locally. It persists in the runner's own work folder between runs (and across reboots, which `/tmp` does not survive), so builds stay warm.
- Windows: `C:\kirpich-ci-build` — the one exception. A dependency tree nested under `C:\actions-runner\_work\Kirpich\Kirpich\build\...` runs past the 260-character path limit, so Windows builds at a short root path instead.

After every run, each Unix job leaves a staged copy of the **entire build directory** at `/tmp/kirpich-build` — run the game as `/tmp/kirpich-build/Kirpich`, or open `/tmp/kirpich-build/Kirpich.app` on macOS. The Android job, which runs on the macOS machine, stages its tree beside it at `/tmp/kirpich-android-build`. The workspace itself lives under the runner's service account, and `/tmp` is where anyone on the machine can launch the fresh build by hand. It is the whole directory, never just the binary, so everything the build placed beside the executable comes with it. Windows needs no copy: `C:\kirpich-ci-build\Release\Kirpich.exe` is already at an accessible fixed path.

Because the build sits inside the workspace on Unix, those jobs' checkout steps set `clean: false`: the checkout action's default `git clean -ffdx` would delete the persisted `build/` on every run and silently turn every build cold. Windows builds outside the workspace and keeps the default.

Build trees are never cleaned at the end of a run. A run that needs a clean state erases what it must as its first step.

### What the engine asks of a runner

- **ClangCL on Windows.** The vendored emulator core's Windows shims use `#include_next`, which MSVC rejects with C1021. Both Windows jobs configure with the ClangCL toolset.
- **A headless video driver on Linux.** The test steps set `SDL_VIDEODRIVER=offscreen`.

### One provisioning script per OS, not per architecture

Each script detects the architecture at runtime.

- `ci/runner-setup/linux/deps-install.sh` — branches on `uname -m` for `x86_64` vs `aarch64`.
- `ci/runner-setup/macos/deps-install.sh` — Apple Silicon, with detection present so an Intel runner can be added without a rewrite.
- `ci/runner-setup/windows/deps-install.ps1` — branches on `$env:PROCESSOR_ARCHITECTURE`; the ARM64 path additionally installs the ARM64 build tools.

**Rejected: per-architecture directories.** They duplicate most of each script, and adding an architecture would mean copying a whole script rather than adding a branch.

### Provisioned packages

- **Linux** (apt): `build-essential`, CMake ≥ 3.28, `ninja-build`, `git`, `ccache`, `pkg-config`, plus the platform layer's build dependencies (ALSA, PulseAudio, X11 and Wayland headers).
- **macOS** (Homebrew): `cmake`, `ninja`, `ccache`. Audio and video come from the SDK.
- **Windows** (winget): Visual Studio 2022 Build Tools with the C++ workload, CMake, Ninja, Git; ARM64 additionally needs the ARM64 toolchain component. The script verifies each and reports a clear error when one is missing.

### ccache

Wired through a CMake probe on Linux and macOS; MSVC does not integrate with it. Cache size is set per host. Stats are reported at the end of each Linux and macOS job with `continue-on-error: true` — failing to *gather* stats must never fail a job.

### A Windows configure that fails starts over

The Windows runs reuse their build directory, and a cache written by another generator or toolset cannot be reused. When the configure fails, the job removes the whole directory and configures again, once; each fetched dependency keeps a cache of its own, so clearing part of the tree would not be enough.

### Build type

`Release` on every platform: bounded build times, and what is tested is optimized as what ships is.

### The cases that read the ROM

The extractor's cases and the sound's read the ROM, decode it into a scratch directory of their own and compare what comes out with the fixtures. Each runner holds a copy outside the workspace, at one fixed path per platform family — `$HOME/ci-assets/kirpich/tetris.gb` on Linux and macOS, `C:\ci-assets\kirpich\tetris.gb` on Windows. It is never committed, never uploaded and never placed in the workspace, and `.gitignore` bans ROM extensions tree-wide. A case that reads it fails when it is absent, naming the path it looked for, rather than skipping: a skip would report green while verifying nothing. Nothing derived from it leaves the runner. Reading the player's ROM through the file picker is checked by hand on each platform, through the game itself.

On Android the cases run inside the test app, which reads only its own files, so the job copies the runner's ROM into the app's data directory at `ci-assets/kirpich/tetris.gb` after installing it, owned by the app and labeled as the app's own, where the suite's main points `HOME` (`tests/android/main.cpp`). A missing ROM fails that step. The uninstall at the end of the job takes the copy away with everything the cases wrote.

### A runner is left able to reach the file picker

The game asks for a ROM when it finds no assets, through a dialog that is a different implementation on each platform — Cocoa on macOS, the XDG portal over DBus on Linux, the Windows shell dialog — and no unattended job can exercise one. A person checks each, on that machine, with no assets present. So no job may leave extracted assets behind, neither in `assets/gfx/default/` in the checkout nor in the runner account's own Kirpich data directory: with either populated the picker never opens, and the check becomes impossible. The Android job never installs the game on its emulator, only the test app, which it uninstalls.

## Implementation details

- `.github/workflows/ci.yml` — seven jobs: `build-linux`, `parser-tests`, `build-macos`, `build-windows-msvc`, `build-linux-arm64`, `build-android` and `build-windows-arm64`.
- `tests/CMakeLists.txt`, `tests/android/main.cpp` — the suite as an Android program: its APK, the files it carries, its device row and its main.
- `ci/runner-setup/linux/deps-install.sh`, `ci/runner-setup/macos/deps-install.sh`, `ci/runner-setup/windows/deps-install.ps1` — provisioning, one script per platform family.
- `CMakeLists.txt` — the `ccache` probe.
- `.github/workflows/release-artifacts.yml` — the release builds, which are [`distributable-build.md`](distributable-build.md)'s.

## Open questions / future work

- **A sanitizer job.** A `Debug` build with address and undefined-behavior sanitizers on Linux x64.
- **An extraction job**, which would read each runner's ROM and compare what is decoded across platforms.
