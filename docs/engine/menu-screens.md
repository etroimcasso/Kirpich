# Pre-game screens

The whole pre-game flow, from power-on to the start of a round: the copyright screens, the title screen, the config screen, the game-type and music-type selectors, and the difficulty pickers for all three modes. Two parts make it up — the **selection screens** (config through the difficulty pickers) and the **title and copyright screens** — sharing one dispatcher, one helper set, and this page.

The behavioral specifications — what the original game does, line by line — are in [`../contracts/menu-screens.md`](../contracts/menu-screens.md) and [`../contracts/title-screens.md`](../contracts/title-screens.md); the design rationale is in [`../features/menu-screens.md`](../features/menu-screens.md) and [`../features/title-screens.md`](../features/title-screens.md).

## Where it lives

| File | Holds |
|---|---|
| `src/systems/menu_screens.h` / `.cpp` | The `kirpich::systems` selection-screen handlers, their shared helpers, and the installer. |
| `src/systems/title_screens.h` / `.cpp` | The copyright and title-screen handlers and their installer. |
| `include/kirpich/action.h` | The six menu actions (`MenuUp`/`MenuDown`/`MenuLeft`/`MenuRight`/`Confirm`/`Back`). |
| `src/systems/input.cpp` | Their default bindings and their place in the held-action walk. |
| `tests/test_menu_screens.cpp` / `tests/test_title_screens.cpp` | The behavioral tests. |

Each handler takes a `GameContext&` (`src/systems/game_context.h`) and reads or writes through it. They own no state: the menu selections, the frame timer, and the game state live on `GameFlowState`; the cursor sprites on `SpriteRendererState`; the object buffer on `EngineState`; the audio cues on the `AudioCues` member; and the multiplayer flag on `MultiplayerState`. The cursor coordinate tables and the cursor sprite lists come from the data layer (`src/data/misc.h`, `src/data/scene_sprites.h`).

## The surface

```cpp
namespace kirpich::systems {

// State handlers — one per game state; the dispatcher runs one per frame. `showGrid` grows the
// game-type box a second row of choices (Type C); `showSection` adds a third section that nothing
// turns on. Both default to false, which is the cartridge's screen.
void initConfigScreen(GameContext& game, bool showSection = false, bool showGrid = false);   // $08
void loadConfigScreenBody(GameContext& game, bool showSection = false, bool showGrid = false);
                                                   // $08 body, also entered by demo-start / two-player
void selectGameType(GameContext& game, bool showSection = false, bool showGrid = false);     // $0E
void selectMusicType(GameContext& game, bool showSection = false, bool showGrid = false);     // $0F
void initTypeADifficultyScreen(GameContext& game, const TopScoresRefresh& refresh = {});  // $10
void selectTypeALevel(GameContext& game, const TopScoresRefresh& refresh = {});           // $11
void initTypeBDifficultyScreen(GameContext& game, const TopScoresRefresh& refresh = {});  // $12
void selectTypeBLevel(GameContext& game, const TopScoresRefresh& refresh = {});           // $13
void selectTypeBHeight(GameContext& game, const TopScoresRefresh& refresh = {});          // $14
void initTypeCDifficultyScreen(GameContext& game, const TopScoresRefresh& refresh = {});  // $47
void selectTypeCLevel(GameContext& game, const TopScoresRefresh& refresh = {});           // $48
void selectTypeCRise(GameContext& game, const TopScoresRefresh& refresh = {});            // $4D

// Shared helpers.
void positionMusicTypeSprite(GameContext& game, bool playSfx);
void switchMusic(GameContext& game);
void updateDigitCursor(GameContext& game, std::size_t slot,
                       std::span<const SpriteCoordinate> coords, std::uint8_t index, bool playSfx);
void blinkCursor(GameContext& game, std::size_t slot);
void loadSceneSprites(SpriteRendererState& renderer, std::span<const SceneSprite> sprites);
void clearOamObjects(GameContext& game);

// Where the mouse finds a choice, in pixels of the Game Boy's screen.
retropp::IntRect cursorArea(SpriteCoordinate at, SpriteId sprite);
std::optional<std::uint8_t> cursorChoiceAt(std::span<const SpriteCoordinate> coords, SpriteId sprite,
                                           int x, int y);
std::optional<MusicType> musicTypeAt(int x, int y, bool showSection = false);
std::optional<std::uint8_t> riseChoiceAt(int x, int y);
inline constexpr int kRiseChoiceLeftOfCell = 4;
inline constexpr int kRiseChoiceWidth      = 16;

// Whether the one-player selection screens' back and forward arrows are up.
bool selectionArrowsShown(const GameContext& game);

// Install the handlers into their dispatch slots, with each mode's top-score refresh and the two
// per-frame queries for the section and the grid.
void installMenuScreenHandlers(GameStateDispatcher&         dispatcher,
                               const TopScoresRefresh&      typeA       = {},
                               const TopScoresRefresh&      typeB       = {},
                               const std::function<bool()>& showSection = {},
                               const std::function<bool()>& showGrid    = {},
                               const TopScoresRefresh&      typeC       = {});

}
```

## Using them

Install the handlers on the dispatcher once, and the flow runs itself as the game state advances:

```cpp
kirpich::systems::GameStateDispatcher dispatcher;
kirpich::systems::installMenuScreenHandlers(dispatcher);
// ... each frame: dispatcher.tick(game, heldActions(inputState));
```

The host passes each mode's refresh and answers `showGrid` from the player's extra-modes setting, asked per frame so turning it off and coming back leaves the cartridge's box.

The config screen enters game-type selection; Confirm there moves to music selection, Start to the chosen difficulty screen; a level/height picker begins the game (entering the init-game state `$0A`) or steps back. The screens read the menu action vocabulary, which binds to the same buttons as the piece controls (see [`input.md`](input.md)) — Confirm is the A button, Back is B, the directions move the cursor.

Each difficulty screen takes an optional `TopScoresRefresh` — a `std::function<void(GameContext&)>` called where the on-screen top-score table is restaged. It defaults to a no-op (the staged rows are consumed by the renderer, so there is no simulation effect), and the installer binds one per mode:

```cpp
kirpich::systems::initTypeADifficultyScreen(game, [](GameContext& g) { /* refresh Type A top scores */ });
```

### The mouse

Every selection screen takes the mouse ahead of its buttons, on a frame its left button is pressed over the picture or its right button is pressed there. Moving the mouse alone does nothing: the cursor stays where the pad left it until a click. A left click on a choice is the press that choice stands for:

| Where the click lands | What it does |
|---|---|
| A choice of the section the cursor is in, not the cursor's own | That section's move to it: the same write, the same TINK, the same top-score refresh, and on the music screen the same change of music. |
| The cursor's own choice | Nothing on the one-player screens, whose way on is the forward arrow (below). On the two-player music and height screens, the master's Start. |
| A choice of the screen's other section | The step into that section that Confirm or Back makes, with the move made there, so the cursor lands on the choice clicked: the music box from the game type and back, the height box from the Type B level and back, the rise box from the Type C level and back. |
| Anywhere else, a wall, or the game-type grid's empty fourth cell | Nothing; the frame's buttons are read as usual. |

The right button is Back wherever B is Back, on every one-player screen — from the game type it is the title screen. The one-player screens also have a back and a forward arrow, below. On the two-player screens, where B does nothing, so does the right button.

A choice is found where its cursor would be drawn, so the screens carry no geometry of their own for the mouse. `cursorArea` is the box a cursor sprite covers standing at a coordinate — every tile the sprite draws, by the same position law the renderer uses: a digit cursor's one cell, or a label cursor's whole six-letter word (the game types and the music choices). `cursorChoiceAt` searches a coordinate table (`kTypeALevelCursorCoordinates` and its siblings in `src/data/misc.h`) for the choice whose cursor covers a pixel. `musicTypeAt` does it for the music box, a row lower while the third section is shown. The rise values have no cursor; `riseChoiceAt` gives each compartment the row its value is drawn on and the sixteen pixels its cell is centered in (`kRiseChoiceLeftOfCell` to the left of the cell, `kRiseChoiceWidth` wide), which hold a two-digit value whole and leave neighbors no pixel in common. The third section's labels are the halves of its choice row either side of the divider (`render::configSectionChoiceAt`, `src/render/config_section.h`).

**The one-player selection screens' arrows.** The config screen's game-type and music boxes and the difficulty screens' level, height and rise boxes draw the shared back arrow at the top left and a forward arrow at the bottom right while the mouse is over the picture, or always where the pointer is a finger ([declarative-screens.md](declarative-screens.md#a-forward-arrow), [input.md](input.md#the-pointer)). `SelectionScreensState` (`src/state/selection_screens_state.h`, `GameContext::selectionScreens`) holds whether the mouse is here; `initConfigScreen` and each difficulty init set it from where the mouse is as the screen opens. The back arrow does what B does on the box being walked, as the right button does. The forward arrow is Start, always: from the game type or the music it is the difficulty screen, from a level, height or rise the round, with whatever the cursors are on — Type A and music A on a first visit, the choices the boot seeds. It grows and shrinks in place so the player sees it. With the forward arrow the way on, a click on the cursor's own choice does nothing on these screens. The render callback draws both arrows over the cartridge's screen while `selectionArrowsShown` answers yes — one-player play, with one of those boxes being walked; the two-player music and height screens draw neither.

```cpp
// A click at (42, 50) on the Type A screen is on level 0's cell.
const std::optional<std::uint8_t> level =
    kirpich::systems::cursorChoiceAt(kirpich::kTypeALevelCursorCoordinates,
                                     kirpich::SpriteId::DIGIT_0, 42, 50);
```

### The Type C screen picks two things

Type C is picked as a level **and** a rise, so it uses the two-box screen Type B uses, with the heading changed to name Type C and the right-hand box labelled `rise` instead of `high`. Both words are four letters and land in the same four cells, so the backdrop is otherwise the stored Type B screen, cell for cell.

The level box is walked exactly as Type B's is. The rise box is not: a rise is a two-digit number where a starting height is one digit, so its six values are drawn over the box by the render layer ([`rising-floor.md`](rising-floor.md), `src/render/type_c_difficulty.h`) and the current one is highlighted rather than pointed at by a cursor sprite. `selectTypeCRise` therefore blinks `ScreenUiState::cursorVisible` — the flag the port's own screens share — where the other pickers toggle a cursor slot's visibility.

`GameFlowState::typeCRise` holds an index into `kTypeCRiseValues`, not the interval. Start or Confirm from the rise picker begins the round; Back returns to the level picker.

### In two-player play

Two-player play uses the config screen's music box and nothing else of this flow. Its own music screen (`initTwoPlayerMusicSelection`, [`two-player.md`](two-player.md)) runs `loadConfigScreenBody` and then hides the game-type cursor, because the game type is not chosen in two-player play. On that screen the master walks the music cursor with `selectMusicType`, whose Back and right button do nothing while `multiplayer.isMultiplayer` is set, and whose mouse reaches the music box alone. A click on the music the master's cursor is on confirms it, as A and Start do. The slave's cursor follows the master's choice through `positionMusicTypeSprite(game, false)`, the entry that plays no sound, and the slave takes no click.

`initConfigScreen` is the one-player way in, and it turns the cable off on the way: the serial interrupt is disabled and the shift register emptied (`LinkState`). A copy that has been through it still answers the other copy's clocks and reads nothing they carry, until the two-player flag turns the interrupt back on — the title screen's cursor on two players does it at the end of that frame.

The height screen two-player play shows is its own, not the Type B one: see [`two-player.md`](two-player.md).

## Gotchas

- **The mouse arrives on `game.joypad.pointer`,** written by the dispatcher every tick in the screen's own pixels whichever picture is up ([`input.md`](input.md)). A test sets it and runs one frame.
- **These handlers do not draw.** Tile and tilemap loads, turning the LCD on, and compiling the cursor slots into the display are the renderer's job. A handler only mutates the sprite slots, the object buffer, the audio cues, and the game-flow selections and state.
- **The blink shares the frame timer.** `blinkCursor` reloads `flow.timer1` to 16 and toggles the cursor only on the frames the timer reaches zero; the dispatcher's per-frame timer decrement drives the 16-frame cadence. Calling a selection handler with a nonzero `timer1` holds the cursor steady — useful in a test that wants to isolate a transition from the blink.
- **`selectTypeALevel` does not unhide its cursor on exit.** Start, Confirm, and Back write the next state and leave the cursor as-is — an asymmetry the Type B pickers do not share (they unhide). It is faithful to the original and preserved.
- **The music value is a cursor tile, not an index.** `MusicType` holds the sprite tile ($1C–$1F); `switchMusic` subtracts $17 to get the song, and $1F ("off") maps to the stop-all cue. The music-type cursor moves as a 2×2 grid. A byte outside the four choices cues nothing in `switchMusic` and leaves the cursor where it is in `positionMusicTypeSprite`; one-player play never holds such a byte, and the two-player music screen can hold one for a single exchange.
- **The difficulty inits cue the menu-move sound on entry.** Each enters `updateDigitCursor` at its top (which cues the sound), so `initTypeBDifficultyScreen` — placing two cursors — cues it as it seeds each. Whether the sound driver actually plays a cue is the audio system's concern.
- **`loadSceneSprites` always starts at slot 0** and hides the slot past the last (the terminator). All menu screens use slots 0 and 1 for their cursors.

## Changing behavior

- **A screen's input law** (which button does what, the grid geometry, the transitions) is that screen's handler; the shared cursor placement is `updateDigitCursor` / `positionMusicTypeSprite` and the shared blink is `blinkCursor`.
- **The cursor positions** are the coordinate tables in `src/data/misc.h` (`kTypeALevelCursorCoordinates`, `kTypeBLevelCursorCoordinates`, `kTypeBStartHeightCursorCoordinates`, and `musicTypeSpriteCoordinate`); the cursor sprites are the scene lists in `src/data/scene_sprites.h`.
- **The default button bindings** are `defaultActionMap` in `src/systems/input.cpp`; the menu actions themselves are in `include/kirpich/action.h`.
- **The song mapping** ($1C–$1F → a music cue) is `switchMusic`.
- **Which screens have the arrows** is `selectionArrowsShown`, and **what each does there** is `arrowsFrame` and the handler's own `start` and `back` in `menu_screens.cpp`; **where either arrow is drawn and how the forward arrow grows and shrinks**, the shared `systems/back_button.h` and `systems/forward_button.h`.
- **What a click does on a selection screen** is the mouse step at the top of that screen's handler, which calls the same moves the buttons do (`moveGameType`, `moveMusicType`, `moveDigit`, `moveRise` in `menu_screens.cpp`); **where the mouse finds a choice** follows the coordinate tables and the cursor sprites, and the rise compartments are `riseChoiceAt` and its two constants.
- **What Start or a click does on the title screen** is `chooseTitleItem` in `src/systems/title_screens.cpp`, and **where the mouse finds each item** is `titleItemAt` and the rows above it in the header.

## Title and copyright screens

The states before the config screen: the copyright chain and the title screen. Same shape — free functions on `GameContext`, installed on the dispatcher.

```cpp
namespace kirpich::systems {

// The seam the title screen fires when its attract countdown expires (the demo system fills it).
using StartDemoHook = std::function<void(GameContext&)>;
// Whether the player has asked for the statistics item on the title screen's bottom row.
using ShowStatsQuery = std::function<bool()>;
// Whether the player has set a username. Two-player Start asks it before the connection menu opens.
using UsernameSetQuery = std::function<bool()>;

void initCopyrightScreen(GameContext& game);   // $24: seed the piece ring, arm the display timer
void copyrightHold(GameContext& game);         // $25: hold, then advance
void copyrightSkippable(GameContext& game);    // $35: any press or the timer advances to the title
void initTitleScreen(GameContext& game, const ShowStatsQuery& showStats = {});  // $06
void titleScreen(GameContext& game, const StartDemoHook& startDemo = {},
                 const ShowStatsQuery& showStats = {},
                 const UsernameSetQuery& usernameSet = {});                      // $07
void launchMultiplayer(GameContext& game);     // leave for the two-player music screen

enum class TitleItem : std::uint8_t { ONE_PLAYER, TWO_PLAYER, SETTINGS, STATS };
constexpr std::optional<TitleItem> titleItemAt(int x, int y, bool twoItems) noexcept;   // what the mouse is over

void installTitleScreenHandlers(GameStateDispatcher& dispatcher, StartDemoHook startDemo = {},
                                ShowStatsQuery showStats = {}, UsernameSetQuery usernameSet = {});

}
```

Install both handler sets on the dispatcher and the flow runs from power-on:

```cpp
kirpich::systems::installTitleScreenHandlers(dispatcher, kirpich::systems::startDemo,
                                             [&settings] { return settings.showStats; },
                                             [&profile] { return profile.name.has_value(); });
kirpich::systems::installMenuScreenHandlers(dispatcher);
// each frame: dispatcher.tick(game, heldActions(inputState));
```

The copyright screens show in sequence, then the title screen; one-player Start there enters the config screen. The installer binds the attract demo's launch and the two queries; left out, the title screen idles at the end of its countdown, shows the settings item alone, and opens the connection menu without asking for a username.

### Gotchas

- **The title screen takes the mouse.** Moving it onto an item puts the cursor there, cueing nothing, and the left button does what Start does on that item. `titleItemAt` says what is under a pixel: two items on a row halve the screen's width, and `settings` has the whole of it while it is alone. A mouse lying still leaves the cursor to the pad, and the right button does nothing.
- **The copyright screens are timed and skippable.** `initCopyrightScreen` arms a 250-frame timer; `copyrightHold` re-arms it and advances; `copyrightSkippable` advances on any newly-pressed input or the timer reaching zero. The timers count down through the dispatcher's per-frame decrement, the same as the cursor blink.
- **The piece ring is seeded with the 48 demo entries, and no more.** The original over-copies past the demo list; the port copies the 48 real entries and leaves the rest of the ring untouched. The tail is never read.
- **Select on the title screen turns heart mode on and off.** `toggleHeartMode` assigns `flow.heartMode` — a non-zero flag, read only as zero / non-zero — and cues the menu-move sound either way. It answers wherever the cursor is standing, including on the bottom row, and it does not move the player count or open the item under the cursor. The setting lives for the session: nothing writes it to disk and nothing clears it between rounds.
- **The original's own way in is unreachable, and is kept.** `titleScreen`'s one-player Start still latches heart mode when Down is held (`tetris.asm:698-706`), but `Action::MenuDown` and `Action::SoftDrop` are the same physical Down and the cursor branch takes it first, so a press never reaches the latch. The heart beside a difficulty screen's heading is drawn by the render bridge — see [`rendering.md`](rendering.md).
- **The title screen is one end of the link cable.** Every frame it puts the SLAVE code in the shift register for whoever clocks it. When a transfer has completed, the frame belongs to the serial poll and the input is not read: with a role elected, the copy goes to the two-player music screen, and with none, the cursor goes back to one player. Two-player Start goes straight to the music screen on a copy that is already the master. On a copy linked to another it starts the handshake (`startHandshake`); every way from a game back to the title screen leaves nobody linked. With nobody linked it opens the connection menu, where two copies find each other ([`two-player.md`](two-player.md#connecting)); B there comes back with the cursor still on two players. While `UsernameSetQuery` answers no, the notice that a username is required opens in the menu's place and goes on to it once one is written ([`player-profile.md`](player-profile.md#a-username-is-required)). [`two-player.md`](two-player.md) covers the handshake. The demo launch is the `StartDemoHook` seam.
- **The 1P/2P cursor is the multiplayer flag.** `titleScreen` moves `multiplayer.isMultiplayer` one way with Right (1P→2P) and the other with Left (2P→1P), and places OAM object 0 accordingly. Each direction is a one-way move: Right from 2P and Left from 1P write nothing at all, not even the cursor. The two together reach both counts, which is why Select is free for heart mode. `initTitleScreen` places the cursor from the flag too, on the player-count row, so the screen opens with it on the count it was left on - two players, coming back from the connection menu - from its first frame.

## Build and test

```
cmake --build build
ctest --test-dir build -R '^MenuScreens\.|^MenuScreensMouse\.|^TitleScreens\.'
```
