# Assets

Kirpich ships with no graphics and no sound. Both are derived from the Game Boy Tetris ROM,
so they are never committed and never distributed — the player supplies them from a copy of
the game they own, and the game reads what it needs out of it on first launch.

This page covers the code that makes that work: the manifest of what is required, the check
that runs at startup, the flow that acquires the files when they are absent, the file dialog that
flow shares with the icon editor, and the gate that keeps them out of a packaged build.

## The model

There are two canonical locations, and two routes that populate them:

| Location | Holds |
|---|---|
| `assets/gfx/default/` | the four graphics PNGs |
| `assets/audio/default/` | `sound_driver.bin`, the game's sound driver image |

- **Development.** `scripts/setup-dev-assets.sh` (or `.ps1` on Windows) copies what it can
  out of the sibling disassembly checkout.
- **Player.** The first-start flow asks for a ROM and extracts everything from it.

Both routes write the same files under the same logical paths, and both are read by the same
code — there is no development branch in the load path, so a developer's daily run exercises
exactly what a player's install does.

What differs is the root those logical paths hang off, and only that: the development route
writes into the project tree, and a player's extraction goes to the directory their saves are in —
their per-user data directory, or the portable folder beside the application.
[The asset root](#the-asset-root) is where that is decided.

The two directories under `assets/` in the repository serve the development route. Each is
committed as an empty placeholder (`.gitkeep`) and its contents are gitignored; a player's install
never has them, because a player's files are never in the program's own directory — a portable
install keeps them in a `Kirpich_data` folder beside it.

## Asset paths are literals at their use sites — there is no path constant anywhere

This is the engine's rule, and it covers **every** asset family the engine ingests —
atlases, map PNGs, palette images, audio, VM routine `.asm` files — not only graphics. The
engine's build scan reads path literals (and `AssetPolicy::…` tokens) textually out of the
source at each ingest call to decide what to bake into the binary versus copy beside it. A
path stored in a named binding — a `constexpr` constant, a `LiteralPath` variable, a
`string_view`, a table — is invisible to that scan. So a path is written out as a string
literal at every point of use, and nowhere else. The engine guide is the authority:
`engine/docs/guide/assets-and-embedding.md`.

Concretely, in this codebase:

- Every future load site spells its own path inline: `loadAtlas("assets/gfx/default/font.png", …)`.
- The presence check (`src/assets/presence.cpp`) writes each required path as a literal at
  its own check call. There is no manifest array to import.
- A path known only at runtime — the player's ROM from the file picker — never appears at an
  engine load call. The extractor opens and reads that file itself.

**To add a required file:** add a `checkOne(result, "<logical path>")` line in
`checkRequired()`, then add the same literal to the expected-order assertion in
`tests/test_asset_presence.cpp` — that test is the drift alarm between the check and the
suite, and it stays red until both agree. If the file is ROM-derived, also confirm its
directory is one the distributable guard walks (see
[Keeping ROM-derived bytes out of a build](#keeping-rom-derived-bytes-out-of-a-build)).

## The presence check

```cpp
namespace kirpich::assets {

struct PresenceResult {
    std::vector<std::string> missing;   // logical paths, in manifest order
    bool complete() const noexcept;     // true when nothing is missing
};

PresenceResult checkRequired();
std::string    missingAssetsMessage(const PresenceResult& result);

}
```

`checkRequired()` tests each required path for existence against the current asset root and
returns whatever is absent, in reporting order. It **does not open, decode, or validate**
anything — a zero-byte file counts as present. It touches no renderer and needs no window,
which is what lets it run before anything is constructed. Its resolution is a plain join
against `retropp::assetRoot()` — the engine's public runtime base, which is the prescribed
route for a name that is not sitting at an engine load call.

`missingAssetsMessage()` renders the player-facing text: what is missing, and that Kirpich
is about to ask for the ROM. It never tells the player to go and run a tool.

## The asset root

Logical paths resolve against the engine's asset root, `retropp::assetRoot()`. Kirpich sets the
root once, in `main()`'s `configureAssetRoot()`, and it resolves to one of two places.

**A player's assets live in the player's directory** — `retropp::UserFiles{}.root()`, which is
the same directory the save file goes in. They are the player's own files, extracted from their own
cartridge, and they belong with their save rather than with the program. Which directory that is,
is the engine's to answer (`userDataDir()`), and Kirpich follows it at all three places it needs
one — the log, the save store and the asset root — without naming either location itself:

| | Directory |
|---|---|
| Normally | the per-user data directory: `~/Library/Application Support/Kirpich/Kirpich/` on macOS, `%APPDATA%\Kirpich\Kirpich\` on Windows, `$XDG_DATA_HOME/Kirpich/Kirpich/` on Linux |
| With `portable.txt` beside the application | `Kirpich_data/` beside the application: beside the executable on Windows and Linux, beside `Kirpich.app` on macOS |
| On Android | the application's own files directory, `/data/data/com.kirpich.kirpich/files/`, reached through the package identifier |

The per-user directory is the same wherever the binary itself sits, so a copy in a downloads
folder and a copy in an applications folder read the same extracted assets, and a program
installed somewhere read-only can still extract.

**A portable install is the player's choice, made with a file.** Kirpich takes the engine's
default `EngineConfig::portable` (`retropp::PortableInstall` — `enabled` off, `allowFile` on), so
an empty `portable.txt` in the application's directory moves every file Kirpich keeps into the
`Kirpich_data` folder beside it. The `_data` keeps the folder's name apart from the Linux executable, which is named `Kirpich` and sits in the same directory. Only the file's presence is read. No release ships it, and Kirpich never
writes it or moves files between the two locations. The settings document is read before
`EngineConfig::setActive`, through `retropp::userDataDir(identity)`; that form follows the file too,
because the engine's default placement allows it before the config is published.

A portable run never asks the platform for the per-user directory, so it creates nothing there —
which is what lets the first start of a portable install, ROM prompt and extraction included,
happen entirely in the folder beside the application.

A portable install is a desktop arrangement. On Android the application's directory is read-only and holds no `portable.txt`, so every file is in the files directory above.

**A development build reads its project tree instead**, so a developer who has run
`scripts/setup-dev-assets` exercises the shipped load path against the files in their checkout.
`KIRPICH_PROJECT_ROOT` is defined by the build when `KIRPICH_DEV_ASSET_ROOT` is on (the default —
see [build.md](build.md)).

That tree only applies to a binary **still inside it**:

```cpp
if (const auto devRoot = kirpich::assets::developmentAssetRoot(here, root)) {
    retropp::setAssetRoot(*devRoot);
    return;
}
```

`developmentAssetRoot` (`src/assets/asset_root.h`) answers the project root when the executable's
directory is inside it, and nothing otherwise — compared per path component, so a sibling
directory whose name merely begins with the project's does not count. A binary copied elsewhere
falls through to the player's directory like any other.

The project tree decides the asset root only. A `portable.txt` beside a development build still
moves its saves and its log into the `Kirpich_data` folder beside it, while its assets keep coming from
the checkout. The inside-the-tree check is what keeps a development build copied to another machine
from reading assets a player would never see, or extracting into a directory unrelated to where it is
running.

If the player's directory cannot be resolved — an identity the engine never published, or a
platform that cannot answer — `configureAssetRoot` logs it and leaves the engine's own default in
place, which is the executable's directory.

A portable folder that cannot be created — `portable.txt` on a read-only stick, or beside a macOS
app still inside its disk image — ends the run before any of this. The engine refuses at the first
resolution, which in Kirpich is the save store in `main()`: it shows the player an error box naming
the folder and the operating system's reason, and exits with a failure status. It never falls back to
the per-user directory.

Call `setAssetRoot` from `main()` and nowhere else — not from library code, and never at
namespace scope, where the ordering against the engine's own startup is not defined. The
engine's loaders apply the root themselves; the only port code that joins against
`assetRoot()` by hand is the presence check and the extractor, whose names are not at an engine
load call.

## The first-start flow

`src/assets/first_start.h`:

```cpp
namespace kirpich::assets {

std::optional<std::filesystem::path> promptForRom();

bool ensureAssetsPresent(const std::function<void(const std::string&)>& report);

}
```

The extraction call the sequence makes — `extractFromRom` and its `ExtractionResult` — lives in
`src/assets/extract.h` and has its own page, [tile-graphics.md](tile-graphics.md).

`ensureAssetsPresent` is the whole sequence, and `main()` calls it before constructing
anything:

```cpp
const bool ready = kirpich::assets::ensureAssetsPresent(
    [](const std::string& text) { spdlog::warn("{}", text); });
if (!ready) {
    return EXIT_FAILURE;
}
```

It checks; returns `true` immediately if everything is there; otherwise reports what is
missing, prompts for a ROM, extracts, and **re-runs the check against the disk** rather than
trusting the extractor's return value. It returns `false` if the player cancels, if
extraction fails, or if the files still are not there afterwards.

Right after it, `main()` calls `kirpich::assets::ensureWinnerPicturesPresent()`
(`src/assets/winner_pictures.h`), which makes the big winner's three shoulders pictures from the
extracted gameplay sheet, and Mario's raised hand and Luigi's raised arm from the extracted
link-cable sheet, each when it is missing. They are no part of the presence check and nothing waits on them: one
that cannot be made is logged and left missing
([player-profile.md](player-profile.md#the-winners-shoulders)).

Everything the caller should show the player arrives through `report`, one call per message.
`main()` routes it to the log, since there is no window yet; a caller with a window could show it
instead, with no change here.

### The dialog

`promptForRom()` shows the platform's native file dialog, titled *Locate your Game Boy Tetris ROM*
and listing `Game Boy ROM` (`gb`) and `All files`, and blocks until the player chooses or cancels,
returning `std::nullopt` on cancel or on failure to open a dialog, which it logs with SDL's reason.
It blocks because nothing else is running yet: there is no window and no run loop.

The dialog itself is `FileDialog` (`src/assets/file_dialog.h`), which the icon editor's
`import icon` and `export icon` open too ([player-profile.md](player-profile.md#import-and-export)).
SDL answers a dialog later, perhaps on another thread, so `FileDialog` is opened and then polled:

```cpp
namespace kirpich::assets {

struct FileFilter {
    std::string name;      // what the dialog lists
    std::string pattern;   // SDL's form: `png`, `gb;gbc`, or `*` for every file
};

enum class FileDialogEnd : std::uint8_t { CHOSEN, CANCELLED, FAILED };

struct FileDialogAnswer {
    FileDialogEnd         end = FileDialogEnd::CANCELLED;
    std::filesystem::path path;    // CHOSEN: the file — a filesystem path; on Android a content URI
    std::string           error;   // FAILED: SDL's reason, or empty when it gave none
};

class FileDialog {
public:
    bool openToRead(std::string_view title, std::span<const FileFilter> filters, SDL_Window* window);
    bool openToWrite(std::string_view title, std::span<const FileFilter> filters, SDL_Window* window);
    bool busy() const noexcept;                   // up: opened, and not yet ended
    std::optional<FileDialogAnswer> poll();       // the answer, once, when the dialog has ended
};

}
```

`window` is the window the dialog belongs to, or null for one with no window over it; the icon
editor passes `platform.sdlWindow()`, and the first-start picker, with no window yet, null. The
platform's dialog proposes its own folder and, for a file to write, its own name. An open answers
whether it opened a dialog: one at a time, so it does nothing and answers `false` while one is up.
A dialog SDL cannot show still counts as opened, and answers `FAILED` on the next poll. An answer
nobody read is dropped by the next open, and a `FileDialog` destroyed while the platform's window
is still up is safe: the answer arrives and is thrown away. The path is read from SDL's UTF-8, so a
name with letters outside ASCII survives on Windows too.

On Android the dialog is the system's document picker. A filter is turned into a MIME type by its extension, so `gb`, which has none, adds nothing and `*` shows every file, which is what a ROM wants, and `png` becomes `image/png`; the title is not shown. For a file to write, the picker makes the document before it answers. The answer is a `content://` URI — text the C++ standard library cannot open — so whatever reads or writes a chosen file goes through SDL: the extraction ([Extraction](#extraction)) and the icon editor's import and export ([player-profile.md](player-profile.md#import-and-export)).

`FileDialogEnd` keeps the three ways a dialog can end apart because SDL reports a failure and a
cancellation through the same callback, and telling a player whose dialog broke that they declined
to pick a file would be worse than saying nothing.

`promptForRom` waits on its dialog in a loop of its own:

```cpp
FileDialog dialog;
dialog.openToRead("Locate your Game Boy Tetris ROM", filters, nullptr);
std::optional<FileDialogAnswer> answer = dialog.poll();
while (!answer) {
    SDL_PumpEvents();
    SDL_Delay(10);
    answer = dialog.poll();
}
```

The dialog requires SDL's dialog subsystem, which the engine leaves off by default. Kirpich
opts in from its own `CMakeLists.txt` before `add_subdirectory(engine)`:

```cmake
set(SDL_DIALOG ON CACHE BOOL "" FORCE)
```

Without that line SDL links a dummy backend and the call fails with *"SDL not built with
dialog support"* — so if the dialog ever stops appearing, check this option first.

Three things about it constrain how it can be used:

- **Main thread only.** SDL requires it, and the answer may arrive on a different thread
  than the one that opened the dialog; `FileDialog` hands it across under a lock.
- **Opening one initializes SDL video and leaves it up.** A dialog is a platform window, so video
  has to be running; SDL refcounts the request, so asking for it is safe either way. It is
  deliberately not torn down afterwards — the panel's completion handler is still unwinding
  when the callback returns, and quitting the subsystem underneath it hangs the process on
  macOS. Video belongs to the engine from there on regardless.
- **Events have to be pumped while it is up.** This is required rather than polite: the
  portal-based dialogs on Linux run over DBus and never complete without it. `promptForRom`
  pumps in its loop; inside the run loop the engine pumps every frame, so the icon editor polls
  once a frame and pumps nothing itself. Never wait on a dialog inside the run loop: the frame
  would stop.

### Extraction

`extractFromRom` (`src/assets/extract.h`) identifies the ROM — exact size and SHA1, refusing
anything else before a byte is written — then produces every required file. It prepares all of
them in memory first, so a failure partway cannot leave a half-populated install, and every run
rewrites every file. Its messages are player-facing in both directions: what was written and
where, or why the file was refused and that nothing was written. It reads the file through `SDL_LoadFile`, which takes the path as UTF-8 and opens what the dialog hands back on every platform — a filesystem path, or on Android a content URI; a refusal names the path as it was given.

Two kinds of output come out of one pass:

- **The four graphics.** Each block is decoded and serialized as a greyscale PNG. The extraction
  table, the decode, the PNG serialization, and how to regenerate the table are on
  [tile-graphics.md](tile-graphics.md); the behavioral specification both population routes
  share is [`../contracts/tile-graphics.md`](../contracts/tile-graphics.md).
- **The sound driver image.** `soundDriverImage()` returns a view of the ROM span the driver
  occupies, and those bytes are copied out unchanged — the machine that runs the driver wants
  exactly what the cartridge held, so there is nothing to decode.

```cpp
namespace kirpich::assets {

inline constexpr std::size_t kSoundDriverImageBase;   // the audio section's base
inline constexpr std::size_t kSoundDriverImageEnd;    // the end of the ROM
inline constexpr std::size_t kSoundDriverImageSize;   // 7040 bytes
inline constexpr std::size_t kSoundDriverTickEntry;   // run once per frame
inline constexpr std::size_t kSoundDriverInitEntry;   // run once at start

std::span<const std::uint8_t> soundDriverImage(std::span<const std::uint8_t> rom);

}
```

The image is a single span rather than one file per song, because the driver reaches its own
data by absolute address: its music pointer table holds raw addresses into the sequence region,
and its effect tables hold raw addresses of driver routines. Separating the data from the code
that reads it would only work if every piece were placed back at the address it came from, so
the span carries all of it. The unused padding between the driver's last data and its two entry
trampolines is inert — the driver never executes or reads it.

## Loading

There is no port-side loading wrapper, and adding one would be a mistake. The engine already
models this exact case: its `LoadFromPath` policy exists for content that may never be baked
into a binary, image atlases default to that policy, and the asset root is a runtime base
that a development build and an installed game point at different places. Kirpich sets the
root and addresses assets by logical path; there is nothing left for a wrapper to do.

`src/assets/` holds the presence check, the acquisition flow and what it is built from - the
asset root, the extractor, the PNG writer and the file dialog - and the files the game makes for
itself: the winner pictures and the icon as a PNG. None of it loads an asset into the engine, and
it stays that way.

## Keeping ROM-derived bytes out of a build

`scripts/check-distributable-clean.sh` walks every directory that holds ROM-derived content —
`assets/gfx/default/` and `assets/audio/default/` — and exits non-zero if either holds anything
but `.gitkeep`. A new ROM-derived directory is added to the loop at the top of the script:

```
scripts/check-distributable-clean.sh /path/to/staged/package
```

With no argument it checks this working tree — which is *expected to fail* for a developer
who has run the setup script. That is the check demonstrating it can tell the two states
apart, not a problem to fix.

The directories it walks are the development route's. A player's extraction goes to their own
data directory and never near a package, so what this guards against is a package staged out of
a tree that has been populated for development — which is the realistic accident, and the reason
the check runs against the staged output rather than the source.

## Testing without copyrighted bytes

The real graphics are gitignored and absent from CI, so no test may depend on them. Tests
use `tests/fixtures/tiny_probe.png` instead — an 8×8 2-bit greyscale PNG authored for this
repository and derived from nothing, where pixel (x, y) has sample value `(x + y) % 4`. It
is the same encoding family as the real assets, so it exercises the same decode path. The
presence check is existence-only, so the same probe stands in for any required file
regardless of its real format — the sound driver image included.

`tests/test_asset_presence.cpp` points the asset root at a scratch directory, populates it
with whatever subset a case needs, and asserts exactly which paths come back missing. The
root is restored afterwards; it is process-global state, so a test that sets it must put it
back.

It also checks that every required path is one the file store will accept and resolves *inside*
the store's own directory. The store refuses a name that could escape it, and allows separators so
a name can express a tree — which is what these paths need, and what the save store deliberately
refuses. That property is the extractor's dependency on the store; if it ever tightened, extraction
would fail on a player's first launch and nothing else here would see it.

`tests/test_driver_image.cpp` covers the driver span itself. It reads the real ROM — resolved
from the CI provisioning path, then the development sibling — and fails loudly when neither is
present, because a missing ROM is a provisioning failure rather than a reason to skip. It
extracts into a scratch root, never the real asset tree.

This is why there is no skip-if-absent test anywhere in this area: a skipped test reports
green while verifying nothing.
