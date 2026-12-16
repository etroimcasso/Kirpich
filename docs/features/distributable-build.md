# Distributable Build

**Date:** 2026-12-15
**Status:** Complete — the binary is lean, the shipping gate checks it, and every platform packages into a container a person downloads

How a shippable Kirpich artifact is produced: a lean binary, empty asset directories, and no copyrighted or ROM-derived byte anywhere in it. This document records the design; the build itself is in [`build-system.md`](build-system.md), and the asset side is in [`asset-acquisition.md`](asset-acquisition.md).

## Concept

A distributable is the game binary plus its tooling and documentation — nothing derived from the ROM. Two properties define it and both are non-negotiable:

- **No copyrighted content.** Graphics and the VM's byte spans come from the player's own ROM at runtime; none of them ship. The asset directories ship as empty structure.
- **Lean.** The binary is optimized and stripped of what nothing needs at runtime. An unoptimized or unstripped shipped binary is a defect, not a neutral default.

Both properties are enforced by things that exist: the binary is built lean, and the gate checks both the asset directories and the binary itself.

## What a person downloads

Every platform ships a container, never a bare executable, which on Linux would arrive without its executable bit unless the archive carries permissions.

| Platform | Artifact | Contains |
|---|---|---|
| Linux x64 / ARM64 | `Kirpich-linux-{x64,arm64}.zip` | a folder of the same name, holding `Kirpich` |
| Windows x64 / ARM64 | `Kirpich-windows-{x64,arm64}.zip` | a folder of the same name, holding `Kirpich.exe` |
| macOS ARM64 | `Kirpich-macOS-arm64.dmg` | `Kirpich.app`, signed, notarized and stapled |

One folder inside each archive, so unzipping into a download directory never scatters files.

**The Linux archives are made by `zip(1)` and by nothing else.** A release archive has to record the Unix permission bits, and the alternatives — Python's `zipfile`, the tar-based paths — do not; an archive that looks fine and produces a file the player has to `chmod +x` is worse than a build that stopped. `scripts/package-linux-zip.sh` refuses to substitute one, then extracts its own archive and tests the extracted file, so what is uploaded is proven rather than assumed. Windows has no permission bits to lose and uses `Compress-Archive`.

macOS is not zipped: the disk image is already a container, and it is signed and notarized in its own right so the download opens clean rather than only the app inside it.

## Design decisions

### No copyrighted content ships — enforced, not trusted

The asset directories carry only their `.gitkeep` placeholder in a shipped build. A packaging gate refuses any artifact that carries more:

`scripts/check-distributable-clean.sh` exits non-zero if either asset directory is missing, if anything but `.gitkeep` sits anywhere under `assets/`, or if the ROM itself — recognized by its size and its SHA-1, not by its name — is anywhere in the tree. It runs against a staging tree, and takes the binary to check as an optional second argument:

```sh
scripts/check-distributable-clean.sh /path/to/staged/package
scripts/check-distributable-clean.sh /path/to/staged/package /path/to/Kirpich.app
```

With no argument it checks the working tree, which is *expected to fail* for a developer who has run the setup script — that failure is the gate proving it can tell a populated tree from a clean one, not a problem to fix. `.gitignore` bans ROM extensions tree-wide as a second line of defense, so a ROM cannot be committed even by accident.

The release workflow's Linux and macOS jobs run the gate on the tree they stage, with the binary they built, before they package it. The Windows jobs put nothing but the executable in their archive, and search its bytes for the build machine's own path.

### The gate checks the binary, and does not take the build's word for it

A build configured with `KIRPICH_DEV_ASSET_ROOT` on bakes its own source tree's path into the executable, and a binary carrying that path looks for assets in a directory that exists on one machine in the world. Turning the option off is what prevents it; the gate is what confirms it happened.

It confirms it by reading the paths out of the binary and refusing any that lead to a source tree — recognized by holding both `CMakeLists.txt` and `src/main.cpp`. That catches a binary built from any checkout, not just the one being packaged, and it reports the offending path rather than a verdict. A binary the gate cannot find or cannot read is a failure too, not a step quietly skipped: a package whose binary was never checked has not been checked.

This is the one property neither the compiler nor the test suite can observe. A binary that resolves its assets against the machine that built it passes every test, on that machine.

### The asset root flips to the player's own data directory

A development build resolves the asset root to the project tree so a developer exercises the shipped load path against real files in their checkout. A distributable build turns `KIRPICH_DEV_ASSET_ROOT` **off** at configure time: `KIRPICH_PROJECT_ROOT` is then undefined, and every build resolves the player's directory — the same one the save file goes in, and where the runtime extractor writes on a player's machine. That is the per-user data directory, or the `Kirpich_data` folder beside the application when the player has put a `portable.txt` there; no distributable ships that file.

The option is the switch between the two postures, but it is not the only thing that decides: the project tree applies only to a binary still inside it, so even a development build that has been copied elsewhere resolves the player's directory. There is no development branch in the load path itself. Full mechanics in [`asset-acquisition.md`](asset-acquisition.md).

### The binary is lean in every build that is not a Debug build

On top of the `Release` default that every build already gets ([`build-system.md`](build-system.md)), the linker drops what nothing reaches and the symbol table comes off:

- **Apple (`ld`):** `-Wl,-dead_strip` at link, then `strip -x`, which keeps the global symbols and drops the local ones.
- **GNU / LLVM (`ld`):** `-ffunction-sections -fdata-sections` at compile, `-Wl,--gc-sections` at link, then a symbol strip.
- **MSVC:** nothing added. Its release link already drops unreferenced code (`/OPT:REF /OPT:ICF`) and puts symbols in a separate `.pdb` rather than in the executable.

**This applies to every non-Debug build, not only to a packaged one.** The binary a continuous integration job uploads is the binary a player would run, so a leanness that only switched on inside a packaging path would leave the artifact people actually get built the fat way and never exercised the lean way. A Debug build keeps all of it.

What the two do to one macOS arm64 `Release` build:

| | Without | With |
|---|---|---|
| Size | 4 610 296 B | 3 733 448 B (−19%) |
| Symbols | 13 816 | 3 443 (−75%) |

**The bundle is signed after the strip, and has to be.** Apple silicon will not run an unsigned binary at all, so the linker ad-hoc signs every build — and the strip then edits the binary, which invalidates that signature. A bundle's signature also has to cover its `Info.plist` and seal its resources, which a linker signature over the executable alone never does. Left that way macOS calls the app **damaged** and refuses to open it, which is worse than unsigned: a player can wave an unsigned app past Gatekeeper with right-click → Open, and cannot do anything at all with a broken signature. So the build signs the bundle last, ad-hoc, and verifies it.

Ad-hoc is a signature with no identity behind it — enough to run, not enough for another machine to trust a download. A downloaded ad-hoc-signed app is still refused by Gatekeeper until it is signed with a Developer ID and notarized, which is the release's job.

The strip has to coexist with the routine bake, and does. Each baked SM83 routine's registry is anchored by an `extern "C"` symbol the engine names undefined at link time, which makes it a root the dead strip keeps and a global symbol `strip -x` does not touch; all three anchors are present in the stripped binary. `nm` on the built executable piped through `grep retropp_routine_` is the check, and `tests/test_embedded_routines.cpp` is the guard that the routines still register.

### macOS ships a disk image

`scripts/make-macos-dmg.sh` builds it: the app and a symlink to `/Applications`, compressed read-only. That is how a Mac application is distributed and it is what someone can actually open.

**Both the continuous-integration job and the release build the image with this same script**, so what gets tested and what gets shipped differ only by the signature and the notarization ticket. The script signs nothing — a development build has nothing to sign with, and the release signs the image after the script has produced it.

An archive was the alternative and is worse in two ways: it arrives as a folder of files rather than something to drag, and anything but `ditto` drops the bundle's symlinks and its executable bit on the way through. Handing a `.app` to GitHub's upload-artifact action has the same problem for a sharper reason — it uploads the *files under* a directory, so the bundle arrives with no wrapper at all.

### One workflow assembles every distributable

`.github/workflows/release-artifacts.yml` builds all five, each on its own platform, and uploads exactly those five files. It runs when a `ci/release-artifacts-<version>` branch is pushed, or when it is started by hand, and it runs no tests.

- **The version is checked first.** The branch name ends in the version it ships, and a job that every other job waits on refuses a branch whose version is not the one in `CMakeLists.txt`, so a mislabeled artifact cannot be built.
- **Every job configures its own build**, with `KIRPICH_DEV_ASSET_ROOT=OFF` and the tests left out, in a directory apart from the one continuous integration keeps.
- **macOS refuses to produce less than a finished download.** The app is signed with a Developer ID and the hardened runtime, notarized and stapled, and then the disk image is. The app is assessed as a downloader's Mac will assess it, and both tickets are validated. A missing credential fails the job.
- **Each archive is opened again before it is uploaded.** The Linux script tests the extracted executable; the Windows jobs test that the expanded folder holds it.

Packaging is a script for each platform rather than CMake's CPack, which gives exact control over what the tree holds.

## Implementation details

- `.github/workflows/release-artifacts.yml` — the version guard and the five jobs that build, check, package and upload.
- `scripts/check-distributable-clean.sh` — the packaging gate; POSIX shell, exits non-zero on ROM-derived content, on the ROM itself, and on a binary carrying a development asset root.
- `scripts/package-linux-zip.sh` — the Linux archive, made with `zip(1)`, extracted again and tested.
- `scripts/make-macos-dmg.sh` — the disk image, built by the same script in continuous integration and in the release.
- The lean link and strip configuration, and `KIRPICH_DEV_ASSET_ROOT`, in `src/CMakeLists.txt`. With the option off, the asset root is the player's own directory, beside their save — per-user, or portable.
- `.gitignore`'s ROM-extension bans — the backstop against committing ROM-derived bytes.

## Open questions / future work

- **An icon**, on any platform, and a `.desktop` entry to carry it on Linux.
- **Windows signing.** The executables are unsigned, so SmartScreen warns the first time one is run.
- **Link-time optimization and a size-oriented optimization level**, to be measured against the numbers above.
