# The DMG look

How Kirpich draws the original handheld's screen over its picture: one custom post-process stage that gives the frame the LCD's green, its ghosting, its contrast and its dot grid, set by the player's settings.

| Piece | Where |
|---|---|
| The stage | `src/shaders/dmg_mode.frag.hlsl` |
| The registration, the effect, the contrast and the evaluation grid | `src/render/dmg_mode.h` / `.cpp` |
| The settings and their bytes | `Settings::dmg` in `src/state/settings.h` — see [settings.md](settings.md#the-values) |
| The screen that sets them, with its preview | `src/render/screens/dmg_screen/` — see [The screen](#the-screen) |
| The piece the preview slides | `src/render/components/sliding_piece.h` / `.cpp` |
| The palette held to the handheld's green | `paletteLocked` and `paletteIndexOf` in `src/state/settings.h` — see [The palette lock](#the-palette-lock) |
| The notes on the settings screen | `src/render/components/dmg_note.h` and `dmg_tint_note.h`, placed by `src/render/settings_overlay.h` |
| Where the host registers it, submits it and sets the grid | `src/main.cpp` |
| The build scan that compiles the stage | `retropp_autocompile_shaders(kirpich-lib)` in `src/CMakeLists.txt` |

## What it draws

The look has three parts and a wheel:

- **The tint** maps every color onto the handheld's four greens by brightness, so whatever palette the game is drawn through comes out green. With the tint off, the picture keeps the palette it was drawn in and the rest of the look applies to that.
- **The ghosting** blends each frame with what the panel showed the tick before, so anything that moves leaves a fading trail, the lag of the original liquid crystal.
- **The grid** darkens the gaps between the Game Boy's pixels, the dot matrix of the panel.
- **The contrast** is the handheld's wheel: from the middle of its range the picture washes out toward its lightest tone or darkens toward its darkest.

Which parts are drawn is `DmgMode::enabled` (`DmgEnabled`, `src/state/settings.h`):

| `enabled` | Draws |
|---|---|
| `OFF` | nothing — the frame carries no stage |
| `ALL` | every part |
| `CUSTOM` | the parts in `DmgMode::custom` |

```cpp
[[nodiscard]] constexpr DmgParts dmgPartsSelected(const Settings&) noexcept;  // every part at ALL, custom otherwise
[[nodiscard]] constexpr DmgParts dmgPartsDrawn(const Settings&) noexcept;     // none at OFF, selected otherwise
[[nodiscard]] constexpr bool     dmgCustomOffered(const Settings&) noexcept;  // custom != every part on
```

`custom` is kept while the look is `OFF` or `ALL`. `CUSTOM` is offered only while `custom` differs from every part on, which is what `ALL` already draws. The contrast applies at `ALL` and `CUSTOM` alike and is no part of the choice between them. The look is `OFF` by default, with every custom part on and the contrast at 5.

## The stage — `src/shaders/dmg_mode.frag.hlsl`

A fragment written to the engine's custom-stage contract (the engine's `docs/guide/rendering.md`, § Custom shader stages and § History). The engine prepends its preamble, which supplies `sampleSource(uv)`, `sampleHistory(uv)` and the viewport's size as `uViewportW` / `uViewportH`. The file declares that it reads its own previous frame with one comment line:

```hlsl
// @retropp:history
```

Its parameters are its own cbuffer at `b1, space3`, every field a `float` or `float4`:

```hlsl
cbuffer Params : register(b1, space3) {
    float  tintOn;            // 1 maps the picture onto the four greens below; 0 leaves its colors
    float  ghostPersistence;  // the share of last tick's picture in this one; 0 is no ghosting
    float  gridStrength;      // how dark the gaps between pixels are drawn; 0 is no grid
    float  contrast;          // the panel's bias: below 0 toward the lightest tone, above 0 toward the darkest
    float4 tintDarkest;       // the handheld's four greens, darkest first, as 0-1 color
    float4 tintDark;
    float4 tintLight;
    float4 tintLightest;
};
```

The build reflects these eight names onto `retropp::ScreenSpaceEffect`, so the port sets them as fields of the effect (`.tintOn`, `.ghostPersistence`, …; the four colors are `retropp::Vec4`). A part at zero is that part off. The cbuffer packs to 80 bytes: the four floats share the first 16-byte register and each color takes one of its own.

The shader carries no colors of its own. The four greens arrive in the cbuffer from the port's color catalog (below), so the shader and the Palette screen agree on what the handheld's green is.

The work is done in the panel's own order:

```hlsl
float4 ghosted(float2 uv) {
    return lerp(sampleSource(uv), sampleHistory(uv), ghostPersistence);
}

float4 history(float2 uv) { return ghosted(uv); }   // what the stage keeps for the next tick

float4 main(float2 uv : TEXCOORD0) : SV_Target0 {
    float4 c = ghosted(uv);
    if (tintOn > 0.5f) c.rgb = greens(luminance(c.rgb));
    c.rgb = biased(c.rgb);
    c.rgb *= gridMask(uv);
    return c;
}
```

**The panel's state is kept, and the optics are drawn over it.** `history()` is what the engine keeps for the next tick's `sampleHistory`: the ghosted picture, before the tint, the contrast and the grid. A trail is therefore never tinted twice and the grid never smears into it. The tint, the contrast and the grid are applied by `main()` to what the player sees and are never kept. With `ghostPersistence` at 0, `ghosted` is the source itself.

`luminance` is Rec. 601 brightness (`0.299 r + 0.587 g + 0.114 b`). `greens` walks the four greens piecewise-linearly by it: brightness 0 is the darkest green and 1 the lightest, and each third of the range runs between two neighboring shades, so a fading trail passes through greens rather than stepping between them. The alpha channel is passed through untouched.

`biased` is the contrast wheel. Below 0 it moves the color toward the lightest tone by `-contrast`; above 0 toward the darkest by `contrast`; at 0 it leaves it. The tones are the handheld's lightest and darkest green while the tint is on, and white and black while it is off.

`gridMask` is 1 inside a Game Boy pixel and falls to `1 - gridStrength` at its edges, over the outer `kGridEdge` (0.15) of the pixel on each side, by a `smoothstep`. It reads the position inside the pixel as `frac(uv * (uViewportW, uViewportH))`, which the renderer hands a stage only on its output grid ([below](#the-evaluation-grid)).

The history advances once per tick the run loop commits, so the trail decays in game time and at the same rate on every display. The first frame the stage runs, and any pixel it did not write the tick before, reads the source itself.

## The C++ side — `src/render/dmg_mode.h`

Namespace `kirpich::render`.

```cpp
inline constexpr float kDmgGhostPersistence = 0.8f;
inline constexpr float kDmgGridStrength     = 0.35f;
inline constexpr float kDmgContrastReach    = 0.6f;
inline constexpr const ShadeRamp& kDmgGreenRamp = kShadeRamps[kDmgGreenRampIndex];

[[nodiscard]] constexpr float dmgContrastShift(std::uint8_t contrast) noexcept;
[[nodiscard]] constexpr bool dmgGridShown(const kirpich::Settings& s) noexcept;
[[nodiscard]] constexpr retropp::EvaluationGrid evaluationGridFor(const kirpich::Settings& s) noexcept;
[[nodiscard]] retropp::PostProcessStageId registerDmgModeStage(retropp::Renderer& renderer);
[[nodiscard]] std::optional<retropp::ScreenSpaceEffect> dmgModeEffect(
    const kirpich::Settings& s, retropp::PostProcessStageId stage);
```

`kDmgGhostPersistence`, `kDmgGridStrength` and `kDmgContrastReach` belong to the look, not to the player: the settings say which parts are drawn and where the wheel stands, and these say how strong a part is and how far the wheel turns. At 0.8 a frame's share of the picture falls 80%, 64%, 51%, 41% and 33% over the five ticks after it, and is near gone after about ten.

`dmgContrastShift` turns a setting on the wheel into the shader's `contrast`: 0 at `kDmgContrastNeutral` (5), `-kDmgContrastReach` at 0 and `kDmgContrastReach` at 10, in even steps. A setting past 10 reads as 10.

`kDmgGreenRamp` is the catalog's second ramp, `kDmgGreenRampIndex` in `src/render/palettes.h`, "the green of the original handheld's screen". A `static_assert` pins its lightest shade to `{155, 188, 15}`, so a reordered catalog fails to compile rather than tinting the picture some other color.

### `registerDmgModeStage(renderer)`

```cpp
return renderer.registerPostProcessStage("shaders/dmg_mode.frag.hlsl");
```

Registers the stage once and returns its handle. The path is a string literal at the call, relative to `src/`, because the build reads it out of this call ([The build](#the-build)). It throws `std::runtime_error` if no shader was compiled for the path — the registration was not seen by the scan.

### `dmgModeEffect(settings, stage)`

The effect a frame carries while the look is `ALL` or `CUSTOM`, and `std::nullopt` while it is `OFF`. Pure: the same settings give the same effect.

```cpp
if (s.dmg.enabled == kirpich::DmgEnabled::OFF) return std::nullopt;
const kirpich::DmgParts parts = kirpich::dmgPartsDrawn(s);
return retropp::ScreenSpaceEffect{
    .kind             = retropp::ScreenSpaceEffectKind::Custom,
    .customShader     = stage,
    .tintOn           = parts.tint ? 1.0f : 0.0f,
    .ghostPersistence = parts.ghost ? kDmgGhostPersistence : 0.0f,
    .gridStrength     = parts.grid ? kDmgGridStrength : 0.0f,
    .contrast         = dmgContrastShift(s.dmg.contrast),
    .tintDarkest      = /* kDmgGreenRamp.darkest, each channel / 255, w 1 */,
    // .tintDark, .tintLight, .tintLightest the same way
};
```

The four colors are filled whether or not the tint is on; `tintOn` decides whether the shader uses them.

### `evaluationGridFor(settings)` and `dmgGridShown(settings)`

`dmgGridShown` is `dmgPartsDrawn(s).grid`, whether the look draws its dot grid. `evaluationGridFor` returns `retropp::EvaluationGrid::Output` while it does and `retropp::EvaluationGrid::Viewport`, the engine's default, otherwise.

## The evaluation grid

On the engine's default `Viewport` grid, a custom stage's `main()` receives the center of the Game Boy pixel its fragment falls in, so every fragment of a pixel computes the same value and the result is crisp. That is exactly what the grid cannot use: it needs to know where inside a pixel a fragment is. On the `Output` grid `main()` receives the fragment's true position, and the grid can be drawn.

Two engine facts decide what the grid looks like:

- **The renderer composes at the window's whole scale**, not at 160 × 144, while its automatic interpolation is on — the engine's default, which this port keeps: a 4x window composes 4 × 4 fragments per Game Boy pixel, a 1080p fullscreen picture 7 × 7, up to the engine's cap of 16. So the grid is drawn per Game Boy pixel and scales with the picture. In a 1x window there is one fragment per pixel, nothing inside it to darken, and the grid does not show.
- **The evaluation grid is renderer-wide.** While it is `Output`, every other path the engine evaluates analytically resolves per output pixel too. In this game that is the ghost piece's silhouette and every `ColorFill` region (the color swatches on the palette screens): their edges are computed per output pixel rather than snapped to the Game Boy's pixels. At integer scaling an edge lands on the same pixels either way; at a fractional fit it can land between two output pixels and come out softer. That is the cost of the grid, and it holds only while the grid is shown.

The grid is set when the settings change, never per frame ([settings.md](settings.md#applying-a-change)):

```cpp
// main.cpp, the startup EngineConfig
.evaluationGrid = kirpich::render::evaluationGridFor(settings),

// main.cpp, applySettings, after applyFill
renderer.evaluationGrid(kirpich::render::evaluationGridFor(current));
```

## The palette lock

While the tint is drawn — `ALL`, or `CUSTOM` with the tint part on — the game draws in the handheld's green whatever palette the player chose:

```cpp
// src/state/settings.h
[[nodiscard]] constexpr bool paletteLocked(const Settings&) noexcept;  // dmgPartsDrawn(s).tint
[[nodiscard]] std::uint8_t paletteIndexOf(const Settings&) noexcept;   // kDmgGreenRampIndex while locked
```

`paletteIndexOf` returns `render::kDmgGreenRampIndex` while the palette is locked, and `systems::framePaletteIndex` checks the lock first, so a round draws in the green over a palette rotation too. `shadeRamp` and `customPalette` keep their values underneath, and the player's palette is back the moment the tint is not drawn.

The settings screen's palette row is locked with it: its label is drawn dimmed, it carries no arrow, and a press on it opens nothing and cues nothing. The `(dmg tint)` note stands under it in place of `(rotating)` ([The notes](#the-notes)). The Palette screen locks its own selector the same way — the row reads `dmg`, dimmed and with no arrows — should it be reached while the lock holds. The settings-screen side is in [settings.md](settings.md#the-drawn-parts).

## How the host uses it — `src/main.cpp`

The stage is registered once, after the art is uploaded:

```cpp
const retropp::PostProcessStageId dmgStage = kirpich::render::registerDmgModeStage(renderer);
```

Every frame the render callback submits goes through one closure, so the look is on every screen or on none — except the DMG screen:

```cpp
const auto submit = [&renderer, &settings, &game, dmgStage](retropp::FrameDrawState& frame) {
    if (!kirpich::render::dmgScreenShown(game.flow.gameState)) {
        if (const auto look = kirpich::render::dmgModeEffect(settings, dmgStage)) {
            frame.postEffects.push_back(*look);
        }
    }
    renderer.renderFrame(frame);
};
```

The DMG screen carries the look itself, confined to its preview ([The screen](#the-screen)), so its rows are read plain while the player sets the look, and the preview is not processed twice.

The effect is content the frame declares, read from the settings at each submission the way the ghost piece is, and the renderer keeps no state for it. What the renderer does keep — the evaluation grid — is set in `applySettings`.

## The screen

The player sets the look on the DMG screen, below the Display screen: Down from the Display screen's last row opens it, and Up on its first row or B returns there with the cursor on `aspect`. The walk and the input are described with the other settings screens in [settings.md](settings.md#the-dmg-screen); this section covers the picture and how the preview carries the look.

```cpp
// src/render/screens/dmg_screen/screen.h, namespace kirpich::render
[[nodiscard]] constexpr bool dmgScreenShown(kirpich::GameState state) noexcept;
[[nodiscard]] Layers DmgScreen(const kirpich::DmgScreenState& ui, const kirpich::Settings& s,
                               bool blinkOn, const TileAtlas& atlas,
                               retropp::PostProcessStageId stage);
```

`dmgScreenShown` is true in `GameState::DMG_SCREEN`. `DmgScreen` returns two layers: `dmg-backdrop`, the backdrop with a brick wall down each edge (`PreviewBackdrop`), and `dmg-content` at z 10 holding the up page arrow, the heading `dmg mode`, the five rows, the blinking cursor, the seven pieces (`PiecePreview`) and the sliding piece. Everything draws through the palette in use, `paletteIndexOf(s)` — the handheld's green while the tint is drawn.

**The rows.** Each is a `SelectorRow` (`selector_row.h` in the screen's folder): the label at x 24, the value at x 96, the left arrow at x 88 while the value can step left and the right arrow at x 144 while it can step right. The rows stand 8 pixels apart from y 32; the cursor is a hyphen at x 8.

| Row | Reads | Arrows |
|---|---|---|
| `enabled` | `off`, `all` or `custom` | left unless `off`; right at `off`, and at `all` while `custom` is offered |
| `tint`, `ghost`, `grid` | `on` or `off` — every part on at `all`, the custom parts otherwise (`dmgPartsSelected`) | left while `on`, right while `off` |
| `contrast` | its number, `0` to `10` | left above 0, right below 10 |

While the look is `OFF` the three part rows and the contrast row are locked (`dmgPartsLocked`): drawn through `DimGlyphs`, label and value alike, with no arrows.

**The preview.** The band below the rows, inside the walls — x 8 to 152, y 72 to 136. While the look is `ALL` or `CUSTOM`, `PreviewLook` (`preview_look.h`) puts one region keyed `dmg-preview-look` over that rectangle on the content layer's `regions`, holding `dmgModeEffect`'s effect with its scope set to `Below`:

```cpp
look->scope = retropp::ScreenSpaceEffectScope::Below;
return {retropp::Region{
    .key     = retropp::ObjectKey{"dmg-preview-look"},
    .shape   = retropp::ShapePoints{.points = {{left, top}, {right, top}, {right, bottom}, {left, bottom}}},
    .effects = {*look},
}};
```

At `Below` scope the region's stage reads the scene composited so far, so the walls on the layer beneath and the pieces and the sliding piece on the content layer take the look together, while the rows above the band are drawn plain. The ghosting works inside it: a region-confined history stage retains what it wrote over its shape's bounding box (the engine's `docs/guide/rendering.md`, § History). While the look is `OFF` there is no region, and the preview is the plain picture, so the player can compare the two. The effect is the same value the frame carries on every other screen; nothing is tuned for the preview.

**The sliding piece.** The square, sliding along the band's bottom edge so the ghosting has something moving to trail behind:

```cpp
// src/render/components/sliding_piece.h
[[nodiscard]] Sprites SlidingPiece(std::string_view keyStem, kirpich::PieceKind kind, int trackX,
                                   int y, int offset, std::int32_t z, const TileAtlas& atlas,
                                   std::uint8_t ramp);
```

`SlidingPiece` is the shape of `kind` (`PieceShape`) at `(trackX + offset, y)`, its parts named `<keyStem>-<part>` so it keeps its identity as it moves. The DMG screen draws it as `dmg-sliding-piece`, the square, on a track from x 8 at y 120. The offset is the screen's state (`DmgScreenState::slideOffset`): the screen's handler moves it one pixel a tick across `kDmgSlideSpan` (128) pixels and turns it at either end, so a pass takes a little over two seconds. It advances in the handler, never in the render callback, so the picture is a function of the state.

The positions are in `src/render/screens/dmg_screen/layout.h`, whose `static_assert`s keep the heading, the rows, the band and the sliding piece clear of the walls and of each other.

## The notes

The settings screen carries two notes for the look, each dimmed (`DimGlyphs`), each the twin of the `(rotating)` note:

| Note | Shown | Where |
|---|---|---|
| `(dmg mode)` (`dmg_note.h`, `settingsDmgNote`) | while the look is not `OFF` | under the display row: x 24, y 48 |
| `(dmg tint)` (`dmg_tint_note.h`, `settingsDmgTintNote`) | while the palette is locked | under the palette row, in place of `(rotating)`: x 24, y 72 |

Each draws only while the page shown is the one holding its row. The host appends them to the settings screen's sprites beside the page arrows, with `settingsLockedPaletteLabel` — the palette row's label, dimmed, while the palette is locked.

## The build

```cmake
retropp_autocompile_shaders(kirpich-lib)
```

One call in `src/CMakeLists.txt`, after the routine scan. It reads the target's sources for `registerPostProcessStage(...)` calls, compiles each `.hlsl` they name to the platform's GPU bytecode, reflects its cbuffer onto `ScreenSpaceEffect`, and bakes it into a generated registry that links into the binary — no shader file ships beside the game. The scan is a configure-time read, so **re-run CMake after adding a registration**. A path the scan does not see (spelled in a header, built from a variable) has no compiled shader behind it, and `registerPostProcessStage` throws at startup.

## Where to change things

| To change | Edit |
|---|---|
| how long a trail lingers | `kDmgGhostPersistence` in `src/render/dmg_mode.h` (0 to 1; higher lingers longer) |
| how dark the grid's gaps are | `kDmgGridStrength` in `src/render/dmg_mode.h` (0 to 1) |
| how far the contrast wheel turns | `kDmgContrastReach` in `src/render/dmg_mode.h` (0 to 1) |
| the contrast's range or middle | `kDmgContrastMin`, `kDmgContrastMax` and `kDmgContrastNeutral` in `src/state/settings.h` |
| how far into a pixel the gap reaches | `kGridEdge` in `src/shaders/dmg_mode.frag.hlsl` |
| the green the tint maps onto and the palette locks to | `kDmgGreenRampIndex` and its ramp in `src/render/palettes.h` — the shader reads it from there, and the Palette screen shows the same ramp |
| how brightness is walked onto the greens | `luminance` and `greens` in `src/shaders/dmg_mode.frag.hlsl` |
| which settings turn which part on | `dmgPartsSelected` and `dmgPartsDrawn` in `src/state/settings.h`, `dmgModeEffect` in `src/render/dmg_mode.cpp` |
| when the palette is held to the green | `paletteLocked` in `src/state/settings.h` |
| when the renderer evaluates on the output grid | `evaluationGridFor` in `src/render/dmg_mode.h` |
| the settings' defaults or their bytes | `DmgMode` and the codec in `src/state/settings.{h,cpp}` — a byte change is a schema change ([settings.md](settings.md#the-save-document)) |
| another custom stage | a new `.hlsl` in `src/shaders/`, registered by its literal path from a `.cpp` in `kirpich-lib`, then re-run CMake |
| how far the preview's piece slides | `kDmgSlideSpan` in `src/render/screens/dmg_screen/dmg_screen_state.h`; the layout checks it still fits the band |
| how fast it slides, or how it turns | `advanceSlide` in `src/render/screens/dmg_screen/dmg_screen.cpp` |
| which piece slides, and on what track | `kSlidingPieceKind`, `kSlidingPieceTrackX` and `kSlidingPieceY` in `src/render/screens/dmg_screen/layout.h` |
| the rectangle the preview's look is confined to | `kBandLeft`, `kBandRight`, `kBandTop` and `kBandBottom` in `src/render/screens/dmg_screen/layout.h` |
| the DMG screen's heading or rows' columns | `layout.h` beside the screen |
| the lines the settings screen's notes stand on | `kSettingsDmgNoteY` and `kSettingsRotationNoteY` in `src/render/settings_overlay.h` |

## Status

The look, its settings and their save bytes, the DMG screen below the Display screen, the palette lock and the settings screen's notes are in. The look is `OFF` by default and is set from the DMG screen.
