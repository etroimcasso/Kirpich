# The DMG look

How Kirpich draws the original handheld's screen over its picture: one custom post-process stage that gives the frame the LCD's green, its ghosting, its dot grid, each pixel's shadow, the room's light on the unlit panel and its contrast, set by the player's settings.

| Piece | Where |
|---|---|
| The stage | `src/shaders/dmg_mode.frag.hlsl` |
| The registration, the effect, the contrast and the evaluation grid | `src/render/dmg_mode.h` / `.cpp` |
| The settings and their bytes | `Settings::dmg` in `src/state/settings.h` — see [settings.md](settings.md#the-values) |
| The screen that sets them | `src/render/screens/dmg_screen/` — see [The screen](#the-screen) |
| The piece the screen slides | `src/render/components/sliding_piece.h` / `.cpp` |
| The palette held to the handheld's green | `paletteLocked` and `paletteIndexOf` in `src/state/settings.h` — see [The palette lock](#the-palette-lock) |
| The notes on the settings screen | `src/render/components/dmg_note.h` and `dmg_tint_note.h`, placed by `SettingsScreen` (`src/render/screens/settings/screen.h`) |
| Where the host registers it, submits it and sets the grid | `src/main.cpp` |
| The build scan that compiles the stage | `retropp_autocompile_shaders(kirpich-lib)` in `src/CMakeLists.txt` |

## What it draws

The look has five parts and a wheel:

- **The tint** maps every color onto the handheld's four greens by brightness, so whatever palette the game is drawn through comes out green. With the tint off, the picture keeps the palette it was drawn in and the rest of the look applies to that.
- **The ghosting** blends each frame with what the panel showed on the one before, so anything that moves leaves a fading trail, the lag of the original liquid crystal. It darkens quickly and lightens slowly: a pixel going dark snaps in, and a pixel going light lingers.
- **The grid** lightens the gaps between the Game Boy's pixels toward the panel's backing where the pixel is dark, the dot matrix of the panel: dark areas show light lines and light areas almost none.
- **The shadow** gives each pixel its faint shadow, a pixel down and to the right.
- **The texture** is the room's light on a panel with no backlight: a little brighter and flatter toward the top-left, dimmer toward the bottom-right, with a faint fixed grain from the backing.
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

A fragment written to the engine's custom-stage contract (the engine's `docs/guide/rendering.md`, § Custom shader stages and § History). The engine prepends its preamble, which supplies `sampleSource(uv)`, `sampleHistory(uv)`, `historySpan()` and the viewport's size as `uViewportW` / `uViewportH`. The file declares that it reads its own previous frame with one comment line:

```hlsl
// @retropp:history
```

Its parameters are its own cbuffer at `b1, space3`, every field a `float` or `float4`:

```hlsl
cbuffer Params : register(b1, space3) {
    float  tintOn;           // 1 maps the picture onto the four greens below; 0 leaves its colors
    float  ghostLightening;  // the share of the panel's last picture kept per tick where a pixel is lightening; 0 with ghostDarkening is no ghosting
    float  ghostDarkening;   // the share of it kept per tick where a pixel is darkening
    float  gridStrength;     // how far the gaps between pixels lighten toward the backing; 0 is no grid
    float  contrast;         // the panel's bias: below 0 toward the lightest tone, above 0 toward the darkest
    float  shadowStrength;   // how dark the shadow a pixel casts a pixel down and to the right is; 0 is no shadow
    float  lightFalloff;     // how much the room's light biases the lit corner light and the far corner dark; 0 is no light
    float  lightGrain;       // how strong the backing's fixed grain is; 0 is none
    float4 tintDarkest;      // the handheld's four greens, darkest first, as 0-1 color
    float4 tintDark;
    float4 tintLight;
    float4 tintLightest;
};
```

The build reflects these twelve names onto `retropp::ScreenSpaceEffect`, so the port sets them as fields of the effect (`.tintOn`, `.ghostLightening`, …; the four colors are `retropp::Vec4`). A parameter at zero is that part of the look off. The cbuffer packs to 96 bytes: the eight floats fill the first two 16-byte registers and each color takes one of its own.

The shader carries no colors of its own. The four greens arrive in the cbuffer from the port's color catalog (below), so the shader and the Palette screen agree on what the handheld's green is.

The work is done in the panel's own order:

```hlsl
float keptOver(float perTick) { return perTick > 0.0f ? pow(perTick, historySpan()) : 0.0f; }

float4 ghosted(float2 uv) {
    const float4 now  = sampleSource(uv);
    const float4 last = sampleHistory(uv);
    const float  kept = luminance(now.rgb) < luminance(last.rgb) ? ghostDarkening : ghostLightening;
    return lerp(now, last, keptOver(kept));
}

float4 history(float2 uv) { return ghosted(uv); }   // what the stage keeps for the next frame

float4 main(float2 uv : TEXCOORD0) : SV_Target0 {
    const float2 composed = composedSize(uv);
    float4 c = ghosted(uv);
    c.rgb = shadowed(c.rgb, uv);
    if (tintOn > 0.5f) c.rgb = greens(luminance(c.rgb));
    c.rgb = biased(c.rgb, contrast);
    c.rgb = gridded(c.rgb, uv);
    c.rgb = lit(c.rgb, uv, composed);
    return c;
}
```

**The panel's state is kept, and the optics are drawn over it.** `history()` is what the engine keeps for the next frame's `sampleHistory`: the ghosted picture, before the shadow, the tint, the contrast, the grid and the texture. A trail is therefore never tinted twice and the grid never smears into it. Everything after `ghosted` is applied by `main()` to what the player sees and is never kept.

**`ghosted`** chooses, per pixel, how much of the frame before to keep. Where this frame is darker than what the panel showed, the pixel keeps `ghostDarkening` of it; where it is lighter or the same, `ghostLightening`. The liquid crystal darkens quickly and lightens slowly, so with the darkening share the smaller of the two, a piece's new dark pixels snap in while the dark it leaves behind fades out. With both shares at 0, `ghosted` is the source itself.

**`keptOver(perTick)`** turns a share kept per tick into the share to keep since the frame before. That is `historySpan()` ticks of game time: about one at a display refreshing at the tick rate, about a half at twice it, about two on a frame that carried two ticks. Raising the share to it makes a trail fade at the same rate in game time on every display. A share of 0 is answered as 0 apart, because the first frame's span is 0 and a GPU has no one value for 0 to the power 0.

`luminance` is Rec. 601 brightness (`0.299 r + 0.587 g + 0.114 b`). `greens` walks the four greens piecewise-linearly by it: brightness 0 is the darkest green and 1 the lightest, and each third of the range runs between two neighboring shades, so a fading trail passes through greens rather than stepping between them. The alpha channel is passed through untouched.

**`shadowed`** is the shadow each pixel casts onto the one a pixel down and to the right. It reads the caster at `uv - 1 / (uViewportW, uViewportH)` and darkens this fragment by `shadowStrength` times the caster's darkness (`1 - luminance`): a black caster darkens its neighbor by the full strength, a white one not at all. The caster is read through `ghosted`, the panel's lagging state, so the shadow of a moving piece trails with it; it costs two more samples per fragment. The top row and the left column have no caster inside the picture — a neighbor outside it would read blank and darken the border — and are left as they are.

**`biased(c, amount)`** moves a color toward the lightest tone by `-amount`, or toward the darkest by `amount`, and leaves it at 0. The contrast wheel is one call of it, with `contrast`; the texture's light is another. The tones (`lightestTone()`, `darkestTone()`) are the handheld's lightest and darkest green while the tint is on, and white and black while it is off.

**`gridded`** is the dot matrix. The gap is the outer `kGridEdge` (0.15) of a Game Boy pixel on each side, by a `smoothstep`, read from the position inside the pixel as `frac(uv * (uViewportW, uViewportH))`. In the gap the color is moved toward the lightest tone — the panel's light backing showing between the pixels — by `gridStrength` times the pixel's darkness (`1 - luminance`). A dark pixel's gaps come out light lines; a light pixel's gaps are already the backing's tone and show almost nothing, so a light background carries no grid.

**`grain(cell)`** is a fixed value from 0 to 1 for a pixel's integer coordinate: an integer hash of the coordinate alone. It is the same on every frame — the backing does not move, and a stage has no clock — and the same on every platform, since unsigned integer arithmetic has no rounding.

**`composedSize(uv)`** is how many pixels the picture is composed at, across and down, read from how far `uv` moves from one fragment to the next (`ddx` / `ddy`). On the output grid that is the composed picture — 640 × 576 in a 4x window. On the viewport grid `uv` holds still inside a Game Boy pixel and the answer is the viewport's own size, 160 × 144, or 256 × 144 in two-player play. It is taken at the top of `main`, before any branch, so every fragment of a quad agrees.

**`lit`** is the texture. `across` runs from 0 at the top-left corner to 1 at the bottom-right (`(uv.x + uv.y) / 2`), and the color is biased by `lightFalloff * (across - 0.5)`: toward the lightest tone, and so flatter, at the top-left, toward the darkest at the bottom-right, untouched along the diagonal between. The grain then scales it by `1 + lightGrain * (grain - 0.5)`, one grain value per composed pixel.

The grid and the grain read positions inside a Game Boy pixel, which the renderer hands a stage only on its output grid ([below](#the-evaluation-grid)). The shadow and the texture's falloff read whole pixels and show on both grids.

The history advances with every frame drawn, each object at the place it was drawn, so a trail follows its object one frame behind at any refresh. The first frame the stage runs, and any pixel it did not write on the frame before, reads the source itself. The history starts afresh when the picture changes size, as two-player play starts and ends ([rendering.md](rendering.md#the-picture--srcsystemspictureh-srcrenderpictureh)), so no trail crosses the change.

## The C++ side — `src/render/dmg_mode.h`

Namespace `kirpich::render`.

```cpp
inline constexpr float kDmgGhostLightening = 0.8f;
inline constexpr float kDmgGhostDarkening  = 0.3f;
inline constexpr float kDmgGridStrength    = 0.35f;
inline constexpr float kDmgShadowStrength  = 0.25f;
inline constexpr float kDmgLightFalloff    = 0.15f;
inline constexpr float kDmgLightGrain      = 0.15f;
inline constexpr float kDmgContrastReach   = 0.6f;
inline constexpr const ShadeRamp& kDmgGreenRamp = kShadeRamps[kDmgGreenRampIndex];

[[nodiscard]] constexpr float dmgContrastShift(std::uint8_t contrast) noexcept;
[[nodiscard]] constexpr bool dmgDrawsInsidePixels(const kirpich::Settings& s) noexcept;
[[nodiscard]] constexpr retropp::EvaluationGrid evaluationGridFor(const kirpich::Settings& s) noexcept;
[[nodiscard]] retropp::PostProcessStageId registerDmgModeStage(retropp::Renderer& renderer);
[[nodiscard]] std::optional<retropp::ScreenSpaceEffect> dmgModeEffect(
    const kirpich::Settings& s, retropp::PostProcessStageId stage);
void putDmgLook(retropp::FrameDrawState& frame, const retropp::ScreenSpaceEffect& look,
                retropp::PixelSize picture, retropp::Canvas canvas);
```

The constants belong to the look, not to the player: the settings say which parts are drawn and where the wheel stands, and these say how strong a part is and how far the wheel turns.

- The ghosting keeps 0.8 of the panel's last picture per tick where a pixel is lightening, so the dark a piece leaves behind falls to 80%, 64%, 51%, 41% and 33% over the five ticks after it and is near gone after about ten; and 0.3 where a pixel is darkening, so new dark reaches 70% of the way in one tick and 91% in two.
- The grid lightens a black pixel's gaps 35% of the way to the backing.
- The shadow darkens the pixel down and to the right of a black one by 25%.
- The texture biases the lit corner 7.5% toward the lightest tone and the far corner 7.5% toward the darkest (`kDmgLightFalloff` times half the diagonal), and its grain moves each pixel's brightness by up to 7.5% either way.

`dmgContrastShift` turns a setting on the wheel into the shader's `contrast`: 0 at `kDmgContrastNeutral` (5), `-kDmgContrastReach` at 0 and `kDmgContrastReach` at 10, in even steps. A setting past 10 reads as 10.

`kDmgGreenRamp` is the catalog's second ramp, `kDmgGreenRampIndex` in `src/render/palettes.h`, "the green of the original handheld's screen". A `static_assert` pins its lightest shade to `{155, 188, 15}`, so a reordered catalog fails to compile rather than tinting the picture some other color.

### `registerDmgModeStage(renderer)`

```cpp
return renderer.registerPostProcessStage("shaders/dmg_mode.frag.hlsl");
```

Registers the stage once and returns its handle. The path is a string literal at the call, relative to `src/`, because the build reads it out of this call ([The build](#the-build)). It throws `std::runtime_error` if no shader was compiled for the path — the registration was not seen by the scan.

### `dmgModeEffect(settings, stage)`

The effect a frame carries while the look is `ALL` or `CUSTOM`, and `std::nullopt` while it is `OFF`. Pure: the same settings give the same effect. Each part sets its own parameters and no other's.

```cpp
if (s.dmg.enabled == kirpich::DmgEnabled::OFF) return std::nullopt;
const kirpich::DmgParts parts = kirpich::dmgPartsDrawn(s);
return retropp::ScreenSpaceEffect{
    .kind            = retropp::ScreenSpaceEffectKind::Custom,
    .customShader    = stage,
    .tintOn          = parts.tint ? 1.0f : 0.0f,
    .ghostLightening = parts.ghost ? kDmgGhostLightening : 0.0f,
    .ghostDarkening  = parts.ghost ? kDmgGhostDarkening : 0.0f,
    .gridStrength    = parts.grid ? kDmgGridStrength : 0.0f,
    .contrast        = dmgContrastShift(s.dmg.contrast),
    .shadowStrength  = parts.shadow ? kDmgShadowStrength : 0.0f,
    .lightFalloff    = parts.texture ? kDmgLightFalloff : 0.0f,
    .lightGrain      = parts.texture ? kDmgLightGrain : 0.0f,
    .tintDarkest     = /* kDmgGreenRamp.darkest, each channel / 255, w 1 */,
    // .tintDark, .tintLight, .tintLightest the same way
};
```

The four colors are filled whether or not the tint is on; `tintOn` decides whether the shader uses them. The designated initializers follow the cbuffer's order, which is the order the build reflects the fields in.

### `putDmgLook(frame, look, picture, canvas)`

Puts the look into the frame, called after the frame is placed in the picture (`placeInPicture`, [rendering.md](rendering.md#the-picture--srcsystemspictureh-srcrenderpictureh)), which would otherwise move it with the screen. Under `Canvas::Picture` the frame is the picture alone and the look is a whole-frame effect, `frame.postEffects`. Under `Canvas::Output` the frame covers the whole screen, and the look goes in one frame region, keyed `"dmg-look"`, shaped over the picture — `ShapePoints::rectangle({0, 0}, picture.width, picture.height)` — so the room around the picture, and the on-screen buttons drawn there, stay as they are. The stage's history is kept inside the region.

### `evaluationGridFor(settings)` and `dmgDrawsInsidePixels(settings)`

`dmgDrawsInsidePixels` is whether the look draws a part that reads inside a Game Boy pixel: `dmgPartsDrawn(s).grid || dmgPartsDrawn(s).texture`. `evaluationGridFor` returns `retropp::EvaluationGrid::Output` while it does and `retropp::EvaluationGrid::Viewport`, the engine's default, otherwise.

## The evaluation grid

On the engine's default `Viewport` grid, a custom stage's `main()` receives the center of the Game Boy pixel its fragment falls in, so every fragment of a pixel computes the same value and the result is crisp. That is exactly what the grid and the grain cannot use: the grid needs to know where inside a pixel a fragment is, and the grain varies from one composed pixel to the next. On the `Output` grid `main()` receives the fragment's true position, and both can be drawn. On the viewport grid the grain falls back to one value per Game Boy pixel.

Two engine facts decide what they look like:

- **The renderer composes at the window's whole scale**, not at the picture's own size, while its automatic interpolation is on — the engine's default, which this port keeps: a 4x window composes 4 × 4 fragments per Game Boy pixel, a 1080p fullscreen picture 7 × 7, up to the engine's cap of 16. So the grid is drawn per Game Boy pixel and scales with the picture, and the grain is as fine as the composed picture. In a 1x window there is one fragment per pixel, nothing inside it to lighten, and the grid does not show.
- **The evaluation grid is renderer-wide.** While it is `Output`, every other path the engine evaluates analytically resolves per output pixel too. In this game that is the ghost piece's silhouette and every `ColorFill` region (the color swatches on the palette screens): their edges are computed per output pixel rather than snapped to the Game Boy's pixels. At integer scaling an edge lands on the same pixels either way; at a fractional fit it can land between two output pixels and come out softer. That is the cost of the grid and the texture, and it holds only while one of them is drawn.

The grid is set when the settings change, never per frame ([settings.md](settings.md#applying-a-change)):

```cpp
// main.cpp, the startup EngineConfig
.evaluationGrid = kirpich::render::evaluationGridFor(settings),

// main.cpp, the end of applySettings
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

The settings screen's palette row is locked with it: its label is drawn dimmed, it carries no arrow, and a press on it opens nothing and cues nothing. The `(dmg tint)` note stands under it in place of `(rotating)` ([The notes](#the-notes)). The Palette screen locks its own selector the same way — the row reads `dmg`, dimmed and with no arrows — should it be reached while the lock holds. So does the icon editor's palette, which shows its canvas in the green ([player-profile.md](player-profile.md#the-icon-editor)). The settings-screen side is in [settings.md](settings.md#the-drawn-parts).

## How the host uses it — `src/main.cpp`

The stage is registered once, after the art is uploaded:

```cpp
const retropp::PostProcessStageId dmgStage = kirpich::render::registerDmgModeStage(renderer);
```

Every frame the render callback submits goes through one closure, so the look is on every screen or on none, the DMG screen included. It covers the whole picture, the opponent's side and the margins of two-player play with it:

```cpp
const auto submit = [&renderer, &settings, &game, &touchControls,
                     dmgStage](retropp::FrameDrawState& frame) {
    // ... the frame placed in the picture that is up - see rendering.md
    if (const auto look = kirpich::render::dmgModeEffect(settings, dmgStage)) {
        kirpich::render::putDmgLook(frame, *look, picture.size(), renderer.canvas());
    }
    touchControls.draw(frame, renderer);
    renderer.renderFrame(frame);
};
```

The canvas is `Canvas::Picture` on the desktop and `Canvas::Output` on Android, where the on-screen buttons sit in the room around the picture ([rendering.md](rendering.md#the-host--srcmaincpp)).

While the look is on, the engine composes every frame, since a trail can still be fading on a screen where nothing moves. The effect is content the frame declares, read from the settings at each submission the way the ghost piece is, and the renderer keeps no state for it. What the renderer does keep — the evaluation grid — is set in `applySettings`.

## The screen

The player sets the look on the DMG screen, below the Display screen: Down from the Display screen's last row opens it, and Up on its first row or B returns there with the cursor on `aspect`. The walk and the input are described with the other settings screens in [settings.md](settings.md#the-dmg-screen); this section covers the picture.

```cpp
// src/render/screens/dmg_screen/screen.h, namespace kirpich::render
[[nodiscard]] Layers DmgScreen(const kirpich::DmgScreenState& ui, const kirpich::Settings& s,
                               bool blinkOn, const TileAtlas& atlas);
```

`DmgScreen` returns two layers: `dmg-backdrop`, the backdrop with a brick wall down each edge (`PreviewBackdrop`), and `dmg-content` at z 10 holding the up page arrow, the heading `dmg mode`, the seven rows, the blinking cursor, the seven pieces (`PiecePreview`) and the sliding piece. Everything draws through the palette in use, `paletteIndexOf(s)` — the handheld's green while the tint is drawn. Neither layer carries a region or an effect: the frame carries the look over the whole screen, as on every other screen, so the player sees the rows, the walls and the pieces through it while setting it.

**The rows.** Each is the shared `Selector` (`src/render/components/selector.h`), with the options `dmgRowOptions` gives it (`row_options.h` in the screen's folder): the label at x 24, the option at x 96, the left arrow at x 88 while there is an option before it and the right arrow at x 144 while there is one after it. The rows stand 8 pixels apart from y 24, directly under the heading; the cursor is a hyphen at x 8.

| Row | Reads | Arrows |
|---|---|---|
| `enabled` | `off`, `all` or `custom` | left unless `off`; right at `off`, and at `all` while `custom` is offered |
| `tint`, `ghost`, `grid`, `shadow`, `texture` | `on` or `off` — every part on at `all`, the custom parts otherwise (`dmgPartsSelected`) | left while `on`, right while `off` |
| `contrast` | its number, `0` to `10` | left above 0, right below 10 |

While the look is `OFF` the five part rows and the contrast row are locked (`dmgPartsLocked`): drawn through `DimGlyphs`, label and value alike, with no arrows.

**The band.** The walls' interior below the rows — x 8 to 152, y 80 to 136 — holds the seven pieces, at the place every screen draws them, and the sliding piece.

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
| `(dmg mode)` (`DmgNote`, `dmg_note.h`) | while the look is not `OFF` | under the display row: x 24, y 48 |
| `(dmg tint)` (`DmgTintNote`, `dmg_tint_note.h`) | while the palette is locked | under the palette row, in place of `(rotating)`: x 24, y 72 |

Each draws only while the page shown is the one holding its row. `SettingsScreen` (`src/render/screens/settings/screen.h`) places them, and draws the label of each locked row dimmed, which is the palette row's while the palette is locked ([settings.md](settings.md#the-drawn-parts)).

## The build

```cmake
retropp_autocompile_shaders(kirpich-lib)
```

One call in `src/CMakeLists.txt`, after the routine scan. It reads the target's sources for `registerPostProcessStage(...)` calls, compiles each `.hlsl` they name to the platform's GPU bytecode, reflects its cbuffer onto `ScreenSpaceEffect`, and bakes it into a generated registry that links into the binary — no shader file ships beside the game. The scan is a configure-time read, so **re-run CMake after adding a registration or changing a cbuffer**. A path the scan does not see (spelled in a header, built from a variable) has no compiled shader behind it, and `registerPostProcessStage` throws at startup.

## Where to change things

| To change | Edit |
|---|---|
| how long the dark a piece leaves behind lingers | `kDmgGhostLightening` in `src/render/dmg_mode.h` (0 to 1; higher lingers longer) |
| how quickly new dark snaps in | `kDmgGhostDarkening` in `src/render/dmg_mode.h` (0 to 1; lower snaps in faster) |
| how far a dark pixel's gaps lighten | `kDmgGridStrength` in `src/render/dmg_mode.h` (0 to 1) |
| how far into a pixel the gap reaches | `kGridEdge` in `src/shaders/dmg_mode.frag.hlsl` |
| how dark a pixel's shadow is | `kDmgShadowStrength` in `src/render/dmg_mode.h` (0 to 1) |
| which neighbor casts the shadow | `caster` in `shadowed`, `src/shaders/dmg_mode.frag.hlsl` |
| how far the texture's light falls from corner to corner | `kDmgLightFalloff` in `src/render/dmg_mode.h` |
| which corner is lit | `across` in `lit`, `src/shaders/dmg_mode.frag.hlsl` |
| how strong the grain is | `kDmgLightGrain` in `src/render/dmg_mode.h` |
| the grain's pattern, or its size | `grain`, and the `speck` coordinate in `lit`, in `src/shaders/dmg_mode.frag.hlsl` |
| how far the contrast wheel turns | `kDmgContrastReach` in `src/render/dmg_mode.h` (0 to 1) |
| the contrast's range or middle | `kDmgContrastMin`, `kDmgContrastMax` and `kDmgContrastNeutral` in `src/state/settings.h` |
| the green the tint maps onto and the palette locks to | `kDmgGreenRampIndex` and its ramp in `src/render/palettes.h` — the shader reads it from there, and the Palette screen shows the same ramp |
| how brightness is walked onto the greens | `luminance` and `greens` in `src/shaders/dmg_mode.frag.hlsl` |
| which settings turn which part on | `dmgPartsSelected` and `dmgPartsDrawn` in `src/state/settings.h`, `dmgModeEffect` in `src/render/dmg_mode.cpp` |
| when the palette is held to the green | `paletteLocked` in `src/state/settings.h` |
| when the renderer evaluates on the output grid | `dmgDrawsInsidePixels` and `evaluationGridFor` in `src/render/dmg_mode.h` |
| the settings' defaults or their bytes | `DmgMode` and the codec in `src/state/settings.{h,cpp}` — a byte change is a schema change ([settings.md](settings.md#the-save-document)) |
| another custom stage | a new `.hlsl` in `src/shaders/`, registered by its literal path from a `.cpp` in `kirpich-lib`, then re-run CMake |
| how far the screen's piece slides | `kDmgSlideSpan` in `src/render/screens/dmg_screen/dmg_screen_state.h`; the layout checks it still fits the band |
| how fast it slides, or how it turns | `advanceSlide` in `src/render/screens/dmg_screen/dmg_screen.cpp` |
| which piece slides, and on what track | `kSlidingPieceKind`, `kSlidingPieceTrackX` and `kSlidingPieceY` in `src/render/screens/dmg_screen/layout.h` |
| the DMG screen's heading, rows or columns | `layout.h` beside the screen |
| the lines the settings screen's notes stand on | `kDmgNoteY` and `kPaletteNoteY` in `src/render/screens/settings/layout.h` |

## Status

Complete. The look is `OFF` by default and is set from the DMG screen.

On Android, under `Canvas::Output`, the stage's coordinates and viewport size span the whole screen rather than the picture, so the texture's light falloff, the shadow's first row and column, and the grid's and the grain's alignment follow the screen's edges, not the picture's. The look's reach is the picture there all the same.
