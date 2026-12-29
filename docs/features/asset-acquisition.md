# Asset Acquisition

**Date:** 2026-05-14; revised 2026-05-15 (single asset path, no pack system); revised
2026-08-03 (first-start ROM selection replaces the manual tool step); revised 2026-08-07
(graphics extraction implemented); revised 2026-08-17 (the sound driver image joins the
extraction and the presence check); revised 2026-08-19 (extracted assets move to the player's
own data directory); revised 2026-12-28 (the ROM read through SDL, for the content URI Android's picker answers with)
**Status:** Complete — the presence check, the first-start flow, and extraction of both the tile
graphics and the sound driver image

How the game gets the graphics and ROM byte spans it needs, without any copyrighted content
entering this repository or a shipped build.

## Concept

The engine loads tile graphics from one canonical path, `assets/gfx/default/`, and the sound driver
image from `assets/audio/default/sound_driver.bin`. Both are relative to the asset root, which is the
player's own data directory for an installed game and the project tree for a development build — see
"Extracted assets live in the player's own data directory" below. They are populated either by the
extractor (on the player's machine, against a ROM they own) or by manual placement.

**No pack system.** No swappable graphics or audio packs, no pack discovery, no manifest, no
fallback chain. The engine reads the canonical paths or it reports an error.

## Design decisions

### Single path rather than swappable packs

A pack model would bring a registry, a settings UI for pack selection, a manifest schema, and a
fallback resolver. This game has one set of tile graphics and one set of ROM byte spans; that
machinery would carry cost with nothing to spend it on.

**Rejected:** keeping pack infrastructure present but inert ("ships, but only one pack is ever
populated"). Inert infrastructure invites later activation and drifts the project off the decision.
Omitting it entirely is cleaner; re-adding it later, if a real case ever appears, is its own design
exercise.

### Two population routes, one layout

- **Development.** A checked-in setup script (`scripts/setup-dev-assets.{sh,ps1}`) copies graphics
  from the sibling disassembly checkout into `assets/gfx/default/`, and the required ROM byte
  spans into the engine input path. A developer runs it once after cloning. This content is
  ROM-derived and is never shipped.
- **User runtime — first-start ROM selection, in-app.** On a launch that finds the asset paths
  empty, the game itself asks for the ROM: a native file-selection dialog, extraction inside the
  application, the identical layout written to the identical paths, and then the game proceeds.
  There is no manual tool step in the player's experience, and no standalone command-line
  extractor either — the first-start flow covers players, the setup script covers developers,
  and the single canonical asset path leaves a third tool with no consumer.

The engine reads those paths in both cases — there is no development/production branch in the load
path, so a developer's daily run exercises exactly the code a user will.

### Loading through engine surfaces

Tile graphics load through the engine's asset-root and image-loading surfaces; ROM byte spans load
from their fixed input path. No registry, no manifest, no fallback chain.

**No port-side loading wrapper** — settled 2026-08-03 against the engine as it stands. The engine
already models this exact case: its load-from-path policy exists for content that may never be
baked into a binary, image atlases default to it, and the asset root is a runtime base resolved
once at startup and overridable — the project tree during development, the extracted-asset
directory for an installed game. The port sets that root and addresses assets by logical path;
there is nothing left for a wrapper to do. The port-side asset module exists only for the presence
check, which is a different job.

**Extracted assets live in the player's own data directory** — the same one their save file goes in
(`~/Library/Application Support/<org>/<app>`, `%APPDATA%\<org>\<app>`, `$XDG_DATA_HOME/<org>/<app>`),
resolved through the engine's file store rather than composed by hand.

They were originally written beside the executable, which is what the engine's default asset root
resolves to. That was rejected once the consequences were visible:

- **A binary that moves loses its assets.** Two copies of the program in two directories each need
  their own extraction, and each prompts for the ROM again.
- **An installed program often cannot write next to itself.** An application bundle is read-only and
  signed; writing into it is a signature violation where it is possible at all. It rules out ever
  shipping through a store.
- **It is not the player's data.** These files are derived from the player's cartridge and belong
  with their save, not with the program binary. If they uninstall the program, the same rules should
  apply to both.

The per-user directory answers all three, and it is the same path under a sandbox, where the platform
redirects it into the application's container without the program knowing.

**A portable install puts them beside the program after all — when the player asks for it.** A
player asked for a copy of the game that keeps everything it writes in a folder beside itself, so it
can run from a USB stick, and suggested a `portable.txt` beside the program as the switch. The
engine provides exactly that (`EngineConfig::portable`, `retropp::PortableInstall`): with the file
present, every directory the engine resolves for the player — the saves, the files beside them, and
so Kirpich's extracted assets and log — is a `Kirpich_data` folder in the application's directory, beside
the executable on Windows and Linux and beside the bundle on macOS. Kirpich keeps the engine's
default, under which the file is honored, and adds nothing of its own.

None of the three reasons above applies to it, because the player chose it:

- **A moved binary keeps its assets** — the folder travels with it, which is the point.
- **The location has to be writable**, and the player picked it. The folder sits beside a macOS
  bundle, never inside it, so the signature is untouched.
- **The files stay the player's** — in a folder they made portable, not mixed into the program.

The file was chosen over a settings row. A row cannot be reached until after the first start, and by
then the ROM prompt, the extraction and the log have all happened in the per-user directory; the file
works before the first launch, and leaves that directory uncreated.

The extractor writes through that store rather than opening files itself, which gets two properties
for free: directories are created on the way, and each file lands atomically — a crash or a full disk
mid-write leaves the previous file intact rather than a truncated one the loader would accept as
valid.

**Development builds still read the project tree**, so a developer who has run the setup script
exercises the shipped load path against their checkout. That applies only to a binary still inside
that tree; a build copied elsewhere resolves the player's directory like any other. Keeping the dev
path was a deliberate call — the alternative, having developers extract into their own data directory
like a player, removes the last difference between what a developer runs and what a player runs, but
costs the convenience of editing assets in the checkout.

### First-start sequencing — port-side only, no engine modification

When the game starts and required content is absent, it does not stop with an error telling the
player to go and run something. It asks for the ROM and gets on with it — the same first-start
model players already know from Ship of Harkinian and the Zelda 64 recompilation.

An engine-side bootstrap surface was considered and **rejected**: the engine is a library the
port's `main()` drives, and asset loading happens only when the port asks for it, so nothing about
this needs engine involvement, a restart, or any pre-asset engine state. The sequence is plain
port-side control flow:

1. `main()` checks the asset paths for content (`kirpich::assets::checkRequired`).
2. Anything missing → run the flow: show the platform's file-selection dialog, extract from the
   ROM the player chooses, write the layout (`kirpich::assets::ensureAssetsPresent`).
3. Proceed into normal engine construction and asset loading — the same code path every later
   launch takes.

The dialog is SDL's (`SDL_ShowFileDialogWithProperties`, so it can carry a title), which gives each
platform its own native picker. The port calls it directly, through its own `FileDialog`
(`src/assets/file_dialog.{h,cpp}`), which the icon editor's import and export open too; the engine
neither provides nor needs a surface for it.

**Never a silent failure, never placeholder content, never a bundled fallback asset, and never a
bare error message pointing at a tool the player has to go and find.** Text shown during the flow
names what is missing and states plainly that the ROM is only read — never copied, moved, or
altered.

Extraction refuses anything that is not the expected ROM — exact size and SHA1, checked before a
byte is written — and decodes everything in memory before the first file lands, so no failure
leaves a half-populated install. On refusal the message names the expected ROM and states that
nothing was written.

### The distributable ships empty asset directories

The distributable build target empties `assets/gfx/default/` and `assets/audio/default/` before
packaging, retaining the `.gitkeep` placeholders so the structure ships.
`scripts/check-distributable-clean.sh` walks both and fails if either holds anything else.

### Extraction

The extractor is part of the game — `src/assets/extract.{h,cpp}`, called by the first-start flow
with the ROM path the player chose: a filesystem path, or on Android the `content://` URI the system's picker answers with. The file is read through SDL, which opens either, rather than the standard library, which opens only the first. There is no standalone entry point.

- Verifies the size (exactly 32,768 bytes) and the SHA1
  (`74591cc9501af93873f9a5d3eb12da12c0723bbc`) and refuses anything else before writing a byte.
- Decodes the four tile-graphics blocks at the offsets the extraction table records and writes
  the four PNGs to `assets/gfx/default/`.
- Copies the sound driver image — the audio section through the end of the ROM, 7040 bytes —
  to `assets/audio/default/sound_driver.bin`, unchanged.

Every output is prepared in memory before the first file is written, and every run rewrites
every file.

The driver is one span rather than a file per song because it reaches its own data by absolute
address: its music pointer table holds raw addresses into the sequence region, and its effect
tables hold raw addresses of driver routines. The data cannot be separated from the code that
reads it, so the whole region travels together and the audio system places it at the base it
came from.

The extraction table (`kTileGraphics`, `src/data/tile_graphics.h`) is generated from the
disassembly and the ROM; the offsets, the decode, and the file contract are pinned in
[`../contracts/tile-graphics.md`](../contracts/tile-graphics.md), with the working details in
[`../engine/tile-graphics.md`](../engine/tile-graphics.md).

## Implementation details

**Files:**

- `src/assets/presence.{h,cpp}` — the required-asset manifest and the presence check. Not a
  loader: no decode, no renderer, no window, so it runs before anything is constructed.
- `src/assets/first_start.{h,cpp}` — the first-start flow: the sequencing around the extraction
  call, and the wait on the file dialog.
- `src/assets/file_dialog.{h,cpp}` — the file dialog, opened and then polled, shared with the icon
  editor.
- `src/assets/extract.{h,cpp}` — the extractor: the ROM identity gate, the tile decode, the
  sound driver span, and the writes into both asset directories.
- `src/assets/png_writer.{h,cpp}` — the greyscale PNG serialization the extractor saves with, and
  the indexed one the winner pictures and an exported icon are saved with.
- `scripts/setup-dev-assets.sh` — POSIX shell; run once after cloning.
- `scripts/setup-dev-assets.ps1` — Windows equivalent; the same source→destination table.
- `scripts/check-distributable-clean.sh` — fails if anything but `.gitkeep` is in the asset
  directories; the packaging gate.
- `tests/fixtures/tiny_probe.png` — an 8×8 2-bit greyscale PNG authored for this repository and
  derived from nothing, so the load path is tested on every platform with no copyrighted byte and
  no skipped test.
- `tests/test_driver_image.cpp` — the sound driver span, the entry points, the extracted file, and
  the presence requirement. Reads the real ROM and fails loudly when it is absent.
- `assets/gfx/default/.gitkeep` — directory placeholder for tile graphics.
- `assets/audio/default/.gitkeep` — directory placeholder for the sound driver image.

**Constants:**

- Tile-graphics path: `assets/gfx/default/`
- Sound driver path: `assets/audio/default/sound_driver.bin`
- Sound driver span: the audio section's base through the end of the ROM, 7040 bytes
- Expected ROM SHA1: `74591cc9501af93873f9a5d3eb12da12c0723bbc`

## Open questions

- **Pack model.** Explicitly not planned. If a real case for swappable packs ever appears, it is a
  separate design decision with its own amendment to `../DESIGN.md`.

Settled: the sound driver travels as one span at the base it came from, because the driver
addresses its own data absolutely and cannot be split from it.

Settled: extraction rewrites every file on every run. The flow only reaches extraction when
something is missing, so there is nothing worth skipping, and an unconditional rewrite is the
simplest behavior that is honest about what is on disk afterwards.
