# Rendering

How Kirpich gets a picture on screen: the calls a screen makes to set its background up, the routine that draws the game's objects, the bridge that turns both into layers, the two pictures those layers are drawn into, and the host that ties the whole program together.

Screens the port builds from its own components reach the frame another way; [declarative-screens.md](declarative-screens.md) covers them. Everything from [The picture](#the-picture--srcsystemspictureh-srcrenderpictureh) on applies to both.

## The model in one paragraph

Two things are drawn, and both are reads of simulation state. The **displayed map** is the background: `DisplayState` holds two 32 × 32 grids of tile indices, names the one on screen, and the visible part is its top-left 18 rows × 20 columns. The **object buffer** is everything else: `EngineState::oam` holds forty hardware object entries, filled by the sprite renderer from the game's sixteen sprite descriptors. Drawing is resolving each of those to a picture and submitting two layers, so there is no render-side state to keep in step. The picture they are drawn into is the Game Boy's 160 × 144, or 256 × 144 in two-player play, where the added width holds the opponent's field.

## Setting a screen up — `src/systems/screen.h`

Two calls, both writing simulation state. A screen handler makes them before anything else.

```cpp
#include "systems/screen.h"
#include "data/tilemaps.h"

kirpich::systems::loadTileSheet(game.display, kirpich::TileSheet::GAMEPLAY);
kirpich::systems::loadScreenTilemap(game.display, kirpich::kConfigScreenTilemap);
```

### `loadScreenTilemap`

```cpp
void loadScreenTilemap(DisplayState& display, const ScreenTilemap& tilemap);  // the first map
void loadScreenTilemap(BackgroundMap& map, const ScreenTilemap& tilemap);     // a chosen map
```

Stamps a full-screen backdrop into rows 0–17, columns 0–19 of a map, the part the display shows, and leaves every other cell alone. The round init uses the second form to put the gameplay backdrop in the second map as well, which is what the paused screen shows.

`ScreenTilemap` is `std::array<std::array<std::uint8_t, kTilemapScreenCols>, kTilemapScreenRows>` — 20 × 18, the shape the nine full-screen backdrops share. The other thirteen stored maps ([tilemaps.md](tilemaps.md)) are banners, field overlays, window blocks, tower columns, and the congratulations strip; they have other shapes and other consumers.

**A backdrop never touches the board.** The board (`PlayingFieldState`, [playing-field-state.md](playing-field-state.md)) is the game's own copy of the playing field, and collision and locking read it. Both gameplay backdrops draw the field's walls in columns 1 and 12 and leave columns 2–11 as spaces, which is the picture of an empty field; the round init fills the board behind it separately.

### `loadTileSheet`

```cpp
void loadTileSheet(DisplayState& display, TileSheet sheet);
```

Records which tile art is loaded, which a tile index cannot be resolved without: index `$30` is one glyph with the copyright art loaded and another with the gameplay art. `TileSheet` is `COPYRIGHT_TITLE`, `GAMEPLAY`, or `MULTIPLAYER_BURAN`, the art of the launch scenes and the two-player result screens. It boots to `COPYRIGHT_TITLE`, the art the game's first screen loads.

Call it wherever the original calls a tile loader, and with the art that loader loads. A screen entered from one that has loaded the right art makes no call: the difficulty screens and the one-player round init take the gameplay art the config screen loaded. The per-screen table is in [`../contracts/screen.md`](../contracts/screen.md) §4.

### `writeMapText`

```cpp
void writeMapText(BackgroundMap& map, std::size_t row, std::size_t col, std::string_view text);
```

Spells text into a map row through the character map, for the words the port writes into a map itself. Text the font cannot spell writes nothing at all, and text past the twentieth cell is clipped.

## Drawing the objects — `src/systems/sprite_renderer.h`

Namespace `kirpich::systems`. This is a simulation routine, not part of the bridge: it reads the game's sprite descriptors and writes the game's object buffer, and knows nothing about the engine.

Four entry points, each a fixed choice of which descriptors to draw and where in the buffer to start. A handler calls them exactly where the original does — see [`../contracts/sprite-renderer.md`](../contracts/sprite-renderer.md) §3 for the sites and for the paths that deliberately do not redraw.

```cpp
#include "systems/sprite_renderer.h"

kirpich::systems::renderCursors(game);             // descriptors 0-1, from entry 0
kirpich::systems::renderActivePieceSprite(game);   // descriptor 0, at entry 4
kirpich::systems::renderPreviewPieceSprite(game);  // descriptor 1, at entry 8
kirpich::systems::renderSprites(game, 10);         // descriptors 0-9, from entry 0
```

All four take `GameContext&` and return `void`. `renderSpriteRange(game, firstSlot, count, oamStart)` is the general form the four are written in terms of.

Each descriptor contributes one entry per part of its composed sprite ([sprites.md](sprites.md)), and the buffer cursor **runs on across descriptors** — it is not reset per descriptor, so a wider sprite pushes everything after it along. Entries the walk does not reach keep what they held; a caller that wants a blank buffer calls `clearOamObjects(game)` first ([menu-screens.md](menu-screens.md)).

A hidden descriptor is drawn, not skipped: every part is written with its real column, tile and attributes, and only its row is replaced by `kHiddenSpriteY`. The piece system depends on that.

`spritePartPosition(slot, sprite, part)` returns the composed `SpritePosition { y, x }` for one part. It is the placement arithmetic on its own, and the piece system consumes it to work out which board cells the active piece covers — the two share one implementation, since in the original collision reads back what the renderer drew.

## The bridge — `src/render/`

Namespace `kirpich::render`. The only code that knows both Kirpich's types and the engine's.

### Uploading the art

```cpp
#include "render/tile_atlas.h"

kirpich::render::TileAtlas tiles = kirpich::render::uploadTileAtlas(renderer);
kirpich::render::updateCustomPalette(renderer, tiles, palettes.working);
```

Uploads all four extracted sheets, the port's own two, and every palette, once, and returns their handles. Call it after the assets are present and before the first frame. It throws whatever the engine's loaders throw when a file is missing or will not decode.

`TileAtlas` holds the four sheets' `retropp::AtlasId`s and a fifth, `glyphExtras`: the glyphs the font lacks (`src/render/glyph_extras.h`), built from index planes in source in the font's own convention (index 0 the ink, 1 the background), so they draw through the font palettes. The glyphs stand side by side, one 8 × 8 cell each:

| Cell | Glyph |
|---|---|
| 0 | the asterisk |
| 1 | the colon |
| 2, 3 | the opening and closing parentheses |
| 4–7 | the dropped-link notice's warning icon, in four quarters |
| 8 | the underscore |
| 9 | the vertical bar |
| 10 | the underline a run of text can carry |
| 11–14 | the question mark that stands for a player with no username, in four quarters |
| 15–18, 19–22, 23–26, 27–30, 31–34 | the icon editor's pencil, eyedropper, fill, palette and grid, each in four quarters |
| 35 | one tile of the icon editor's pixel grid |
| 36, 37, 38 | the icon editor's menu button, its undo arrow, which mirrored is its redo arrow, and the back arrow a screen has for the mouse |
| 39 | the question mark a run of text draws for `?` |
| 40 | the exclamation mark a run of text draws for `!` |
| 41, 42 | the glasses a watcher of a room's match sees in the bar, a 16 × 8 picture in two halves, left then right (`kGlassesArt`) |

The sixth sheet is `solid` (`src/render/solid_cells.h`): four flat 8 × 8 tiles, tile `i` filled with index `i`, and a fifth, `kTransparentCell`, a checkerboard of indices 0 and 1, with no index see-through. The game's art has no solid tile, so a grid of single shades — the icon editor's canvas, where the checkerboard is a transparent pixel — is drawn from it. The checkerboard is drawn through `transparentChecker`, a two-entry palette of grey and white (`kCheckerColors`) uploaded once and never changed.

`marioShoulders`, `luigiShoulders` and `luigiArmsUpShoulders` are optional: the three 16 × 8 pictures of the big winner's shoulders, loaded from `assets/gfx/default/mario-shoulders.png`, `luigi-shoulders.png` and `luigi-shoulders-arms-up.png` with index 4 their one hole, and empty when a picture is missing or will not decode ([player-profile.md](player-profile.md#the-winners-shoulders)). `marioRaisedHand` is the same for the hand the big Mario raises, from `assets/gfx/default/mario-raised-hand.png` ([player-profile.md](player-profile.md#the-winners-raised-hands)), and `luigiRaisedArm` for the lower part of the arm the big Luigi raises, an 8 × 8 picture from `assets/gfx/default/luigi-raised-arm.png` ([player-profile.md](player-profile.md#luigis-raised-arms)).

Per shade ramp the atlas holds a `RampPalettes` of nine `retropp::PaletteId`s — plus two live sets whose colors change in place under the same handles. `custom` is the player's own palette, which `updateCustomPalette` writes ([settings.md](settings.md#the-custom-set)). `rotation` is the palette a round is drawn through while its palette follows the level, which `updateRotationPalette` writes; the host's per-tick reconcile is its only writer ([settings.md](settings.md#the-frames-palette)). Index `kCustomRamp` selects the first and `kRotationRamp` the second, and `customShades` / `rotationShades` record what each currently draws. Both are arranged as a built-in ramp's set is:

| Palette | Entries | Used by |
|---|---|---|
| `font` | 2 | background cells drawn from the font |
| `content` | 4 | background cells drawn from a content sheet |
| `fontDim` | 2 | the font inked in the light shade — how a screen grays a choice that is not selected |
| `fontSprite` | 2 | objects drawn from the font |
| `sprite0` | 4 | objects, plain ramp |
| `sprite1` | 4 | objects, the variant the ending's dancers select |
| `fontSpriteDim`, `spriteDim` | 2, 4 | objects inked in the light shade — an object present but not active |
| `fontSpriteSelected` | 2 | the font as an object, inked in the dark shade — text being edited |

Backgrounds and objects cannot share a palette: an object's lowest hardware color is see-through rather than a shade. The extracted art counts down from the darkest shade, so the see-through color is the **last** entry of each object ramp, never the first. The two object ramps differ in one place: the variant draws the second-darkest color lightest. The font needs no variant, because its tiles carry only the darkest color and the see-through one, on which both object palettes agree.

**The dim pair fades within the ramp rather than swapping to another one**, which is what makes the distinction hold for every ramp. Twenty-nine of the eighty declare `mayBottomOutAtBlack`; on those, an object drawn through some other ramp's darkest shade is the same black as one drawn through this ramp's, so a difference carried by hue alone is not visible at all.

Each ramp's set is uploaded at startup, so switching ramps is choosing between sets — nothing is uploaded or released when a player changes one.

**`preview` is a palette on its own, not a set**: four entries, darkest first, which the icon editor's canvas and its pixel grid alone are drawn through. `updatePreviewPalette(renderer, tiles, shades)` changes it in place and records the colors in `previewShades`; the editor calls it when it opens and when its palette is stepped. No palette index names it, so nothing else can be drawn in it.

**One kind of sheet is uploaded after startup**: a player's icon, through `uploadIcon` (`src/render/icon_sheet.h`), which uploads the new one and releases the one it replaces ([player-profile.md](player-profile.md#the-pictures)).

### Resolving a tile index

```cpp
const kirpich::render::ResolvedTile art =
    kirpich::render::resolveTile(index, game.display.sheet, tiles, ramp);

const kirpich::render::ResolvedTile obj =
    kirpich::render::resolveSpriteTile(index, game.display.sheet, entry.palette1, tiles, ramp);
// .atlas, .cell, .palette

const kirpich::render::ResolvedTile faded =
    kirpich::render::resolveDimSpriteTile(index, game.display.sheet, tiles, ramp);
```

`ramp` defaults to `kDefaultShadeRamp`. All three are `noexcept` and none can fail: an index with no art under the current sheet resolves to the empty cell rather than throwing. `resolveSpriteTile` picks the same sheet and cell as `resolveTile` — objects index the same tile block — and differs only in the palette, which follows `palette1`. `resolveDimSpriteTile` takes the ramp's dim object palette instead, for an object that is present but not active, such as a badge not yet earned. `locateTile(index, sheet)` is the pure part all three are built on and returns `TileLocation { TileSource source; std::uint16_t cell; }`.

| Indices | `COPYRIGHT_TITLE` | `GAMEPLAY` | `MULTIPLAYER_BURAN` |
|---|---|---|---|
| `$00`–`$26` | font, cell = index | font, cell = index | that sheet, cell = index |
| `$27`–`$2F` | copyright art, cell = index − `$27` | copyright art, cell = index − `$27` | that sheet, cell = index |
| `$30` and up | copyright art, cell = index − `$27` | gameplay art, cell = index − `$30` | that sheet, cell = index |
| past the real art | empty cell | empty cell | empty cell |

`kContentTileBase` (`$27`), `kGameplayTileBase` (`$30`), `kCarriedCopyrightTiles` (9), and the per-sheet tile counts are all in `tile_atlas.h`. The nine-tile overlap matters: the empty cell is `$2F`, the last of the nine, so a blank cell is the same picture under both of the first two sheets. Shortening the overlap would change every blank cell on a gameplay screen.

### Composing a frame

```cpp
#include "render/background.h"
#include "render/sprites.h"

std::vector<retropp::TileCell> cells;     // both held across frames
std::vector<retropp::Sprite>   sprites;

kirpich::render::composeBackground(game.display, tiles, cells, paletteIndex);
kirpich::render::composeSprites(game.engine, game.oamSources, game.display.sheet, simTicks,
                                tiles, sprites, paletteIndex);

retropp::FrameDrawState frame;
frame.layers.push_back(kirpich::render::backgroundLayer(cells, kViewport));
frame.layers.push_back(kirpich::render::spriteLayer(sprites, kViewport));
submit(frame);
```

`paletteIndex` is the palette this frame draws through, `framePaletteIndex`'s answer ([settings.md](settings.md#the-frames-palette)), read once at the top of the render callback.

`composeBackground` reads `DisplayState`, not the board — the displayed map is what is on screen, and which of the two maps that is (`displayedMap()`) is the display's answer. The board is the game's own copy of the field, and the two differ whenever an effect lives in the gap between them. It resizes `cells` to 360 (20 × 18) and fills it row-major.

`composeSprites` clears `sprites` and appends one per buffer entry that puts a pixel on the Game Boy's screen (`onScreen(x, y)`). Entries that draw nothing are left out entirely, so the count varies per frame. Writing into caller-held vectors rather than returning them keeps per-frame allocation out of the loop. Its last argument, `hidden`, names entries to leave out whatever they hold, and defaults to none; the host passes the big winner's head while a player's icon stands in for it, and Mario's raised hands while their picture does (`winnerHeadObjects`, `winnerHandObjects`, [player-profile.md](player-profile.md#the-winners-shoulders)).

`backgroundLayer` wraps the cells as key `"background"` at z 0, `TileWrap::Blank`; `spriteLayer` wraps the sprites as key `"sprites"` at z 1. Both are sized to the viewport they are given and parked at the origin, and the host sizes every layer again to the picture it draws into ([The picture](#the-picture--srcsystemspictureh-srcrenderpictureh)). **Both borrow their vector** — the engine's layer content holds a span valid only for the `renderFrame` call that consumes it — so the vectors must outlive that call. Do not hand either a temporary.

`simTicks` must increment once per simulation tick. It goes into every object's name, and a name the renderer has not just seen is what stops it easing an object from its previous position into its new one. Every object in this game steps a whole tile at a time, so a move must arrive rather than glide; passing a constant here makes objects glide between their steps, and passing a value that repeats within a few ticks makes them do it intermittently. An object's name also carries which descriptor, sprite and part it is, so that two objects in one frame are never confused for each other — the renderer records that as it writes.

This game does not scroll: the visible part of the map and the Game Boy's screen are the same size.

### The ghost piece — `src/render/ghost_piece.h`

A shadow of the falling piece on the row it would land on, off unless it is asked for: by the player's setting (`Settings::ghostPiece`) in a one-player round, and by the host's rule (`GameRules::ghost`, [two-player.md](two-player.md#the-rules)) in a two-player round, for both players. It is presentation only: nothing in the simulation reads it.

```cpp
#include "render/ghost_piece.h"

retropp::DrawLayer background = kirpich::render::backgroundLayer(cells, kViewport);
if (kirpich::render::ghostPieceOn(game, settings)) {
    background.regions =
        kirpich::render::ghostPieceRegions(game, tiles, simTicks, paletteIndex);
}
frame.layers.push_back(std::move(background));
```

| Call | Answers |
|---|---|
| `ghostPieceOn(game, settings)` | Whether the shadow is asked for: the host's rule in `TWO_PLAYER_GAME`, the player's setting in every other state |
| `ghostDropRows(game)` | Rows the piece would fall before coming to rest |
| `ghostVisible(game)` | Whether a shadow belongs on screen this frame |
| `ghostShadowCells(game)` | The board cells the shadow occupies — four, or none |
| `ghostPieceRegions(game, atlas, tick, ramp)` | The regions themselves |

**The shape comes from the piece's own sprites.** Each part of the falling piece is already a placed sprite, and `retropp::Sprite::maskShape(n, Space::Layer)` hands back that sprite's coverage as a polygon carrying its flips, rotation, transform and placement. The shadow moves that polygon down and fills it, so it cannot disagree with the piece about what shape a piece is. The sprites it asks are built through `oamEntrySprite`, the same call that builds the frame's own, with `includeOffScreen` set: three quarters of an upright piece sits above the first row at the top of the field, and all of it is inside the field at the row it lands on.

**The regions belong to the background layer, not the frame.** A frame region grades the composited picture, objects included, so a shadow attached there grades the piece as well.

**The shadow and the piece never share a cell**, and depth is not what achieves that. A piece block is see-through in its middle — an object's lightest color is transparency rather than a shade — so a shadow under a block shows through the block's own holes and tints it whatever order the two draw in. `ghostVisible` therefore withdraws the shadow entirely the moment any of its four cells would coincide with a cell the piece occupies, which also covers a piece already at rest.

**The landing row is the lock's answer.** The walk steps the piece down and asks the same emptiness test `detectCollision` uses, so the shadow can never sit where the piece could not stop. Rows step *around* the board rather than off the end of it, matching the eight-bit arithmetic a board row is derived by — a cell above the playing field is row 29, 30 or 31, not a negative number.

`ghostPieceRegions` needs the tile art uploaded, since a sprite resolves its coverage against its uploaded sheet. The other calls read game state and settings alone.

`ghostVisible` also answers false outside `NORMAL_GAMEPLAY` and `TWO_PLAYER_GAME`, while the piece is hidden, and while the round is paused. A one-player pause shows the second map; a two-player pause is drawn over the first (`twoPlayerPauseShown`).

### What joins the two layers

Some of what is drawn over the cartridge's screens is neither a cell nor an object. The host adds it to the frame's two layers as it composes them, each behind its own test of the game's state:

| Added | To | Page |
|---|---|---|
| the falling piece's shadow | the background layer's regions | [above](#the-ghost-piece--srcrenderghost_pieceh) |
| the white under a stacked title's two names, on the two-player height screen | the background layer's regions | [two-player.md](two-player.md#the-names-and-the-icons) |
| the heart-mode indicator | the sprites | [below](#the-heart-mode-indicator--srcrenderheart_indicatorh) |
| the players' icons, the stacked title's names, and the result screens' names and icons | the sprites | [two-player.md](two-player.md#the-names-and-the-icons) |
| the opponent's falling piece | the sprites | [two-player.md](two-player.md#where-it-is-drawn) |
| the Type C difficulty screen's six rise values | the sprites | [rising-floor.md](rising-floor.md) |
| the one-player selection screens' back and forward arrows, while the mouse is over the picture | the sprites | [menu-screens.md](menu-screens.md#the-mouse) |
| the top-score name entry's up and down arrows, while the mouse is over the picture | the sprites | [high-score-state.md](high-score-state.md#typing-and-the-mouse) |

The background's regions are filled after its cells are drawn and before the sprites, so a region covers the screen's pattern and a sprite stands over the region. Both kinds share one vector: assign the shadow's first and insert the rest after it.

### The heart-mode indicator — `src/render/heart_indicator.h`

A heart beside a difficulty screen's heading while heart mode is on, saying that the round about to be picked falls at the shifted gravity. It is the glyph the panel draws beside the level digit during the round itself ([readouts.md](readouts.md)), so it needs no art of its own.

```cpp
#include "render/heart_indicator.h"

if (const auto heart = kirpich::render::heartIndicatorSprite(
        game.flow.gameState, game.flow.heartMode, tiles, paletteIndex)) {
    sprites.push_back(*heart);
}
```

| Call | Answers |
|---|---|
| `heartIndicatorShown(state, heartMode)` | Whether a heart belongs on screen this frame |
| `heartIndicatorSprite(state, heartMode, atlas, ramp)` | The sprite, or `std::nullopt` when it does not |

**It is declared, not written.** The frame hands over the sprite while the gate is true and nothing when it is false, and the engine takes what is no longer declared off the display. A tile written into the background map would have to be undone by every path out of every screen that could be showing it.

**The gate is heart mode being on and a difficulty screen being up** — all eight states of the three screens, plus `ENTER_TOP_SCORE`. Name entry draws no backdrop of its own: it paints over whichever difficulty screen it was entered from, whose heading is still on the display, so the heart belongs there too. `riseValuesShown` settles the same question for the Type C values.

**The place comes from the heading.** `kDifficultyHeadingRow` / `Col` / `Cols` (`src/systems/menu_screens.h`) are where all three screens name their mode, and the heart sits one cell past the last of them, nudged by `kHeartIndicatorXOffset` / `kHeartIndicatorYOffset`.

**It draws through an object palette**, whose lightest shade is see-through, so only the ink lands and the backdrop survives underneath. `CharTile::HEART` is `$27`, the first tile of the block the gameplay art carries over from the copyright-and-title art, so it resolves to that sheet under either.

## The picture — `src/systems/picture.h`, `src/render/picture.h`

Everything above is composed for the Game Boy's 160 × 144. The picture it is drawn into has two sizes:

| `Picture` | `viewportFor` | While |
|---|---|---|
| `GAME_BOY` | 160 × 144 | every one-player screen, the title, the connect screens and the profile screens |
| `TWO_PLAYER` | 256 × 144 (`kTwoPlayerPicture`) | two-player play, from the music screen to the title or the reset that ends it |

```cpp
// src/systems/picture.h, namespace kirpich::systems - what is on screen, from the game's state
[[nodiscard]] Picture pictureFor(const GameContext& game) noexcept;
[[nodiscard]] bool twoPlayerRoundOnScreen(const GameContext& game) noexcept;
[[nodiscard]] bool twoPlayerMatchOnScreen(const GameContext& game) noexcept;
[[nodiscard]] bool settingsOverTwoPlayerRound(const GameContext& game) noexcept;
[[nodiscard]] bool settingsOverSpectating(const GameContext& game) noexcept;
[[nodiscard]] bool roomMenuOverTwoPlayerRound(const GameContext& game) noexcept;
[[nodiscard]] bool hostsRoomRound(const GameContext& game) noexcept;

// src/render/picture.h, namespace kirpich::render - the viewport, and a frame placed in it
[[nodiscard]] constexpr retropp::ViewportResolution viewportFor(systems::Picture picture) noexcept;
[[nodiscard]] constexpr int screenOffsetX(retropp::ViewportResolution picture, bool roundOnScreen) noexcept;
void placeInPicture(retropp::FrameDrawState& frame, retropp::ViewportResolution picture, int offsetX);
```

`pictureFor` is `TWO_PLAYER` in the seventeen two-player states, the countdown before a round (`GET_READY`) and the two notices (`LINK_DROPPED`, `REMOVED_BY_HOST`) among them, on the end-of-match screen and on a room's Room Updates, tie-breaker screen and choice screen (`ROOM_RESULT`, `ROOM_UPDATES`, `ROOM_TIE_BREAK`, `ROOM_CHOICE`), while a seated player watches a room's match (`SPECTATING`), on the Room menu (`ROOM_MENU`) and another player's profile opened from it while the menu was opened from the watched match or over a room host's paused round (`roomMenuOverTwoPlayerRound`, centered as the settings over a round are), in the two game-over states while `multiplayer.isMultiplayer` is set, and under the settings screen or any screen it opens while those are over a two-player pause (`settingsOverTwoPlayerRound`) or over a watched match (`settingsOverSpectating`). The title screen's two-player flag is only its cursor, so it does not widen the picture.

`twoPlayerMatchOnScreen` is true while a match is the screen that is up, from the music screen to the result screens; it decides when a room's match crosses to its watchers ([rooms.md](rooms.md#the-watched-match)). `hostsRoomRound` is true while this copy hosts a room and plays a round of it, the copy whose pause offers the Room menu. Neither decides the picture.

**The game state names the handler the next tick runs**, which is not always the screen that is up. The height screen is still on the display in `INIT_2P_GAME`, and the final board is in `INIT_2P_VICTORY` and `INIT_2P_DEFEAT` for the forty ticks before the result screen is drawn. `twoPlayerRoundOnScreen` answers for the display: true from the tick that draws the round to the tick that draws over it. On `SPECTATING` it answers for the screen this copy last held of the match (`ScreenFrame::roundOnScreen`), so a watched round stands at the left with the challenger's field beside it, as the master's own does, and the winner's victory screen is centered ([rooms.md](rooms.md#the-watched-match)).

**Where a screen sits.** In the two-player picture a round is at the left, the countdown before it included, with the opponent's field in the 96 pixels beside it ([two-player.md](two-player.md#the-opponents-field)). Every other two-player screen stands alone and is centered, `kCenteredOffsetX` (48) pixels in, with black margins: the setup and result screens, the end-of-match screen, Room Updates, the tie-breaker screen and the choice screen, the dropped-link notice, the winner's victory screen a watcher of a room's match sees, and the settings screen and every screen it opens over a pause or over a watched match. A room's lobby, like the connect screens, is in the Game Boy's picture.

`placeInPicture` puts a finished frame where it belongs. It sizes every layer to the picture. With an offset it also moves each layer's scroll by `-offsetX`, moves the points of every region, the layers' and the frame's, by `+offsetX` — regions are in picture pixels, and a scroll does not move them — and appends `":centered"` to each layer's key, so a screen that changes place cuts to it rather than easing. It moves a region's points alone: a region with a curve, a curve mask, or a transform that turns or scales would need a move of its own.

**The mouse goes the other way.** `pointerInScreen(pointer, offsetX)` takes the offset off the cursor before a handler reads it, and a mouse over a margin or the opponent's field is not on the screen ([input.md](input.md#the-pointer)).

**When it changes.** The host compares `pictureFor(game)` with the picture in force at the end of every tick, and on a change sets `renderer.viewport(…)` and the window's size together. Both go into force with the next tick's frame. The fill — the scale mode and the pixel shape ([settings.md](settings.md#applying-a-change)) — takes effect at once, so the host applies it at the start of that next tick instead.

The two-player picture is 16:9 with square pixels, so the wide aspect has nothing to add and does not apply to it. The DMG look covers it whole, and the look's ghosting starts afresh when the picture changes size ([dmg-mode.md](dmg-mode.md)).

## The host — `src/main.cpp`

The program: configure the engine, make sure the assets exist, build the platform and renderer, register the two virtual-machine routines, upload the art, register the DMG look's post-process stage, install every state handler, and run.

The frame is two callbacks on the engine's run loop:

- `simTick` advances the machine's divider by one tick's worth of cycles, hands the link what arrived, runs one game frame through the dispatcher, sends what the link owes ([two-player.md](two-player.md#the-link-beat)), and then runs the frame's last beats: the line-clear flash, the field wipe, the end-of-round tally, the score redraw and the top-score rows, which the original runs in its vertical-blank handler. Each gates itself, so they are called every frame and act only when there is something to do. Without them a round stops after its first lock. It ends with the rotation palette's reconcile and the picture's check.
- `renderLoop` composes the screen that is up and submits it.

Every frame the render callback submits — the two layers above, or a screen built from components — goes out through one closure rather than through `renderer.renderFrame` directly:

```cpp
const auto submit = [&renderer, &settings, &game, &touchControls,
                     dmgStage](retropp::FrameDrawState& frame) {
    const retropp::ViewportResolution picture = renderer.viewport();
    kirpich::render::placeInPicture(
        frame, picture,
        kirpich::render::screenOffsetX(picture, kirpich::systems::twoPlayerRoundOnScreen(game)));
    if (const auto look = kirpich::render::dmgModeEffect(settings, dmgStage)) {
        kirpich::render::putDmgLook(frame, *look, picture.size(), renderer.canvas());
    }
    touchControls.draw(frame, renderer);
    renderer.renderFrame(frame);
};
```

`renderer.viewport()` is the size in force for the frame being drawn. The closure places the frame in it, puts in the DMG look while the player has the look on ([dmg-mode.md](dmg-mode.md#how-the-host-uses-it--srcmaincpp)), and appends the on-screen buttons' layer ([input.md](input.md#the-buttons-on-the-screen)), so no screen knows which picture it is in and the look covers every screen or none. The buttons go in after the placing, which would otherwise move their layer with the screen. A new submission site calls `submit`, not `renderFrame`.

**The canvas.** Where the buttons are on the screen — `kControlsOnTheScreen` (`src/state/platform.h`), true on Android — the config sets `Canvas::Output` with `PicturePlacement::Auto`: the frame covers the whole screen, the picture centered on a wide one and at the top of a tall one, and the buttons sit in the room beside or below it. Everywhere else the canvas is `Canvas::Picture`, the frame the picture alone and the rest of the screen bars. Under `Canvas::Output` two things reach past the picture: the DMG look's stage measures the whole screen, so its light falloff, its grid and its grain are laid over the screen rather than the picture, and an object partly past the picture's edge draws its overhang in the room.

The engine's run loop owns pacing at the true Game Boy rate; the port sets no rate of its own. See [dispatcher.md](dispatcher.md) for what one game frame is.

**One virtual machine, shared.** The piece randomizer and the garbage fill both read the divider, and a Type B round init draws pieces and then fills garbage in the same frame, so the draws advance the divider the fill reads. Registering the routines on separate machines would give each its own divider and silently change the field a round starts under. Nothing in the types enforces this.

**The machine starts from the boot path.** `bootGame` ([boot.md](boot.md)) clears the state, reads the saved scores back and leaves the game at the copyright screen; the reset chord runs the same path without the scores. The original's display, interrupt, stack and timer register writes are not made, because the engine owns all four.

## Status

Every screen the game has draws, backgrounds and objects alike, and two-player play draws both players' fields.

The port keeps both grids the hardware keeps — the board, which the game reasons about, and the displayed map — so the effects that live between them work: the field wipe sweeps a row per frame, the line-clear flash covers and restores, and a Type B round starts under garbage that shows. Which writes reach which grid is tabulated in [`../contracts/screen.md`](../contracts/screen.md) §5.

There are two background maps, and the bridge composes whichever `DisplayState::displayed` names. A one-player pause switches to the second — the same stats panel with no playing field and a `PAUSE` label — and unpausing switches back ([readouts.md](readouts.md)). Two-player play stays on the first.

The game draws through whichever palette the player has chosen ([settings.md](settings.md)); a palette changes what the four shades are and never which art a tile index names.

The hardware blanks the display while a screen loads, and the port does not. Three object behaviors are also not reproduced — background priority, the per-scanline object limit, and left-to-right priority — and are recorded in [`../contracts/sprite-renderer.md`](../contracts/sprite-renderer.md) §7.

## Where to change things

| To change | Edit |
|---|---|
| which backdrop or art a screen loads | that screen's handler in `src/systems/` |
| where an object is drawn from, or when | the call sites in `src/systems/`, per the contract's §3 |
| the placement arithmetic | `spritePartPosition` in `src/systems/sprite_renderer.cpp` |
| what a tile index draws | `locateTile` in `src/render/tile_atlas.cpp` |
| the colors | the ramps in `src/render/palettes.h` |
| a glyph or a small picture the font lacks | its art, its cell and `kGlyphExtraCount` in `src/render/glyph_extras.h` |
| how a ramp becomes the nine palettes | `rampPaletteColors` in `src/render/tile_atlas.cpp` |
| the visible window, layer key, depth, or wrap | `src/render/background.{h,cpp}` |
| how objects are named, placed, or ordered | `src/render/sprites.{h,cpp}` |
| the landing shadow's color, opacity, or when it shows | `src/render/ghost_piece.{h,cpp}` |
| where the heart-mode heart sits, or which screens show it | `src/render/heart_indicator.{h,cpp}` |
| the two-player picture's size | `kTwoPlayerPicture` in `src/render/picture.h` — the opponent's field is checked to fill the added width |
| when the picture widens and narrows | `pictureFor` in `src/systems/picture.cpp` |
| which screens are at the left rather than centered | `twoPlayerRoundOnScreen` in the same file, which also decides when the opponent's field is drawn and sent |
| where a centered screen sits, or what its margins show | `kCenteredOffsetX` and `placeInPicture` in `src/render/picture.{h,cpp}` |
| the DMG look — its green, its ghosting, its dot grid | `src/shaders/dmg_mode.frag.hlsl` and `src/render/dmg_mode.{h,cpp}` — see [dmg-mode.md](dmg-mode.md) |
| what every submitted frame carries | the `submit` closure in `src/main.cpp` |
| what the program does at startup | `src/main.cpp` |
| the backdrop data itself | regenerate the tilemaps — see [tilemaps.md](tilemaps.md) |
