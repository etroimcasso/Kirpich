# The DMG look

How Kirpich draws the original handheld's screen over its picture: one custom post-process stage that
gives the frame the LCD's green, its ghosting and its dot grid, switched by the player's settings.

| Piece | Where |
|---|---|
| The stage | `src/shaders/dmg_mode.frag.hlsl` |
| The registration, the effect and the evaluation grid | `src/render/dmg_mode.h` / `.cpp` |
| The four switches and their bytes | `Settings::dmg` in `src/state/settings.h` — see [settings.md](settings.md#the-values) |
| The screen that switches it, with its preview | `src/render/screens/dmg_screen/` — see [The screen](#the-screen) |
| The slider the preview moves | `src/render/components/slider.h` / `.cpp` |
| The note under the settings screen's display row | `src/render/components/dmg_note.h`, placed by `settingsDmgNote` in `src/render/settings_overlay.h` |
| Where the host registers it, submits it and sets the grid | `src/main.cpp` |
| The build scan that compiles the stage | `retropp_autocompile_shaders(kirpich-lib)` in `src/CMakeLists.txt` |

## What it draws

The mode is one switch and three parts, `DmgMode { on, tint, ghost, grid }`:

- **The tint** maps every color onto the handheld's four greens by brightness, so whatever palette the
  game is drawn through comes out green. With the tint off, the picture keeps the palette it was drawn
  in and the other two parts apply to that.
- **The ghosting** blends each frame with what the panel showed the tick before, so anything that moves
  leaves a fading trail, the lag of the original liquid crystal.
- **The grid** darkens the gaps between the Game Boy's pixels, the dot matrix of the panel.

While `on` is false the frame carries no stage at all, whatever the three parts say. The mode is off
by default and its parts are on, so turning it on gives the whole look at once.

## The stage — `src/shaders/dmg_mode.frag.hlsl`

A fragment written to the engine's custom-stage contract (the engine's `docs/guide/rendering.md`,
§ Custom shader stages and § History). The engine prepends its preamble, which supplies
`sampleSource(uv)`, `sampleHistory(uv)` and the viewport's size as `uViewportW` / `uViewportH`. The
file declares that it reads its own previous frame with one comment line:

```hlsl
// @retropp:history
```

Its parameters are its own cbuffer at `b1, space3`, every field a `float` or `float4`:

```hlsl
cbuffer Params : register(b1, space3) {
    float  tintOn;            // 1 maps the picture onto the four greens below; 0 leaves its colors
    float  ghostPersistence;  // the share of last tick's picture in this one; 0 is no ghosting
    float  gridStrength;      // how dark the gaps between pixels are drawn; 0 is no grid
    float4 tintDarkest;       // the handheld's four greens, darkest first, as 0-1 color
    float4 tintDark;
    float4 tintLight;
    float4 tintLightest;
};
```

The build reflects these seven names onto `retropp::ScreenSpaceEffect`, so the port sets them as
fields of the effect (`.tintOn`, `.ghostPersistence`, …; the four colors are `retropp::Vec4`). A part
at zero is that part off. The cbuffer packs to 80 bytes: the three floats share the first 16-byte
register and each color takes one of its own.

The shader carries no colors of its own. The four greens arrive in the cbuffer from the port's color
catalog (below), so the shader and the Palette screen agree on what the handheld's green is.

Three functions do the work, in the panel's own order:

```hlsl
float4 ghosted(float2 uv) {
    return lerp(sampleSource(uv), sampleHistory(uv), ghostPersistence);
}

float4 history(float2 uv) { return ghosted(uv); }   // what the stage keeps for the next tick

float4 main(float2 uv : TEXCOORD0) : SV_Target0 {
    float4 c = ghosted(uv);
    if (tintOn > 0.5f) c.rgb = greens(luminance(c.rgb));
    c.rgb *= gridMask(uv);
    return c;
}
```

**The panel's state is kept, and the optics are drawn over it.** `history()` is what the engine keeps
for the next tick's `sampleHistory`: the ghosted picture, before the tint and the grid. A trail is
therefore never tinted twice and the grid never smears into it. The tint and the grid are applied by
`main()` to what the player sees and are never kept. With `ghostPersistence` at 0, `ghosted` is the
source itself.

`luminance` is Rec. 601 brightness (`0.299 r + 0.587 g + 0.114 b`). `greens` walks the four greens
piecewise-linearly by it: brightness 0 is the darkest green and 1 the lightest, and each third of the
range runs between two neighboring shades, so a fading trail passes through greens rather than
stepping between them. The alpha channel is passed through untouched.

`gridMask` is 1 inside a Game Boy pixel and falls to `1 - gridStrength` at its edges, over the outer
`kGridEdge` (0.15) of the pixel on each side, by a `smoothstep`. It reads the position inside the pixel
as `frac(uv * (uViewportW, uViewportH))`, which the renderer hands a stage only on its output grid
([below](#the-evaluation-grid)).

The history advances once per tick the run loop commits, so the trail decays in game time and at the
same rate on every display. The first frame the stage runs, and any pixel it did not write the tick
before, reads the source itself.

## The C++ side — `src/render/dmg_mode.h`

Namespace `kirpich::render`.

```cpp
inline constexpr float kDmgGhostPersistence = 0.6f;
inline constexpr float kDmgGridStrength     = 0.35f;
inline constexpr const ShadeRamp& kDmgGreenRamp = kShadeRamps[1];

[[nodiscard]] constexpr bool dmgGridShown(const kirpich::Settings& s) noexcept;
[[nodiscard]] constexpr retropp::EvaluationGrid evaluationGridFor(const kirpich::Settings& s) noexcept;
[[nodiscard]] retropp::PostProcessStageId registerDmgModeStage(retropp::Renderer& renderer);
[[nodiscard]] std::optional<retropp::ScreenSpaceEffect> dmgModeEffect(
    const kirpich::Settings& s, retropp::PostProcessStageId stage);
```

`kDmgGhostPersistence` and `kDmgGridStrength` are what "on" means for the ghosting and the grid. They
belong to the look, not to the player: the settings switch a part on and off, and these say how strong
it is.

`kDmgGreenRamp` is the catalog's second ramp, "the green of the original handheld's screen"
(`src/render/palettes.h`). A `static_assert` pins its lightest shade to `{155, 188, 15}`, so a
reordered catalog fails to compile rather than tinting the picture some other color.

### `registerDmgModeStage(renderer)`

```cpp
return renderer.registerPostProcessStage("shaders/dmg_mode.frag.hlsl");
```

Registers the stage once and returns its handle. The path is a string literal at the call, relative to
`src/`, because the build reads it out of this call ([The build](#the-build)). It throws
`std::runtime_error` if no shader was compiled for the path — the registration was not seen by the
scan.

### `dmgModeEffect(settings, stage)`

The effect a frame carries while the mode is on, and `std::nullopt` while it is off. Pure: the same
settings give the same effect.

```cpp
if (!s.dmg.on) return std::nullopt;
return retropp::ScreenSpaceEffect{
    .kind             = retropp::ScreenSpaceEffectKind::Custom,
    .customShader     = stage,
    .tintOn           = s.dmg.tint ? 1.0f : 0.0f,
    .ghostPersistence = s.dmg.ghost ? kDmgGhostPersistence : 0.0f,
    .gridStrength     = s.dmg.grid ? kDmgGridStrength : 0.0f,
    .tintDarkest      = /* kDmgGreenRamp.darkest, each channel / 255, w 1 */,
    // .tintDark, .tintLight, .tintLightest the same way
};
```

The four colors are filled whether or not the tint is on; `tintOn` decides whether the shader uses
them.

### `evaluationGridFor(settings)` and `dmgGridShown(settings)`

`dmgGridShown` is `s.dmg.on && s.dmg.grid`, whether the mode draws its dot grid. `evaluationGridFor`
returns `retropp::EvaluationGrid::Output` while it does and `retropp::EvaluationGrid::Viewport`, the
engine's default, otherwise. Nothing else reads `s.dmg.grid`.

## The evaluation grid

On the engine's default `Viewport` grid, a custom stage's `main()` receives the center of the Game Boy
pixel its fragment falls in, so every fragment of a pixel computes the same value and the result is
crisp. That is exactly what the grid cannot use: it needs to know where inside a pixel a fragment is.
On the `Output` grid `main()` receives the fragment's true position, and the grid can be drawn.

Two engine facts decide what the grid looks like:

- **The renderer composes at the window's whole scale**, not at 160 × 144, while its automatic
  interpolation is on — the engine's default, which this port keeps: a 4x window composes 4 × 4
  fragments per Game Boy pixel, a 1080p fullscreen picture 7 × 7, up to the engine's cap of 16. So the
  grid is drawn per Game Boy pixel and scales with the picture. In a 1x window there is one fragment
  per pixel, nothing inside it to darken, and the grid does not show.
- **The evaluation grid is renderer-wide.** While it is `Output`, every other path the engine
  evaluates analytically resolves per output pixel too. In this game that is the ghost piece's
  silhouette and every `ColorFill` region (the color swatches on the palette screens): their edges are
  computed per output pixel rather than snapped to the Game Boy's pixels. At integer scaling an edge
  lands on the same pixels either way; at a fractional fit it can land between two output pixels and
  come out softer. That is the cost of the grid, and it holds only while the grid is shown.

The grid is set when the settings change, never per frame ([settings.md](settings.md#applying-a-change)):

```cpp
// main.cpp, the startup EngineConfig
.evaluationGrid = kirpich::render::evaluationGridFor(settings),

// main.cpp, applySettings, after applyFill
renderer.evaluationGrid(kirpich::render::evaluationGridFor(current));
```

## How the host uses it — `src/main.cpp`

The stage is registered once, after the art is uploaded:

```cpp
const retropp::PostProcessStageId dmgStage = kirpich::render::registerDmgModeStage(renderer);
```

Every frame the render callback submits goes through one closure, so the look is on every screen or
on none — except the DMG screen:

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

The DMG screen carries the look itself, confined to its preview ([The screen](#the-screen)), so its rows
are read plain while the player switches the parts, and the preview is not processed twice.

The effect is content the frame declares, read from the settings at each submission the way the ghost
piece is, and the renderer keeps no state for it. What the renderer does keep — the evaluation grid —
is set in `applySettings`.

## The screen

The player switches the mode on the DMG screen, below the Display screen: Down from the Display
screen's last row opens it, and Up on its first row or B returns there with the cursor on `aspect`. The
walk and the input are described with the other settings screens in
[settings.md](settings.md#the-dmg-screen); this section covers the picture and how the preview carries
the look.

```cpp
// src/render/screens/dmg_screen/screen.h, namespace kirpich::render
[[nodiscard]] constexpr bool dmgScreenShown(kirpich::GameState state) noexcept;
[[nodiscard]] Layers DmgScreen(const kirpich::DmgScreenState& ui, const kirpich::Settings& s,
                               bool blinkOn, const TileAtlas& atlas,
                               retropp::PostProcessStageId stage);
```

`dmgScreenShown` is true in `GameState::DMG_SCREEN`. `DmgScreen` returns two layers: `dmg-backdrop`,
the backdrop with a brick wall down each edge (`PreviewBackdrop`), and `dmg-content` at z 10 holding
the up page arrow, the heading `dmg mode`, the four rows, the blinking cursor, the seven pieces
(`PiecePreview`) and the slider. Everything draws through the palette in use, `paletteIndexOf(s)`.

**The rows.** `all`, `tint`, `ghost` and `grid`, each with its value, `on` or `off`, drawn by
`SwitchRow` (`switch_row.h` in the screen's folder): the label at x 24, the value at x 112, and one
arrow on the side the value can move to — the left arrow at x 96 while it is on, the right arrow at
x 144 while it is off. The rows stand 8 pixels apart from y 32; the cursor is a hyphen at x 8. While the
mode is off the three part rows are locked (`dmgPartsLocked` in `src/state/settings.h`): drawn through
`DimGlyphs`, label and value alike, with no arrow.

**The preview.** The band below the rows, inside the walls — x 8 to 152, y 72 to 136. While the mode is
on, `PreviewLook` (`preview_look.h`) puts one region keyed `dmg-preview-look` over that rectangle on the
content layer's `regions`, holding `dmgModeEffect`'s effect with its scope set to `Below`:

```cpp
look->scope = retropp::ScreenSpaceEffectScope::Below;
return {retropp::Region{
    .key     = retropp::ObjectKey{"dmg-preview-look"},
    .shape   = retropp::ShapePoints{.points = {{left, top}, {right, top}, {right, bottom}, {left, bottom}}},
    .effects = {*look},
}};
```

At `Below` scope the region's stage reads the scene composited so far, so the walls on the layer
beneath and the pieces and slider on the content layer take the look together, while the rows above
the band are drawn plain. The ghosting works inside it: a region-confined history stage retains what it
wrote over its shape's bounding box (the engine's `docs/guide/rendering.md`, § History). While the mode
is off there is no region, and the preview is the plain picture, so the player can compare the two.
The effect is the same value the frame carries on every other screen; nothing is tuned for the
preview.

**The slider.** The square piece, sliding along the band's bottom edge so the ghosting has something
moving to trail behind:

```cpp
// src/render/components/slider.h
[[nodiscard]] Sprites Slider(std::string_view keyStem, kirpich::PieceKind kind, int trackX, int y,
                             int offset, std::int32_t z, const TileAtlas& atlas, std::uint8_t ramp);
```

`Slider` is the shape of `kind` (`PieceShape`) at `(trackX + offset, y)`, its parts named
`<keyStem>-<part>` so it keeps its identity as it moves. The DMG screen draws it as `dmg-slider`, the
square, on a track from x 8 at y 120. The offset is the screen's state (`DmgScreenState::slideOffset`):
the screen's handler moves it one pixel a tick across `kDmgSlideSpan` (128) pixels and turns it at
either end, so a pass takes a little over two seconds. It advances in the handler, never in the render
callback, so the picture is a function of the state.

The positions are in `src/render/screens/dmg_screen/layout.h`, whose `static_assert`s keep the heading,
the rows, the band and the slider clear of the walls and of each other.

## The note

While the mode is on, the settings screen reads `(dmg mode)` under its `display` row, dimmed — the twin
of the `(rotating)` note under the palette row.

```cpp
// src/render/components/dmg_note.h
inline constexpr std::string_view kDmgNote = "(dmg mode)";
[[nodiscard]] constexpr bool dmgNoteShown(const kirpich::Settings& s) noexcept;  // s.dmg.on
[[nodiscard]] inline Sprites DmgNote(const kirpich::Settings& s, int x, int y, int pitch,
                                     const TileAtlas& atlas, std::uint8_t ramp);

// src/render/settings_overlay.h
[[nodiscard]] std::vector<retropp::Sprite> settingsDmgNote(const kirpich::ScreenUiState& ui,
                                                           const kirpich::Settings& s,
                                                           std::uint8_t ramp, const TileAtlas& atlas);
```

`settingsDmgNote` draws the note at `kSettingsDmgNoteX` / `kSettingsDmgNoteY` — the label column, on
the empty line under the display row (x 24, y 48) — while the page shown is the one holding that row,
and nothing otherwise. The host appends it to the settings screen's sprites beside the page arrows and
the rotation note; both notes can show at once, on their own lines.

## The build

```cmake
retropp_autocompile_shaders(kirpich-lib)
```

One call in `src/CMakeLists.txt`, after the routine scan. It reads the target's sources for
`registerPostProcessStage(...)` calls, compiles each `.hlsl` they name to the platform's GPU bytecode,
reflects its cbuffer onto `ScreenSpaceEffect`, and bakes it into a generated registry that links into
the binary — no shader file ships beside the game. The scan is a configure-time read, so **re-run
CMake after adding a registration**. A path the scan does not see (spelled in a header, built from a
variable) has no compiled shader behind it, and `registerPostProcessStage` throws at startup.

## Where to change things

| To change | Edit |
|---|---|
| how long a trail lingers | `kDmgGhostPersistence` in `src/render/dmg_mode.h` (0 to 1; higher lingers longer) |
| how dark the grid's gaps are | `kDmgGridStrength` in `src/render/dmg_mode.h` (0 to 1) |
| how far into a pixel the gap reaches | `kGridEdge` in `src/shaders/dmg_mode.frag.hlsl` |
| the green the tint maps onto | ramp 2 of `kShadeRamps` in `src/render/palettes.h` — the shader reads it from there, and the Palette screen shows the same ramp |
| how brightness is walked onto the greens | `luminance` and `greens` in `src/shaders/dmg_mode.frag.hlsl` |
| which settings turn which part on | `dmgModeEffect` in `src/render/dmg_mode.cpp` |
| when the renderer evaluates on the output grid | `evaluationGridFor` in `src/render/dmg_mode.h` |
| the switches' defaults or their bytes | `DmgMode` and the codec in `src/state/settings.{h,cpp}` — a byte change is a schema change ([settings.md](settings.md#the-save-document)) |
| another custom stage | a new `.hlsl` in `src/shaders/`, registered by its literal path from a `.cpp` in `kirpich-lib`, then re-run CMake |
| how far the preview's slider travels | `kDmgSlideSpan` in `src/render/screens/dmg_screen/dmg_screen_state.h`; the layout checks it still fits the band |
| how fast the slider moves, or how it turns | `advanceSlide` in `src/render/screens/dmg_screen/dmg_screen.cpp` |
| which piece slides, and on what track | `kSliderKind`, `kSliderMinX` and `kSliderY` in `src/render/screens/dmg_screen/layout.h` |
| the rectangle the preview's look is confined to | `kBandLeft`, `kBandRight`, `kBandTop` and `kBandBottom` in `src/render/screens/dmg_screen/layout.h` |
| the DMG screen's heading | `kHeading`, `kHeadingX` and `kHeadingY` in `src/render/screens/dmg_screen/layout.h` |
| the line the settings screen's note stands on | `kSettingsDmgNoteY` in `src/render/settings_overlay.h` |

## Status

The look, its four switches, their save bytes, the DMG screen below the Display screen and the note
under the settings screen's display row are in. The mode is off by default and is switched from the DMG
screen.
