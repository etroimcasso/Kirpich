# Settings

**Status:** Complete

## Concept

A settings screen, drawn with the game's own tiles and operated like the game-selection screen, where a player chooses how the game is shown, what it is drawn in, and what it offers. It holds fullscreen, the window size, how a fullscreen picture fills the screen, a color palette, the ghost piece, the extra game types, an erase of the high-score tables, and a way to quit. Every choice is the player's own rather than the game's, so all of them outlive a round, a reset and the program itself.

The Game Boy has no settings screen, so nothing about this comes from the cartridge. It borrows the cartridge's manners — the same cursor, the same blink, the same sounds — because the screen has to sit beside screens that do come from it.

## Reaching it

Three ways in, and it returns to whichever one it came from:

- **The title screen**, as a third item under `1 PLAYER` and `2 PLAYER`.
- **A paused round**, by pressing A. The paused screen says so, in the field area it leaves blank.
- **A room's match being watched**, by pressing Start ([`rooms.md`](rooms.md)).

Leaving a paused round's settings screen puts the round back exactly as it was — the paused screen, the hidden piece sprites, the suspended music. Nothing about the round is disturbed by having looked at the settings.

## The screen

Four pages, each named for what it holds: the screens for the window, the palette and the controls are settings, and the screens, switches and resets the cartridge never had are enhancements. Down from the last row of a page turns to the next, up from the first turns back, and an arrow at the edge of a page says another one is there. Above the first page is the About page. Each family's header counts from one: `settings 1`, `enhancements 1`, `enhancements 2`, `enhancements 3`.

| Page | Row | Values |
|---|---|---|
| settings 1 | `display` | `►`, opens the Display screen, with the DMG screen below it; while the DMG look is on, `(dmg mode)` stands under it |
| settings 1 | `palette` | `►`, opens the Palette screen; while the DMG look draws its tint, dimmed and opening nothing, with `(dmg tint)` under it |
| settings 1 | `controls` | opens the controls screen: a key and a controller button for each of the Game Boy's eight buttons ([`controls.md`](controls.md)) |
| settings 1 | `exit game` | asks first |
| enhancements 1 | `ghost` | `►`, opens the ghost piece's own screen ([`ghost-piece.md`](ghost-piece.md)); dimmed and locked over a two-player round, where the host's rule decides |
| enhancements 1 | `new modes` | `►`, opens a screen of its own ([`type-c-rising-floor.md`](type-c-rising-floor.md#how-it-is-reached)) |
| enhancements 1 | `fixes` | `►`, opens the fixes carousel |
| enhancements 1 | `stats` | `►`, opens the statistics switch's own screen |
| enhancements 2 | `name digits` | `►`, opens the name-digits screen ([`name-entry-digits.md`](name-entry-digits.md)) |
| enhancements 3 | `reset scores` | asks first |
| enhancements 3 | `reset stats` | asks first |
| enhancements 3 | `reset achvmnts` | asks first |
| enhancements 3 | `reset all` | asks first |

No row carries an inline value; every row opens a screen or acts. The values live on the screens the rows open:

| Screen | Row | Values |
|---|---|---|
| Display | `fullscreen` | `on` / `off` |
| Display | `wndw size` | `1x` – `8x`, screen pixels per Game Boy pixel; dimmed and locked fullscreen |
| Display | `scaling` | `fit` / `integer`, how a fullscreen picture fills the screen ([`fullscreen-scaling.md`](fullscreen-scaling.md)); dimmed and locked in a window |
| Display | `aspect` | `square` / `wide`, a Game Boy pixel's shape, in a window and fullscreen at `fit`; dimmed and locked fullscreen at `integer`, and over a two-player round |
| Display | Down from `aspect` | opens the DMG screen |
| DMG | `enabled` | `off` / `all` / `custom`, the DMG look, drawn over the whole DMG screen while it is set ([`dmg-mode.md`](dmg-mode.md)); `custom` offered only while the parts differ from all on |
| DMG | `tint` / `ghost` / `grid` / `shadow` / `texture` | `on` / `off`, the look's five parts; changing one selects `custom`, or `all` once every part is on |
| DMG | `contrast` | `0` – `10` from `5`, the handheld's contrast wheel; the parts and the contrast dimmed and locked while `enabled` is `off` |
| Palette | `palette` | `◄ n ►`, eighty color ramps and then every custom palette the player has saved, read as `C` and its slot number ([`custom-palette.md`](custom-palette.md)), Left and Right repeating while held; a swatch of the chosen one's four colors beneath the row and the seven pieces drawn in it below that |

The Display and Palette screens are each headed by their own name, lay their rows on the same lines and columns as the settings page, and return to the settings page with B, its cursor still on the row that opened them. A down arrow at the Display screen's foot says the DMG screen is below; the DMG screen returns to the Display screen, on `aspect`, with B or with Up on its first row. The Palette screen draws everything on it - the heading, the row, the pieces - through the palette being chosen, so the whole screen changes as the player steps through them. A down arrow at its foot says the palette editor is below, and Down opens it ([`custom-palette.md`](custom-palette.md)).

The enhancement openers each lead to a screen with the room to say what the switch does: `ghost`, `fixes` and `name digits` run on the carousel ([`fixes-screen.md`](fixes-screen.md)), `new modes` on the mode screen that preceded it, and `stats` on its own. Each opener's arrow points right, toward the screen it leads to, and pressing right opens it just as Confirm and Start do.

Every row that ends something goes through the same confirm, which opens on `no` every time — a player who arrives at one by accident leaves it by pressing whatever brought them.

The screen takes the mouse. Moving onto a row puts the cursor there, and a click on a row does what A does on it: it opens the row's screen, or asks the row's question; a click on a dimmed row does nothing. A click on a page's up or down arrow turns to that page, the cursor on its first row. While the mouse is over the picture a back arrow stands at the top left, and a click on it leaves the screen, as B and the right button do. The confirm takes the mouse as every question does.

Every screen the settings screen opens takes the mouse the same way. On the Display and Palette screens moving onto a row puts the cursor there; a click on one of a row's arrows steps its value that way, and a click anywhere else on the row moves it to its next value, from the last back to the first; a click on a page arrow opens the screen that way - the DMG screen below Display, the rotation screen above Palette and the palette editor below it. The rotation screen's `edit rotation` opens the editor on a click, and its rotation row takes clicks as Palette's does. In the rotation editor the preset row takes clicks the same way, a click on an action does it, and a click on a level opens its number, whose four arrows then step it; a click elsewhere keeps the number and acts where it landed, and the right button puts it back. On the Controls screen a click on a cell waits for a key or a button for it, and a click on `restore defaults` asks. Each of these screens draws the back arrow while the mouse is over it, and the back arrow and the right button go back as B does. The DMG screen has none: its up arrow and the right button go back.

### The About page

The owner, 2026-12-20: *"Up arrow on the settings screen -> About page. "About" is the header, then "Kirpich" new line then "Version ___" then under that is the license info, so it says what year it is, etc."* Up on `display`, or a click on the up arrow over `settings 1`, opens it. It reads **About**, then **Kirpich** and **Version** with the build's version, then **(c) 2026** over **etroimcasso**, the owner's GitHub handle (*"wouldn't my github developer handle go there"*), then **Licensed Under The** over **AGPL-3.0**. The mock-up was approved as drawn; it is laid out as the ghost screen is without its switch (*"just look at the ghost enhancement toggle screen. It's got a header, you can drop the toggle, and then it's got two paragraphs"*). Down, B, the down arrow at its foot and the right button go back to the settings screen with the cursor on `display`. It has no back arrow: *"keeping it means two directions for back, and that isn't consistent with the UI"* - the down arrow is its way back, as the DMG screen's up arrow is.

### The four resets have a page to themselves

There are three kinds of saved record — the high-score tables, the statistics, and the achievements — and each is kept in its own document. So each gets its own row, because wanting one gone is rarely wanting all three: a player clearing the leaderboard before handing the game to someone else is not asking to lose what they have earned. The fourth row is the other three at once, so wanting all of it is one answer rather than three.

Each row clears its own record and writes its own documents, the heart tables included, and leaves the other two untouched. A round in progress survives all four: the settings screen opens from a pause, and clearing the latch a round records through would leave that round counted nowhere.

Erasing the statistics zeroes the play-time total along with the tables, but keeps the point that clock was last measured from. That point is not a figure a player sees; it is where the next measurement starts. Cleared, it reads as the beginning of time, and the next measurement counts everything since as time just played — putting a large number straight back into the total the player asked to empty.

Putting the four on a page of their own is deliberate. They are the things on the screen a player cannot undo, and none of them should sit one press below a row that merely changes a color. They are the last page, after the name-digits row's page, so a player walking down through the enhancements reaches every switch before anything that erases.

The row for the achievements reads `reset achvmnts` because a label starts at column 3 and the full word needs one cell more than the row has. The confirm it opens is centered across the whole width, so that screen asks in full.

## Design decisions

**The font is the layout constraint.** The game's font is one case of 26 letters, ten digits, and about ten punctuation glyphs — no colon, no slash, no question mark, no arrows. So a row reads `fullscreen   on` rather than `Fullscreen: On`, the confirm asks its question without a question mark, and the page header reads `settings 1` rather than `settings/1`. Every string on the screen is spelled from the game's font, and a character it cannot spell is left out.

**Arrows are the game's own; color is a shape.** Every arrow on these screens is the selector arrow the title screen points at the player count with - flipped for a left arrow, turned a quarter for a page arrow - so the screens draw in the game's own hand. The palette swatch is the one thing the art has nothing to draw with, so its four squares are filled regions. A region is placed per pixel rather than per cell, which is what lets the squares touch each other and read as one palette instead of four blocks.

**A palette is chosen by looking at the game in it.** The Palette screen shows the seven pieces in the palette under the cursor, and the palettes carry numbers rather than names.

**A palette changes what the four shades are, and nothing else.** The Game Boy draws everything through four shades; a ramp replaces those four colors and leaves every tile, every sample and every layout untouched. Objects take the same ramp with its last entry made see-through, which is the hardware's own rule — so a ramp gives three visible colors to a sprite and all four to the background. Ramp 1 is the grayscale the hardware's shades map to, so a player who never opens the screen sees exactly what they always saw.

**During a round, the palette can follow the level.** With a palette rotation on, the round's own states — play, the game-over screens, the Type B ending and the two launch scenes — draw through the palette for the level the round shows, modulo ten, and every menu and settings screen draws through the palette chosen here. Opening the settings from a paused round therefore shows the chosen palette, and returning shows the level's again ([`palette-rotation.md`](palette-rotation.md)).

**The screen is drawn over the caller's screen, never into it.** The settings screen and every screen it opens are drawn as layers and write neither the background map nor the objects, so the caller's screen is untouched the whole time they are up. That is what makes returning to a paused round exact: nothing has to know how to reconstruct a paused screen, because the paused screen was never lost. Each screen is up from the frame it opens on. What the settings screen does borrow is the frame timer its cursor blinks on and the sound driver's demo gate, which it lifts so its sounds play after an attract demo; both are given back as it closes. The owner's ruling, when the screens its rows open still painted the map: *"The PROPER SOLUTION IS TO ACTUALLY MAKE THEM DECLARATIVE"* — so they were, and the copy of the caller's screen went with them.

**The mouse does what the pad does, on the same rows.** A row is found anywhere between the lines above and below it, so the rows touch and the mouse is never between two of them, and a click on a row is A on that row, a dimmed row included. Gameplay never takes the mouse; the screens around it do.

**A row that cannot mean anything is dimmed and locked.** On the Display screen the window's size is locked while fullscreen is on, the scaling in a window, and the aspect fullscreen at `integer` and over a two-player round, whose picture has one shape. On the settings pages the `palette` row is locked while the DMG look draws its tint, and the `ghost` row over a two-player round, where the host's rule decides the shadow for both players ([`multiplayer.md`](multiplayer.md#the-hosts-rules-level-the-field)). A locked row stays in the cursor's walk, is drawn faded with no arrows, does not respond, and keeps its value, so it unlocks at what it held: leaving fullscreen brings the window back at its size. Leaving such a row editable was tried first and left settings on screen that disagreed with what was drawn ([`fullscreen-scaling.md`](fullscreen-scaling.md)).

**Confirming an exit does not go back to the settings screen first.** The confirm stays up until the run ends. Returning first would show the player a screen they have just left, and then quit out of it.

**Quitting a round to the title screen closes the round.** It is recorded at the quit, at the length it was played. In a two-player round it also disconnects: the other player sees CONNECTION DROPPED ([`multiplayer.md`](multiplayer.md)).

**A changed setting is written out immediately.** There is no save button and no exit-to-apply. A player who changes something and quits comes back to it.

## Persistence

The settings live in their own save document beside the top scores, under the same identity: twenty bytes, one per setting — seven of them the DMG look's selection, its five parts and its contrast ([`dmg-mode.md`](dmg-mode.md)), and the last whether the player keeps their one-player figures from other players, which is set on the profile's edit menu rather than here ([`player-profile.md`](player-profile.md)). An absent document is an ordinary first run and leaves the defaults; a damaged one is reported, leaves the defaults, and is left on disk rather than overwritten. The player's custom palettes are a document of their own ([`custom-palette.md`](custom-palette.md)), and so are their custom palette rotations ([`palette-rotation.md`](palette-rotation.md)); the settings carry only whether a custom palette is in use and which rotation, if any, a round follows.

A **shorter** document is read as far as it goes and every setting it does not carry keeps its default, so a document written before a setting existed costs the player that one setting rather than all of them. A **longer** one is refused, because nothing can be said about bytes this build does not understand. A value out of the range this build offers — a window size or a palette number from a build that offered more — is clamped rather than refused, for the same reason.

The settings are read before the window is opened, so a player who chose fullscreen never sees a windowed frame first, and the window opens at their size rather than at a default and then jumping.

## The fullscreen chord

`Alt`+`Enter`, and `Cmd`+`Enter` on macOS. It sets the same setting the row sets and is written out the same way. It cannot be an action binding — the engine's action map has no notion of a modifier — so the two keys are read from the platform directly.

## Leaving fullscreen from outside the game

A player can leave fullscreen without going through the game: macOS lets a fullscreen window be dragged out of its Space, and every desktop has an equivalent. The game listens for the window's own report of the change and adopts it, so the `fullscreen` row always says what the player is looking at. It listens rather than asking every frame, because the state changes a handful of times in a session.

## Open questions / future work

- Answering "am I fullscreen?" belongs to the engine's window surface rather than to the game; the game currently listens for the platform's event itself. A request is filed upstream, and when it lands the listener comes out and the setting reads the engine's answer.
- The palette applies to everything drawn, with one exception: while a palette rotation is on, a round's own states draw through the palette for its level, and every menu keeps the player's palette ([`palette-rotation.md`](palette-rotation.md)). A per-element palette is not offered and is not planned.
