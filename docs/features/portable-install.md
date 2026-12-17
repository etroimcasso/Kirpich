# Portable install

**Date:** 2026-11-22
**Status:** Complete

## Concept

A copy of Kirpich that keeps everything it writes in a folder beside itself, so it runs from a USB stick
or any folder it was unpacked to and takes its saves with it. The player turns it on by placing an empty
file named `portable.txt` beside the application. With the file there, the saves, the settings, the
controls, the player profile, the custom palettes and rotations, the statistics and achievements, the
extracted assets and the log all go in a `Kirpich_data` folder beside the application instead of the per-user data directory.

## Design decisions

### The engine does it; Kirpich takes its default

The engine resolves one directory for the player's files (`userDataDir()`), and every store rooted by
default follows it. Its portable install (`EngineConfig::portable`, `retropp::PortableInstall`) changes
that one answer, so Kirpich's three users of it — the log, the save store and the asset root — follow
with no code of their own. Kirpich keeps the default placement: `enabled` off, so an install is portable
only when the player asks, and `allowFile` on, so `portable.txt` is what asks.

A port-side version was worked out first and set aside: it would have resolved its own directory and
rooted its stores explicitly, which leaves every store the engine roots by default somewhere else.

### A file, not a settings row

A settings row was the first idea and was rejected. Kirpich extracts its assets from the player's ROM
at first start, before there is a screen to hold a row, and opens its log before that, so a row could
only take effect after the per-user directory had been created and written. The file works before the
first launch: a portable install's first start — the ROM prompt, the extraction, the first save —
happens entirely in the folder beside the application, and the per-user directory is never created.

Only the file's presence is read; its contents never are.

### Where the folder goes

Beside the application, named `Kirpich_data`: beside the executable on Windows and Linux, beside `Kirpich.app`
on macOS. A macOS bundle is signed as a whole, so the folder sits next to it and never inside it, and the
signature is untouched. `portable.txt` goes in the same directory the folder does.

The `_data` suffix is there because the Linux executable is itself named `Kirpich`: a folder with the bare name would have to stand where the executable already is, so it could never be made and every portable run on Linux would stop at startup. The engine names the folder the same way on every platform.

### A location that cannot take the folder stops the game, and says why

`portable.txt` somewhere the folder cannot be made — a read-only stick, or beside a macOS app still
inside its disk image — ends the run at startup. The engine shows the player an error box naming the
folder and the operating system's reason, and the process exits with a failure status. It does not fall
back to the per-user directory: the player asked for nothing to be written to the machine, so the game
stops rather than writing there. Kirpich adds nothing to this; the engine does it at the first
resolution, which is Kirpich's save store.

### Nothing moves between the two locations

Neither the engine nor Kirpich copies files from the per-user directory into a portable folder or back.
A player taking an existing install portable copies the contents across themselves; removing
`portable.txt` returns the install to the per-user directory, where its old files still are.

### No release ships the file

A release carrying `portable.txt` would make every install portable. The packaged artifacts do not
include it, and nothing in Kirpich writes it.

## Implementation details

- No Kirpich source changes behavior for this. `main()` resolves the save store with
  `retropp::userDataDir(identity)` before `EngineConfig::setActive`, the log with the same call, and the
  asset root with `retropp::UserFiles{}.root()` after it; the engine's default placement honors the file
  at all three.
- A development build still inside its project tree reads its assets from the checkout whatever the
  file says; its saves and log follow the file like any other build's. See
  [`../engine/assets.md`](../engine/assets.md#the-asset-root).
- Guide: [`../engine/assets.md`](../engine/assets.md#the-asset-root). The engine's own page is
  `engine/docs/guide/persistence.md`, "A portable install".

## Open questions / future work

- **A settings row that makes an install portable or not, and moves the files**, would compose from the
  engine's calls; none is planned.
